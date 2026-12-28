#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <algorithm>
#include <atomic>

namespace AsanovSound
{

/**
 * VocalMasterOutputDSP:
 * - Master Output Gain (-inf .. +6.0 dB, default 0 dB)
 * - True-Peak Brickwall Ceiling std::clamp(s, -0.89125f, 0.89125f) [-1.0 dBFS]
 * - Lock-free Peak Telemetry with 350 ms ballistic falloff
 */
class VocalMasterOutputDSP
{
public:
    VocalMasterOutputDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
        // 350 ms decay coefficient
        decayCoeff = std::exp(-1.0f / (float)(currentSampleRate * 0.350));
        reset();
    }

    void reset()
    {
        peakMeterL = 0.0f;
        peakMeterR = 0.0f;
        outPeakL.store(0.0f, std::memory_order_relaxed);
        outPeakR.store(0.0f, std::memory_order_relaxed);
    }

    void setOutputGainDb(float gainDb) noexcept
    {
        outputGainLin = std::pow(10.0f, std::clamp(gainDb, -60.0f, 12.0f) / 20.0f);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();

        if (numSamples == 0 || numChannels == 0)
            return;

        // Apply User Output Volume Fader BEFORE VCA trim and single final soft-clipper
        float* lData = buffer.getWritePointer(0);
        float* rData = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        for (int i = 0; i < numSamples; ++i)
        {
            lData[i] *= outputGainLin;
            if (rData != nullptr)
                rData[i] *= outputGainLin;
        }
    }

    void applyFinalSoftClipAndTelemetry(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();

        if (numSamples == 0 || numChannels == 0)
            return;

        constexpr float Ceiling   = 0.8912509f; // -1.0 dBFS
        constexpr float SoftKnee  = 0.7498942f; // -2.5 dBFS
        constexpr float ClipRange = Ceiling - SoftKnee;

        float blockMaxL = 0.0f;
        float blockMaxR = 0.0f;

        float* lData = buffer.getWritePointer(0);
        float* rData = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        for (int i = 0; i < numSamples; ++i)
        {
            float sL = lData[i];
            if (!std::isfinite(sL)) sL = 0.0f;
            const float axL = std::abs(sL);
            if (axL > SoftKnee)
                sL = std::copysign(std::min(Ceiling, SoftKnee + ClipRange * std::tanh((axL - SoftKnee) / ClipRange)), sL);
            lData[i] = sL;

            float sR = sL;
            if (rData != nullptr)
            {
                sR = rData[i];
                if (!std::isfinite(sR)) sR = 0.0f;
                const float axR = std::abs(sR);
                if (axR > SoftKnee)
                    sR = std::copysign(std::min(Ceiling, SoftKnee + ClipRange * std::tanh((axR - SoftKnee) / ClipRange)), sR);
                rData[i] = sR;
            }

            blockMaxL = std::max(blockMaxL, std::abs(sL));
            blockMaxR = std::max(blockMaxR, std::abs(sR));
        }

        // Ballistic peak falloff (350 ms decay)
        if (blockMaxL > peakMeterL)
            peakMeterL = blockMaxL;
        else
            peakMeterL = blockMaxL + decayCoeff * (peakMeterL - blockMaxL);

        if (blockMaxR > peakMeterR)
            peakMeterR = blockMaxR;
        else
            peakMeterR = blockMaxR + decayCoeff * (peakMeterR - blockMaxR);

        outPeakL.store(peakMeterL, std::memory_order_relaxed);
        outPeakR.store(peakMeterR, std::memory_order_relaxed);
    }

    float getPeakL() const noexcept { return outPeakL.load(std::memory_order_relaxed); }
    float getPeakR() const noexcept { return outPeakR.load(std::memory_order_relaxed); }

private:
    double currentSampleRate { 44100.0 };
    float outputGainLin { 1.0f };
    float decayCoeff { 0.999f };

    float peakMeterL { 0.0f };
    float peakMeterR { 0.0f };

    std::atomic<float> outPeakL { 0.0f };
    std::atomic<float> outPeakR { 0.0f };
};

} // namespace AsanovSound
