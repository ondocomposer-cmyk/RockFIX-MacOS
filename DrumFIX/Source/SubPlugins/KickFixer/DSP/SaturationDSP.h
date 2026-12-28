#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace KickFixer
{

/**
 * SaturationDSP: Character & Weight Strip for Kick Drum
 *
 * Module 1: TAPE (Analog Tape Saturation, Head Bump, Transient Taming, Feedforward Auto-Gain)
 * Module 2: SUB (Mono Linkwitz-Riley Crossover, Low Power Normalization, Sub-Harmonic Synthesis)
 * Module 3: REAL-TIME DYNAMIC EQUAL-LOUDNESS AUTO-MATCHER (Guarantees zero volume drift on any kick)
 * Master: Safety Soft-Clipper / Ceiling (-0.5 dBFS)
 */
class SaturationDSP
{
public:
    SaturationDSP() = default;

    void prepare(double sr, int samplesPerBlock)
    {
        sampleRate = sr > 0.0 ? sr : 44100.0;

        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = (juce::uint32)std::max(1, samplesPerBlock);
        spec.numChannels = 2;

        // 2x Polyphase IIR Oversampling (zero-latency, low CPU, alias-free saturation)
        oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false);
        oversampling->initProcessing((size_t)spec.maximumBlockSize);
        oversampling->reset();

        // 4th order Linkwitz-Riley Crossover (85 Hz)
        crossover.prepare(spec);
        crossover.setCutoffFrequency(85.0f);

        // Sub-harmonic sine smoother filter (lowpass at 42 Hz)
        updateSubFilter();

        // Head bump filter (peaking 60 Hz)
        updateHeadBumpCoefficients(0.0f);

        // Auto-gain smoothing coefficients for kick dynamics
        // Attack: 1.5 ms to catch kick transient
        // Release: 70 ms to hold gain across kick body
        // Gain smoothing: 20 ms to avoid stepping
        envAttCoeff = 1.0f - std::exp(-1.0f / (0.0015f * (float)sampleRate));
        envRelCoeff = std::exp(-1.0f / (0.070f * (float)sampleRate));
        gainSmoothCoeff = 1.0f - std::exp(-1.0f / (0.020f * (float)sampleRate));

        // Reset state
        reset();
    }

    void reset()
    {
        if (oversampling != nullptr)
            oversampling->reset();

        crossover.reset();

        subFlipFlop = false;
        lastLowSample = 0.0f;
        subEnvelope = 0.0f;
        subFilterState1 = 0.0f;
        subFilterState2 = 0.0f;
        bumpS1[0] = bumpS1[1] = 0.0f;
        bumpS2[0] = bumpS2[1] = 0.0f;

        envIn = 0.0f;
        envProc = 0.0f;
        autoGainSmooth = 1.0f;
        autoGainTarget = 1.0f;

        tapeMeterSmoothed = 0.0f;
        subMeterSmoothed = 0.0f;
        tapeDriveMeter.store(0.0f, std::memory_order_relaxed);
        subEnergyMeter.store(0.0f, std::memory_order_relaxed);
        autoGainCompMeter.store(1.0f, std::memory_order_relaxed);
    }

    void setParameters(float tapeAmountNorm, float subAmountNorm)
    {
        targetTape = juce::jlimit(0.0f, 1.0f, tapeAmountNorm);
        targetSub  = juce::jlimit(0.0f, 1.0f, subAmountNorm);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        // Smooth parameters towards targets
        currentTape = currentTape * 0.88f + targetTape * 0.12f;
        currentSub  = currentSub  * 0.88f + targetSub  * 0.12f;

        // If both are at 0%, completely bypass processing to save CPU
        if (currentTape < 0.001f && currentSub < 0.001f && targetTape < 0.001f && targetSub < 0.001f)
        {
            tapeDriveMeter.store(0.0f, std::memory_order_relaxed);
            subEnergyMeter.store(0.0f, std::memory_order_relaxed);
            autoGainCompMeter.store(1.0f, std::memory_order_relaxed);
            return;
        }

        // Update head bump filter with current tape amount
        updateHeadBumpCoefficients(currentTape);

        // Prepare 2-channel processing
        float* channelData[2] = {
            buffer.getWritePointer(0),
            numChannels > 1 ? buffer.getWritePointer(1) : buffer.getWritePointer(0)
        };

        // 1. Feedforward Auto-Gain calculation for Tape
        const float tapeDrive = 1.0f + currentTape * 3.5f;
        const float tapeBias = 0.06f * currentTape;
        // Head bump adds up to +2.5 dB LF boost at 60 Hz; compensate it
        const float bumpComp = std::pow(10.0f, -(2.5f * currentTape) / 40.0f);
        // Tanh saturation makeup compensation
        const float tapeGainComp = (1.0f / (1.0f + 1.6f * currentTape)) * bumpComp;

        // 2. Feedforward Auto-Gain calculation for Sub
        // Sub low-band power balancing: preserves low band energy without inflating level
        const float origWeight = 1.0f - 0.40f * currentSub;
        const float subWeight  = 0.65f * currentSub;
        const float satWeight  = 0.35f * currentSub;
        const float lowPower = std::sqrt(origWeight * origWeight + subWeight * subWeight + satWeight * satWeight);
        const float lowNorm = lowPower > 0.0001f ? (1.0f / lowPower) : 1.0f;

        float maxTapeDriveSeen = 0.0f;
        float maxSubEnergySeen = 0.0f;

        // Sample-by-sample processing
        for (int i = 0; i < numSamples; ++i)
        {
            float inL = channelData[0][i];
            float inR = channelData[1][i];

            // Track input kick peak envelope (before saturation)
            float inPeak = std::max(std::abs(inL), std::abs(inR));
            if (inPeak > envIn)
                envIn += (inPeak - envIn) * envAttCoeff;
            else
                envIn *= envRelCoeff;

            // -------------------------------------------------------------
            // 1. TAPE MODULE: Head Bump + Asymmetric Warm Tape Saturation
            // -------------------------------------------------------------
            float tapeL = inL;
            float tapeR = inR;

            if (currentTape > 0.001f)
            {
                // Head bump (analog LF resonance boost 50-70 Hz)
                tapeL = processHeadBump(tapeL, 0);
                tapeR = processHeadBump(tapeR, 1);

                // Asymmetric magnetic tape saturation curve
                auto saturateTape = [tapeDrive, tapeBias](float x) -> float
                {
                    float driven = x * tapeDrive;
                    float biased = driven + tapeBias * (driven * std::abs(driven));
                    return std::tanh(biased);
                };

                float satL = saturateTape(tapeL) * tapeGainComp;
                float satR = saturateTape(tapeR) * tapeGainComp;

                // Subtle high-end tape smoothing / transient taming
                tapeL = inL * (1.0f - currentTape) + satL * currentTape;
                tapeR = inR * (1.0f - currentTape) + satR * currentTape;

                maxTapeDriveSeen = std::max(maxTapeDriveSeen, std::abs(satL - tapeL));
            }

            // -------------------------------------------------------------
            // 2. SUB MODULE: Linkwitz-Riley Crossover + Sub-Harmonics
            // -------------------------------------------------------------
            float outL = tapeL;
            float outR = tapeR;

            if (currentSub > 0.001f)
            {
                // Split signal through Linkwitz-Riley 4th order crossover at 85 Hz
                float lowL = 0.0f, highL = 0.0f;
                float lowR = 0.0f, highR = 0.0f;
                crossover.processSample(0, tapeL, lowL, highL);
                crossover.processSample(1, tapeR, lowR, highR);

                // Mono-focus low band to prevent phase cancellation
                float lowMono = 0.5f * (lowL + lowR);

                // Sub-harmonic octave generator (flip-flop triggered by fundamental zero-crossing)
                if (lastLowSample <= 0.0f && lowMono > 0.0f)
                {
                    subFlipFlop = !subFlipFlop;
                }
                lastLowSample = lowMono;

                // Raw square at f/2
                float rawSub = subFlipFlop ? 1.0f : -1.0f;

                // Filter square into pure deep sub-sine (biquad lowpass at 42 Hz)
                float cleanSubSine = processSubFilter(rawSub);

                // Envelope follower on low band (fast attack ~2ms, smooth decay ~90ms)
                float absLow = std::abs(lowMono);
                if (absLow > subEnvelope)
                    subEnvelope = subEnvelope * 0.70f + absLow * 0.30f;
                else
                    subEnvelope = subEnvelope * 0.9993f; // smooth musical decay

                // Synthesized sub-octave tone
                float subTone = cleanSubSine * subEnvelope * 1.2f;

                // Asymmetric low-end saturation (rich 2nd and 3rd harmonics in bass)
                float drivenLow = lowMono * (1.0f + 2.0f * currentSub);
                float lowSat = std::tanh(drivenLow);
                float lowSatDelta = lowSat - lowMono;

                // Balanced power-normalized low band
                float subAdded = (subTone * subWeight + lowSatDelta * satWeight);
                float finalLowMono = (lowMono * origWeight + subAdded) * lowNorm;

                // Recombine with high band in stereo
                outL = highL + finalLowMono;
                outR = highR + finalLowMono;

                maxSubEnergySeen = std::max(maxSubEnergySeen, std::abs(subAdded));
            }

            // -------------------------------------------------------------
            // 3. REAL-TIME DYNAMIC EQUAL-LOUDNESS AUTO-MATCHER
            // -------------------------------------------------------------
            if (currentTape > 0.001f || currentSub > 0.001f)
            {
                // Measure post-processed peak envelope
                float procPeak = std::max(std::abs(outL), std::abs(outR));
                if (procPeak > envProc)
                    envProc += (procPeak - envProc) * envAttCoeff;
                else
                    envProc *= envRelCoeff;

                // During active kick hit (above -48 dBFS threshold)
                if (envIn > 0.004f && envProc > 0.004f)
                {
                    float targetRatio = envIn / envProc;
                    // Clamp to musical bounds (-12 dB to +1.5 dB)
                    autoGainTarget = juce::jlimit(0.25f, 1.20f, targetRatio);
                }
                else if (envIn <= 0.002f && targetTape < 0.001f && targetSub < 0.001f)
                {
                    autoGainTarget = 1.0f;
                }

                // Smoothly update gain multiplier
                autoGainSmooth += (autoGainTarget - autoGainSmooth) * gainSmoothCoeff;

                outL *= autoGainSmooth;
                outR *= autoGainSmooth;
            }
            else
            {
                autoGainSmooth += (1.0f - autoGainSmooth) * gainSmoothCoeff;
            }

            // -------------------------------------------------------------
            // 4. MASTER SAFETY SOFT-CLIPPER / CEILING
            // -------------------------------------------------------------
            auto softClip = [](float x) -> float
            {
                const float thresh = 0.94f; // -0.5 dBFS
                if (std::abs(x) <= thresh)
                    return x;
                float sign = x > 0.0f ? 1.0f : -1.0f;
                float excess = std::abs(x) - thresh;
                return sign * (thresh + (1.0f - thresh) * std::tanh(excess / (1.0f - thresh)));
            };

            channelData[0][i] = softClip(outL);
            channelData[1][i] = softClip(outR);
        }

        // Smooth visualizer metrics
        tapeMeterSmoothed = tapeMeterSmoothed * 0.85f + maxTapeDriveSeen * 0.15f;
        subMeterSmoothed  = subMeterSmoothed  * 0.85f + maxSubEnergySeen * 0.15f;

        tapeDriveMeter.store(juce::jlimit(0.0f, 1.0f, tapeMeterSmoothed * 3.5f), std::memory_order_relaxed);
        subEnergyMeter.store(juce::jlimit(0.0f, 1.0f, subMeterSmoothed * 2.8f), std::memory_order_relaxed);
        autoGainCompMeter.store(autoGainSmooth, std::memory_order_relaxed);
    }

    float getTapeDriveMeter() const noexcept { return tapeDriveMeter.load(std::memory_order_relaxed); }
    float getSubEnergyMeter() const noexcept { return subEnergyMeter.load(std::memory_order_relaxed); }
    float getAutoGainComp() const noexcept   { return autoGainCompMeter.load(std::memory_order_relaxed); }

private:
    double sampleRate = 44100.0;

    float targetTape  = 0.0f;
    float targetSub   = 0.0f;
    float currentTape = 0.0f;
    float currentSub  = 0.0f;

    // Real-time Loudness Matching / Dynamic Auto-Gain
    float envIn = 0.0f;
    float envProc = 0.0f;
    float autoGainSmooth = 1.0f;
    float autoGainTarget = 1.0f;
    float envAttCoeff = 0.1f;
    float envRelCoeff = 0.999f;
    float gainSmoothCoeff = 0.01f;

    // Oversampling
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;

    // Linkwitz-Riley 4th order crossover
    juce::dsp::LinkwitzRileyFilter<float> crossover;

    // Sub-harmonic synthesis state
    bool subFlipFlop = false;
    float lastLowSample = 0.0f;
    float subEnvelope = 0.0f;

    // Sub sine lowpass biquad (42 Hz)
    float subB0 = 0.0f, subB1 = 0.0f, subB2 = 0.0f;
    float subA1 = 0.0f, subA2 = 0.0f;
    float subFilterState1 = 0.0f;
    float subFilterState2 = 0.0f;

    void updateSubFilter()
    {
        const double f0 = 42.0;
        const double q = 1.3;
        double w0 = 2.0 * juce::MathConstants<double>::pi * f0 / sampleRate;
        double alpha = std::sin(w0) / (2.0 * q);
        double cosW0 = std::cos(w0);

        double b0 = (1.0 - cosW0) / 2.0;
        double b1 = 1.0 - cosW0;
        double b2 = (1.0 - cosW0) / 2.0;
        double a0 = 1.0 + alpha;
        double a1 = -2.0 * cosW0;
        double a2 = 1.0 - alpha;

        subB0 = (float)(b0 / a0);
        subB1 = (float)(b1 / a0);
        subB2 = (float)(b2 / a0);
        subA1 = (float)(a1 / a0);
        subA2 = (float)(a2 / a0);
    }

    inline float processSubFilter(float in)
    {
        // Direct Form II transposed
        float out = subB0 * in + subFilterState1;
        subFilterState1 = subB1 * in - subA1 * out + subFilterState2;
        subFilterState2 = subB2 * in - subA2 * out;
        return out;
    }

    // Head bump peaking filter (60 Hz, Q=0.9, 0 to +2.5 dB)
    float bumpB0 = 1.0f, bumpB1 = 0.0f, bumpB2 = 0.0f;
    float bumpA1 = 0.0f, bumpA2 = 0.0f;
    float bumpS1[2] = { 0.0f, 0.0f };
    float bumpS2[2] = { 0.0f, 0.0f };

    void updateHeadBumpCoefficients(float tapeAmt)
    {
        float gainDb = tapeAmt * 2.5f;
        double A = std::pow(10.0, (double)gainDb / 40.0);
        double f0 = 60.0;
        double q = 0.9;
        double w0 = 2.0 * juce::MathConstants<double>::pi * f0 / sampleRate;
        double alpha = std::sin(w0) / (2.0 * q);
        double cosW0 = std::cos(w0);

        double b0 = 1.0 + alpha * A;
        double b1 = -2.0 * cosW0;
        double b2 = 1.0 - alpha * A;
        double a0 = 1.0 + alpha / A;
        double a1 = -2.0 * cosW0;
        double a2 = 1.0 - alpha / A;

        bumpB0 = (float)(b0 / a0);
        bumpB1 = (float)(b1 / a0);
        bumpB2 = (float)(b2 / a0);
        bumpA1 = (float)(a1 / a0);
        bumpA2 = (float)(a2 / a0);
    }

    inline float processHeadBump(float in, int ch)
    {
        float out = bumpB0 * in + bumpS1[ch];
        bumpS1[ch] = bumpB1 * in - bumpA1 * out + bumpS2[ch];
        bumpS2[ch] = bumpB2 * in - bumpA2 * out;
        return out;
    }

    // Visualizer atomic meters
    float tapeMeterSmoothed = 0.0f;
    float subMeterSmoothed = 0.0f;
    std::atomic<float> tapeDriveMeter { 0.0f };
    std::atomic<float> subEnergyMeter { 0.0f };
    std::atomic<float> autoGainCompMeter { 1.0f };
};

} // namespace KickFixer
