#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <array>

namespace TomFix
{

/**
 * SaturationDSP: Band-Limited Console / Preamp Saturation (Neve 1073 / API Character) for Toms
 *
 * Tailored specifically for Rack and Floor Toms:
 * 1. Clean Lows (< 550 Hz): Lows and low-mids pass through 100% clean and pristine via a Linkwitz-Riley
 *    crossover, preventing low-end rumble, mud, and intermodulation distortion (IMD).
 * 2. Attack Band Saturation (> 550 Hz): Console preamp transformer non-linearity adds rich 2nd and 3rd harmonics
 *    to the stick transient and attack (2.5 - 5.0 kHz), bringing presence, density, and analog bite.
 * 3. 2x Polyphase IIR Oversampling: Eliminates high-frequency aliasing on high-velocity stick strikes.
 * 4. Transparent Auto-Makeup Gain: Equal-loudness tracking so pushing DRIVE thickens the sound without
 *    causing jarring volume jumps.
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

        // 2x Polyphase IIR Oversampling (zero-latency, alias-free non-linear processing)
        oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false);
        oversampling->initProcessing((size_t)spec.maximumBlockSize);
        oversampling->reset();

        // 4th order Linkwitz-Riley crossover at 550 Hz (2 cascaded 2nd-order Butterworth filters)
        // Perfectly phase-aligned: Low + High sums flat to 0.0 dB
        const double crossFreq = 550.0;
        lpCoeff = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, crossFreq, 0.70710678f);
        hpCoeff = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, crossFreq, 0.70710678f);

        for (int ch = 0; ch < 2; ++ch)
        {
            lpStage1[ch].coefficients = lpCoeff;
            lpStage2[ch].coefficients = lpCoeff;
            hpStage1[ch].coefficients = hpCoeff;
            hpStage2[ch].coefficients = hpCoeff;
        }

        // Auto-gain envelope smoothing
        envAttCoeff = 1.0f - std::exp(-1.0f / (0.0015f * (float)sampleRate));
        envRelCoeff = std::exp(-1.0f / (0.080f * (float)sampleRate));

        splitBufferLow.setSize(2, std::max(1, samplesPerBlock));
        splitBufferHigh.setSize(2, std::max(1, samplesPerBlock));

        reset();
    }

    void reset()
    {
        if (oversampling != nullptr)
            oversampling->reset();

        for (int ch = 0; ch < 2; ++ch)
        {
            lpStage1[ch].reset();
            lpStage2[ch].reset();
            hpStage1[ch].reset();
            hpStage2[ch].reset();
        }

        envIn = 0.0f;
        envProc = 0.0f;
        autoGainTarget = 1.0f;
        autoGainSmooth = 1.0f;

        driveMeterSmoothed = 0.0f;
        driveMeter.store(0.0f, std::memory_order_relaxed);
        autoGainCompMeter.store(1.0f, std::memory_order_relaxed);
    }

    void setParameters(float driveNorm)
    {
        targetDrive = juce::jlimit(0.0f, 1.0f, driveNorm);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        currentDrive = currentDrive * 0.88f + targetDrive * 0.12f;

        // 0% Drive is pure clean bypass
        if (currentDrive < 0.001f && targetDrive < 0.001f)
        {
            driveMeter.store(0.0f, std::memory_order_relaxed);
            autoGainCompMeter.store(1.0f, std::memory_order_relaxed);
            return;
        }

        if (splitBufferLow.getNumSamples() < numSamples || splitBufferLow.getNumChannels() < numChannels)
        {
            splitBufferLow.setSize(std::max(2, numChannels), numSamples, false, false, true);
            splitBufferHigh.setSize(std::max(2, numChannels), numSamples, false, false, true);
        }

        // Copy source to split buffers
        for (int ch = 0; ch < numChannels; ++ch)
        {
            splitBufferLow.copyFrom(ch, 0, buffer, ch, 0, numSamples);
            splitBufferHigh.copyFrom(ch, 0, buffer, ch, 0, numSamples);
        }

        // Split into Low (< 550 Hz) and High (> 550 Hz) via Linkwitz-Riley crossover
        const int channelsToProcess = std::min(numChannels, 2);
        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            juce::dsp::AudioBlock<float> blockLow(splitBufferLow);
            auto chBlockLow = blockLow.getSingleChannelBlock((size_t)ch);
            juce::dsp::ProcessContextReplacing<float> ctxLow(chBlockLow);
            lpStage1[ch].process(ctxLow);
            lpStage2[ch].process(ctxLow);

            juce::dsp::AudioBlock<float> blockHigh(splitBufferHigh);
            auto chBlockHigh = blockHigh.getSingleChannelBlock((size_t)ch);
            juce::dsp::ProcessContextReplacing<float> ctxHigh(chBlockHigh);
            hpStage1[ch].process(ctxHigh);
            hpStage2[ch].process(ctxHigh);
        }

        // Measure input envelope on high band for auto-makeup gain
        float blockMaxIn = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            float s = std::abs(splitBufferHigh.getSample(0, i));
            if (channelsToProcess > 1)
                s = std::max(s, std::abs(splitBufferHigh.getSample(1, i)));
            if (s > blockMaxIn) blockMaxIn = s;
            if (s > envIn)
                envIn += (s - envIn) * envAttCoeff;
            else
                envIn *= envRelCoeff;
        }

        // 2x Polyphase Oversampling on the High/Attack Band
        juce::dsp::AudioBlock<float> hiBlock(splitBufferHigh);
        auto osBlock = oversampling->processSamplesUp(hiBlock);
        const size_t osNumSamples = osBlock.getNumSamples();

        float* osChannelData[2] = {
            osBlock.getChannelPointer(0),
            channelsToProcess > 1 ? osBlock.getChannelPointer(1) : osBlock.getChannelPointer(0)
        };

        // Console Preamp Drive parameters:
        // Input gain: +0 dB to +18 dB
        const float driveGain = 1.0f + currentDrive * 4.5f;
        // Asymmetric transformer saturation shape
        const float asym = 0.12f * currentDrive;

        float blockMaxSaturation = 0.0f;

        for (size_t i = 0; i < osNumSamples; ++i)
        {
            for (int ch = 0; ch < channelsToProcess; ++ch)
            {
                float x = osChannelData[ch][i] * driveGain;

                // Console transformer transfer curve:
                // Smooth tanh core with subtle 2nd harmonic warmth
                float xOffset = x + asym * (x * std::abs(x));
                float saturated = std::tanh(xOffset);

                // Slight transformer core compression
                saturated = 0.92f * saturated + 0.08f * std::tanh(2.0f * saturated);

                float diff = std::abs(saturated - x);
                if (diff > blockMaxSaturation)
                    blockMaxSaturation = diff;

                osChannelData[ch][i] = saturated;
            }
        }

        oversampling->processSamplesDown(hiBlock);

        // Auto-Makeup Gain on High Band
        float blockMaxProc = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            float s = std::abs(splitBufferHigh.getSample(0, i));
            if (channelsToProcess > 1)
                s = std::max(s, std::abs(splitBufferHigh.getSample(1, i)));
            if (s > blockMaxProc) blockMaxProc = s;
            if (s > envProc)
                envProc += (s - envProc) * envAttCoeff;
            else
                envProc *= envRelCoeff;
        }

        if (envProc > 0.005f && envIn > 0.005f)
        {
            float ratio = envIn / envProc;
            autoGainTarget = juce::jlimit(0.35f, 1.25f, ratio);
        }
        else
        {
            autoGainTarget = 1.0f / std::sqrt(driveGain);
        }

        // Recombine: Clean Low band (< 550 Hz) + Saturated High band (> 550 Hz)
        for (int i = 0; i < numSamples; ++i)
        {
            autoGainSmooth += (autoGainTarget - autoGainSmooth) * 0.004f;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                int filterCh = std::min(ch, 1);
                float lowSample  = splitBufferLow.getSample(filterCh, i);
                float highSample = splitBufferHigh.getSample(filterCh, i) * autoGainSmooth;
                buffer.setSample(ch, i, lowSample + highSample);
            }
        }

        // Telemetry update
        driveMeterSmoothed = driveMeterSmoothed * 0.85f + std::clamp(blockMaxSaturation * 0.5f, 0.0f, 1.0f) * 0.15f;
        driveMeter.store(driveMeterSmoothed, std::memory_order_relaxed);
        autoGainCompMeter.store(autoGainSmooth, std::memory_order_relaxed);
    }

    float getDriveMeter() const noexcept      { return driveMeter.load(std::memory_order_relaxed); }
    float getAutoGainComp() const noexcept    { return autoGainCompMeter.load(std::memory_order_relaxed); }

private:
    double sampleRate = 44100.0;

    float currentDrive = 0.0f;
    float targetDrive  = 0.0f;

    // Linkwitz-Riley 4th order crossover at 550 Hz (2 cascaded 2nd order Butterworth per band)
    juce::dsp::IIR::Coefficients<float>::Ptr lpCoeff;
    juce::dsp::IIR::Coefficients<float>::Ptr hpCoeff;

    std::array<juce::dsp::IIR::Filter<float>, 2> lpStage1;
    std::array<juce::dsp::IIR::Filter<float>, 2> lpStage2;
    std::array<juce::dsp::IIR::Filter<float>, 2> hpStage1;
    std::array<juce::dsp::IIR::Filter<float>, 2> hpStage2;

    juce::AudioBuffer<float> splitBufferLow;
    juce::AudioBuffer<float> splitBufferHigh;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;

    float envAttCoeff = 0.05f;
    float envRelCoeff = 0.999f;
    float envIn = 0.0f;
    float envProc = 0.0f;
    float autoGainTarget = 1.0f;
    float autoGainSmooth = 1.0f;

    float driveMeterSmoothed = 0.0f;
    std::atomic<float> driveMeter { 0.0f };
    std::atomic<float> autoGainCompMeter { 1.0f };
};

} // namespace TomFix
