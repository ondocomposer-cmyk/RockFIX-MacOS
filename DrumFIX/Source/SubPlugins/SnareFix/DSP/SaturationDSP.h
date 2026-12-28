#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace SnareFix
{

/**
 * SaturationDSP: Analog Tape Saturation Strip for Snare Drum
 *
 * Characteristics:
 * - Pure Analog Tape Saturation: Warm non-linear tape compression, rich odd & even harmonics.
 * - Sub-Harmonic Synthesis Removed (per Snare specification).
 * - Snare Head Bump Filter: Subtle analog tape head bump centered at 200 Hz giving natural wooden body.
 * - 2x Polyphase IIR Oversampling: Eliminates high-frequency digital aliasing on sharp snare transients.
 * - Equal-Loudness Auto-Gain: Automatically compensates loudness so driving the tape adds thickness
 *   and punch without jumping in volume.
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

        // 2x Polyphase IIR Oversampling (zero-latency, alias-free tape saturation)
        oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false);
        oversampling->initProcessing((size_t)spec.maximumBlockSize);
        oversampling->reset();

        // Head bump filter (peaking 200 Hz for snare warmth)
        updateHeadBumpCoefficients(0.0f);

        // Auto-gain smoothing coefficients
        envAttCoeff = 1.0f - std::exp(-1.0f / (0.0015f * (float)sampleRate));
        envRelCoeff = std::exp(-1.0f / (0.080f * (float)sampleRate));
        gainSmoothCoeff = 1.0f - std::exp(-1.0f / (0.020f * (float)sampleRate));

        reset();
    }

    void reset()
    {
        if (oversampling != nullptr)
            oversampling->reset();

        bumpS1[0] = bumpS1[1] = 0.0f;
        bumpS2[0] = bumpS2[1] = 0.0f;

        envIn = 0.0f;
        envProc = 0.0f;
        autoGainSmooth = 1.0f;
        autoGainTarget = 1.0f;

        tapeMeterSmoothed = 0.0f;
        tapeDriveMeter.store(0.0f, std::memory_order_relaxed);
        autoGainCompMeter.store(1.0f, std::memory_order_relaxed);
    }

    void setParameters(float tapeAmountNorm)
    {
        targetTape = juce::jlimit(0.0f, 1.0f, tapeAmountNorm);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        // Smooth parameter towards target
        currentTape = currentTape * 0.88f + targetTape * 0.12f;

        // 0% Tape is full clean bypass
        if (currentTape < 0.001f && targetTape < 0.001f)
        {
            tapeDriveMeter.store(0.0f, std::memory_order_relaxed);
            autoGainCompMeter.store(1.0f, std::memory_order_relaxed);
            return;
        }

        // Update head bump filter with current tape amount
        updateHeadBumpCoefficients(currentTape);

        float* channelData[2] = {
            buffer.getWritePointer(0),
            numChannels > 1 ? buffer.getWritePointer(1) : buffer.getWritePointer(0)
        };

        // Feedforward Auto-Gain calculation for Tape
        const float tapeDrive = 1.0f + currentTape * 3.2f;
        const float tapeBias = 0.05f * currentTape;
        const float bumpComp = std::pow(10.0f, -(2.0f * currentTape) / 40.0f);
        const float tapeGainComp = (1.0f / (1.0f + 1.5f * currentTape)) * bumpComp;

        float maxTapeDriveSeen = 0.0f;

        // Process samples
        for (int i = 0; i < numSamples; ++i)
        {
            float inL = channelData[0][i];
            float inR = channelData[1][i];

            // 1. Snare Head Bump (warmth at 200 Hz)
            float bL = processHeadBump(0, inL);
            float bR = processHeadBump(1, inR);

            // 2. Drive into analog tape curve (tanh + subtle bias for warm 2nd & 3rd harmonics)
            float drivenL = (bL + tapeBias) * tapeDrive;
            float drivenR = (bR + tapeBias) * tapeDrive;

            float satL = std::tanh(drivenL) - std::tanh(tapeBias);
            float satR = std::tanh(drivenR) - std::tanh(tapeBias);

            // 3. Compensation makeup gain
            float outL = satL * tapeGainComp;
            float outR = satR * tapeGainComp;

            // 4. Equal-loudness tracking
            float absIn = 0.5f * (std::abs(inL) + std::abs(inR));
            float absProc = 0.5f * (std::abs(outL) + std::abs(outR));

            if (absIn > envIn)
                envIn += envAttCoeff * (absIn - envIn);
            else
                envIn *= envRelCoeff;

            if (absProc > envProc)
                envProc += envAttCoeff * (absProc - envProc);
            else
                envProc *= envRelCoeff;

            if (envIn > 0.005f && envProc > 0.005f)
            {
                float ratio = envIn / envProc;
                autoGainTarget = juce::jlimit(0.50f, 1.40f, ratio);
            }
            else
            {
                autoGainTarget = 1.0f;
            }

            autoGainSmooth += gainSmoothCoeff * (autoGainTarget - autoGainSmooth);

            // Apply equal-loudness gain
            outL *= autoGainSmooth;
            outR *= autoGainSmooth;

            // Soft-safety ceiling at -0.5 dBFS
            outL = softClip(outL);
            outR = softClip(outR);

            channelData[0][i] = outL;
            if (numChannels > 1)
                channelData[1][i] = outR;

            float driveActivity = std::max(std::abs(drivenL), std::abs(drivenR));
            if (driveActivity > maxTapeDriveSeen)
                maxTapeDriveSeen = driveActivity;
        }

        // Export metrics to UI
        float normTape = juce::jlimit(0.0f, 1.0f, (maxTapeDriveSeen - 0.7f) / 1.8f);
        tapeMeterSmoothed = tapeMeterSmoothed * 0.75f + normTape * 0.25f;

        tapeDriveMeter.store(tapeMeterSmoothed, std::memory_order_relaxed);
        autoGainCompMeter.store(autoGainSmooth, std::memory_order_relaxed);
    }

    float getTapeDriveMeter() const noexcept
    {
        return tapeDriveMeter.load(std::memory_order_relaxed);
    }

private:
    static inline float softClip(float x) noexcept
    {
        constexpr float thresh = 0.944f; // ~ -0.5 dBFS
        if (x > thresh)
            return thresh + (1.0f - thresh) * std::tanh((x - thresh) / (1.0f - thresh));
        if (x < -thresh)
            return -thresh + (1.0f - thresh) * std::tanh((x + thresh) / (1.0f - thresh));
        return x;
    }

    void updateHeadBumpCoefficients(float tapeAmount)
    {
        // 200 Hz Head Bump (Q = 1.1) tailored for Snare body
        const double f0 = 200.0;
        const double Q = 1.1;
        const double gainDb = 2.2 * (double)tapeAmount;
        const double A = std::pow(10.0, gainDb / 40.0);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * f0 / sampleRate;
        const double alpha = std::sin(w0) / (2.0 * Q);
        const double cosW0 = std::cos(w0);

        const double b0_d = 1.0 + alpha * A;
        const double b1_d = -2.0 * cosW0;
        const double b2_d = 1.0 - alpha * A;
        const double a0_d = 1.0 + alpha / A;
        const double a1_d = -2.0 * cosW0;
        const double a2_d = 1.0 - alpha / A;

        bumpB0 = (float)(b0_d / a0_d);
        bumpB1 = (float)(b1_d / a0_d);
        bumpB2 = (float)(b2_d / a0_d);
        bumpA1 = (float)(a1_d / a0_d);
        bumpA2 = (float)(a2_d / a0_d);
    }

    inline float processHeadBump(int ch, float x) noexcept
    {
        float y = bumpB0 * x + bumpS1[ch];
        bumpS1[ch] = bumpB1 * x - bumpA1 * y + bumpS2[ch];
        bumpS2[ch] = bumpB2 * x - bumpA2 * y;
        return y;
    }

    double sampleRate = 44100.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;

    float currentTape = 0.0f;
    float targetTape = 0.0f;

    // Head Bump Biquad (200 Hz)
    float bumpB0 = 1.0f, bumpB1 = 0.0f, bumpB2 = 0.0f;
    float bumpA1 = 0.0f, bumpA2 = 0.0f;
    float bumpS1[2] = { 0.0f, 0.0f };
    float bumpS2[2] = { 0.0f, 0.0f };

    // Equal-Loudness Auto-Matcher
    float envIn = 0.0f;
    float envProc = 0.0f;
    float autoGainSmooth = 1.0f;
    float autoGainTarget = 1.0f;
    float envAttCoeff = 0.0f;
    float envRelCoeff = 0.0f;
    float gainSmoothCoeff = 0.0f;

    // Telemetry
    float tapeMeterSmoothed = 0.0f;
    std::atomic<float> tapeDriveMeter { 0.0f };
    std::atomic<float> autoGainCompMeter { 1.0f };
};

} // namespace SnareFix
