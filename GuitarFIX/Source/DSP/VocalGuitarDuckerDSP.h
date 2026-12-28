#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "InterPluginVocalBus.h"
#include <algorithm>
#include <cmath>

namespace AsanovSound
{

/**
 * VocalGuitarDuckerDSP: Hidden vocal sidechain dynamic pocket ducker (Cascade 2).
 * Carves out 1.2 - 3.5 kHz (centered at 2.2 kHz, Q=1.0) by up to -2.0 dB when lead vocal is active.
 * Attack 15ms, Release 60ms, Ratio 3:1.
 * Completely transparent (0.0 dB) when vocal is silent or absent.
 */
class VocalGuitarDuckerDSP
{
public:
    VocalGuitarDuckerDSP() = default;

    void configure(float freqHz, float qVal, float maxCutDb, float attackMs, float releaseMs) noexcept
    {
        centerFreqHz = std::clamp(freqHz, 200.0f, 12000.0f);
        qFactor      = std::clamp(qVal, 0.3f, 8.0f);
        maxDuckDb    = std::clamp(maxCutDb, 0.0f, 12.0f);
        attackSec    = std::max(0.001f, attackMs * 0.001f);
        releaseSec   = std::max(0.005f, releaseMs * 0.001f);
        updateCoefficients(currentDuckingDb);
    }

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
        reset();
    }

    void reset()
    {
        bellStateL1 = bellStateL2 = 0.0f;
        bellStateR1 = bellStateR2 = 0.0f;

        currentDuckingDb = 0.0f;
        targetDuckingDb = 0.0f;
        detectorEnv = 0.0f;

        smoothedDuckingDb.reset(currentSampleRate, 0.015); // 15 ms smoothing
        smoothedDuckingDb.setCurrentAndTargetValue(0.0f);

        updateCoefficients(0.0f);
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        if (numSamples <= 0)
            return;

        const int numChannels = buffer.getNumChannels();
        if (numChannels == 0)
            return;

        auto& vocalBus = InterPluginVocalBus::getInstance();
        const float vocalRms = vocalBus.getFreshVocalRms(200);

        float targetDb = 0.0f;
        if (vocalRms > 3.16e-3f) // Minimum gate floor: -50 dBFS
        {
            const float vocalDb = 20.0f * std::log10(vocalRms + 1e-12f);
            // Nominal singing threshold: -30.0 dBFS
            constexpr float kVocalThresholdDb = -30.0f;
            if (vocalDb > kVocalThresholdDb)
            {
                const float excessDb = vocalDb - kVocalThresholdDb;
                // Ratio 3:1 dynamic slope
                const float rawDuck = excessDb * (1.0f - 1.0f / 3.0f) * 0.35f;
                targetDb = std::clamp(rawDuck, 0.0f, maxDuckDb);
            }
        }

        targetDuckingDb = targetDb;

        const float attackCoeff  = std::exp(-1.0f / (float)(currentSampleRate * (double)attackSec));
        const float releaseCoeff = std::exp(-1.0f / (float)(currentSampleRate * (double)releaseSec));

        float* channelL = buffer.getWritePointer(0);
        float* channelR = (numChannels > 1) ? buffer.getWritePointer(1) : channelL;

        for (int i = 0; i < numSamples; ++i)
        {
            // Envelope ballistics for ducking depth
            if (targetDuckingDb > detectorEnv)
                detectorEnv = attackCoeff * detectorEnv + (1.0f - attackCoeff) * targetDuckingDb;
            else
                detectorEnv = releaseCoeff * detectorEnv + (1.0f - releaseCoeff) * targetDuckingDb;

            smoothedDuckingDb.setTargetValue(detectorEnv);
            const float smoothDuck = smoothedDuckingDb.getNextValue();

            if (std::abs(smoothDuck - currentDuckingDb) > 0.02f)
            {
                currentDuckingDb = smoothDuck;
                updateCoefficients(currentDuckingDb);
            }

            // Quick bypass optimization if ducking is zero
            if (currentDuckingDb < 0.01f)
                continue;

            const float inL = channelL[i];
            const float inR = channelR[i];

            // Direct Form II Transposed Peaking EQ (2.2 kHz, Q=1.0)
            const float outL = bellB0 * inL + bellStateL1;
            bellStateL1 = bellB1 * inL - bellA1 * outL + bellStateL2;
            bellStateL2 = bellB2 * inL - bellA2 * outL;

            const float outR = bellB0 * inR + bellStateR1;
            bellStateR1 = bellB1 * inR - bellA1 * outR + bellStateR2;
            bellStateR2 = bellB2 * inR - bellA2 * outR;

            channelL[i] = outL;
            if (numChannels > 1)
                channelR[i] = outR;
        }
    }

    float getCurrentGainReductionDb() const noexcept { return currentDuckingDb; }
    bool isVocalConnected() const noexcept { return InterPluginVocalBus::getInstance().isVocalActive(); }

private:
    double currentSampleRate { 44100.0 };

    // Dynamic Bell 2.2 kHz (Q=1.0) coefficients
    float bellB0 { 1.0f }, bellB1 { 0.0f }, bellB2 { 0.0f };
    float bellA1 { 0.0f }, bellA2 { 0.0f };
    float bellStateL1 { 0.0f }, bellStateL2 { 0.0f };
    float bellStateR1 { 0.0f }, bellStateR2 { 0.0f };

    float targetDuckingDb { 0.0f };
    float currentDuckingDb { 0.0f };
    float detectorEnv { 0.0f };
    juce::SmoothedValue<float> smoothedDuckingDb;

    float centerFreqHz { 2200.0f };
    float qFactor      { 1.0f };
    float maxDuckDb    { 2.0f };
    float attackSec    { 0.015f };
    float releaseSec   { 0.060f };

    void updateCoefficients(float duckDb)
    {
        const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)centerFreqHz / currentSampleRate;
        const double cosW0 = std::cos(w0);
        const double sinW0 = std::sin(w0);
        const double Q = (double)qFactor;
        const double alpha = sinW0 / (2.0 * Q);

        // Cut by duckDb (gainDb = -duckDb)
        const double gainDb = -static_cast<double>(duckDb);
        const double A = std::pow(10.0, gainDb / 40.0);

        const double a0 = 1.0 + alpha / A;
        bellB0 = (float)((1.0 + alpha * A) / a0);
        bellB1 = (float)((-2.0 * cosW0) / a0);
        bellB2 = (float)((1.0 - alpha * A) / a0);
        bellA1 = (float)((-2.0 * cosW0) / a0);
        bellA2 = (float)((1.0 - alpha / A) / a0);
    }

    JUCE_DECLARE_NON_COPYABLE(VocalGuitarDuckerDSP)
};

} // namespace AsanovSound
