#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * CleanCrunchCompressorDSP:
 * Studio Optical Leveler (Teletronix LA-2A / Tube-Tech CL1B opto-cell character):
 * - Ratio: 3.5:1 with smooth opto-knee
 * - Attack: 15 ms
 * - Release: 80 ms to 160 ms (default 120 ms)
 * - Target Gain Reduction: 3 to 5 dB with automatic makeup compensation
 * - Lock-free real-time GR telemetry for UI
 */
class CleanCrunchCompressorDSP
{
public:
    CleanCrunchCompressorDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
        envDetector = 0.0f;
        gainReductionDb.store(0.0f, std::memory_order_relaxed);

        smoothedDensity.reset(currentSampleRate, 0.030);
        smoothedRelease.reset(currentSampleRate, 0.030);

        smoothedDensity.setCurrentAndTargetValue(0.0f);
        smoothedRelease.setCurrentAndTargetValue(120.0f);

        updateTimeConstants(15.0f, 120.0f);
    }

    void reset() noexcept
    {
        envDetector = 0.0f;
        gainReductionDb.store(0.0f, std::memory_order_relaxed);
    }

    void setParameters(float densityPct, float releaseMs) noexcept
    {
        smoothedDensity.setTargetValue(std::clamp(densityPct, 0.0f, 100.0f));
        smoothedRelease.setTargetValue(std::clamp(releaseMs, 80.0f, 160.0f));
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples) noexcept
    {
        if (numSamples <= 0)
            return;

        const float densityVal = smoothedDensity.getNextValue();
        const float releaseVal = smoothedRelease.getNextValue();

        if (std::abs(releaseVal - lastReleaseMs) > 1.0f)
        {
            lastReleaseMs = releaseVal;
            updateTimeConstants(15.0f, releaseVal);
        }

        // Density 0% = 0 dB threshold / no compression; 100% = heavy opto compression (-24 dB threshold)
        if (densityVal <= 0.5f)
        {
            gainReductionDb.store(0.0f, std::memory_order_relaxed);
            return;
        }

        const float thresholdDb = -4.0f - (densityVal * 0.01f) * 20.0f; // -4 dB to -24 dB
        constexpr float ratio = 3.5f;
        constexpr float kneeWidthDb = 6.0f;

        const int numChannels = buffer.getNumChannels();
        float* chL = buffer.getWritePointer(0);
        float* chR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        float maxBlockGrDb = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float sL = chL[i];
            const float sR = (chR != nullptr) ? chR[i] : sL;
            const float peak = std::max(std::abs(sL), std::abs(sR));

            // Peak envelope follower (ballistics: 15 ms attack, 80-160 ms release)
            if (peak > envDetector)
                envDetector += attackCoeff * (peak - envDetector);
            else
                envDetector += releaseCoeff * (peak - envDetector);

            const float envDb = juce::Decibels::gainToDecibels(std::max(1e-5f, envDetector));
            float grDb = 0.0f;

            // Soft-knee opto transfer characteristic
            const float delta = envDb - thresholdDb;
            if (delta > kneeWidthDb * 0.5f)
            {
                grDb = (1.0f - 1.0f / ratio) * delta;
            }
            else if (delta > -kneeWidthDb * 0.5f)
            {
                const float k = (delta + kneeWidthDb * 0.5f) / kneeWidthDb;
                grDb = (1.0f - 1.0f / ratio) * (k * k * kneeWidthDb * 0.5f);
            }

            grDb = std::clamp(grDb, 0.0f, 18.0f);
            if (grDb > maxBlockGrDb)
                maxBlockGrDb = grDb;

            // Auto-Makeup gain (restores ~75% of perceived compressed energy)
            const float autoMakeupDb = grDb * 0.70f;
            const float effectiveGain = juce::Decibels::decibelsToGain(-grDb + autoMakeupDb);

            chL[i] *= effectiveGain;
            if (chR != nullptr)
                chR[i] *= effectiveGain;
        }

        gainReductionDb.store(maxBlockGrDb, std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept
    {
        return gainReductionDb.load(std::memory_order_relaxed);
    }

private:
    void updateTimeConstants(float attackMs, float releaseMs)
    {
        attackCoeff  = 1.0f - std::exp(-1.0f / (float)(currentSampleRate * (attackMs * 0.001)));
        releaseCoeff = 1.0f - std::exp(-1.0f / (float)(currentSampleRate * (releaseMs * 0.001)));
    }

    double currentSampleRate = 44100.0;
    float envDetector = 0.0f;
    float attackCoeff = 0.05f;
    float releaseCoeff = 0.005f;
    float lastReleaseMs = 120.0f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedDensity;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedRelease;

    std::atomic<float> gainReductionDb { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CleanCrunchCompressorDSP)
};

} // namespace GuitarFixDSP
