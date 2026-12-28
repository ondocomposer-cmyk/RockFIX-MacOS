#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include "InterPluginVocalBus.h"

namespace AsanovSound
{

/**
 * LeadToBackingDuckerDSP:
 * Autonomous hidden inter-plugin sidechain ducker for VocalFIX (Lead Vocal -> Backing / Harmony).
 *
 * Activated only in [ BACKING / HARMONY ] mode.
 * Cascade 1: Dynamic Formant Bell Filter (Fc = 2.0 kHz, Q = 1.2, up to -3.0 dB)
 * Cascade 2: Broadband Gain Ducking (up to -1.8 dB)
 * Ballistics: Attack 12 ms, Release 95 ms
 * Sidechain Threshold: -28.0 dBFS with 6.0 dB Soft-Knee
 * Real-Time Safe: Zero heap allocations, zero mutexes, sub-block coefficient smoothing.
 */
class LeadToBackingDuckerDSP
{
public:
    LeadToBackingDuckerDSP() = default;

    void prepare(double newSampleRate, int /*samplesPerBlock*/)
    {
        sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 44100.0;

        alphaAtk = std::exp(-1.0f / (0.012f * static_cast<float>(sampleRate)));
        alphaRel = std::exp(-1.0f / (0.095f * static_cast<float>(sampleRate)));

        smoothedBellGainDb.reset(sampleRate, 0.015); // 15 ms ramp
        smoothedBellGainDb.setCurrentAndTargetValue(0.0f);

        smoothedBroadbandGain.reset(sampleRate, 0.015);
        smoothedBroadbandGain.setCurrentAndTargetValue(1.0f);

        detectorEnv = 0.0f;
        reset();
        updateBellCoefficients(0.0f);
    }

    void reset()
    {
        z1[0] = z1[1] = 0.0f;
        z2[0] = z2[1] = 0.0f;
        detectorEnv = 0.0f;
        smoothedBellGainDb.setCurrentAndTargetValue(0.0f);
        smoothedBroadbandGain.setCurrentAndTargetValue(1.0f);
        duckingActive.store(false, std::memory_order_relaxed);
        currentBellDb.store(0.0f, std::memory_order_relaxed);
        currentBroadbandDb.store(0.0f, std::memory_order_relaxed);
        leadConnected.store(false, std::memory_order_relaxed);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();

        if (numSamples == 0 || numChannels == 0)
            return;

        // 1. Query InterPluginVocalBus for Lead Vocal envelope
        auto& vocalBus = InterPluginVocalBus::getInstance();
        const bool isLeadActive = vocalBus.isLeadVocalActive();
        leadConnected.store(isLeadActive, std::memory_order_relaxed);

        const float rawLeadPeak = isLeadActive ? vocalBus.getLeadVocalEnvelope() : 0.0f;

        // 2. Track detector envelope with asymmetric ballistics (Attack 12ms / Release 95ms)
        for (int i = 0; i < numSamples; ++i)
        {
            if (rawLeadPeak > detectorEnv)
                detectorEnv = alphaAtk * detectorEnv + (1.0f - alphaAtk) * rawLeadPeak;
            else
                detectorEnv = alphaRel * detectorEnv + (1.0f - alphaRel) * rawLeadPeak;
        }

        // 3. Sidechain Threshold (-28.0 dBFS) & Soft-Knee (6.0 dB)
        float targetBellDb = 0.0f;
        float targetBroadbandDb = 0.0f;

        if (detectorEnv > 1.0e-5f)
        {
            const float envDb = 20.0f * std::log10(detectorEnv);
            constexpr float thresholdDb = -28.0f;
            constexpr float kneeDb = 6.0f;
            constexpr float halfKnee = kneeDb * 0.5f;

            float overshoot = 0.0f;
            if (envDb <= (thresholdDb - halfKnee))
            {
                overshoot = 0.0f;
            }
            else if (envDb >= (thresholdDb + halfKnee))
            {
                overshoot = envDb - thresholdDb;
            }
            else
            {
                float diff = envDb - thresholdDb + halfKnee;
                overshoot = (diff * diff) / (2.0f * kneeDb);
            }

            if (overshoot > 0.001f)
            {
                // Full suppression depth reached at ~12 dB overshoot (~ -16 dBFS normal vocal)
                const float factor = std::clamp(overshoot / 12.0f, 0.0f, 1.0f);

                // Cascade 1: Dynamic Bell Fc = 2.0 kHz (up to -3.0 dB)
                targetBellDb = std::clamp(-3.0f * factor, -3.0f, 0.0f);

                // Cascade 2: Broadband Ducking (up to -1.8 dB)
                targetBroadbandDb = std::clamp(-1.8f * factor, -1.8f, 0.0f);
            }
        }

        smoothedBellGainDb.setTargetValue(targetBellDb);
        const float targetGainLin = juce::Decibels::decibelsToGain(targetBroadbandDb);
        smoothedBroadbandGain.setTargetValue(targetGainLin);

        // Telemetry update
        const bool active = (targetBellDb < -0.1f || targetBroadbandDb < -0.1f);
        duckingActive.store(active, std::memory_order_relaxed);
        currentBellDb.store(targetBellDb, std::memory_order_relaxed);
        currentBroadbandDb.store(targetBroadbandDb, std::memory_order_relaxed);

        // 4. Sub-block audio processing (16-sample sub-blocks for zipper-noise-free coefficient update)
        float* chL = buffer.getWritePointer(0);
        float* chR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        constexpr int subBlockSize = 16;
        for (int i = 0; i < numSamples; i += subBlockSize)
        {
            const int currentSubBlock = std::min(subBlockSize, numSamples - i);

            // Update 2.0 kHz bell coefficients with smoothed gain
            const float currentBellGainDb = smoothedBellGainDb.getNextValue();
            updateBellCoefficients(currentBellGainDb);

            for (int s = 0; s < currentSubBlock; ++s)
            {
                const int idx = i + s;
                const float gainLin = smoothedBroadbandGain.getNextValue();

                // Left channel
                float sampL = chL[idx];
                sampL = processBellSample(0, sampL);
                chL[idx] = sampL * gainLin;

                // Right channel
                if (chR != nullptr)
                {
                    float sampR = chR[idx];
                    sampR = processBellSample(1, sampR);
                    chR[idx] = sampR * gainLin;
                }
            }
        }
    }

    // Telemetry getters for UI / Footer Status Strip
    bool isDuckingActive() const noexcept { return duckingActive.load(std::memory_order_relaxed); }
    bool isLeadConnected() const noexcept { return leadConnected.load(std::memory_order_relaxed); }
    float getCurrentBellDuckDb() const noexcept { return currentBellDb.load(std::memory_order_relaxed); }
    float getCurrentBroadbandDuckDb() const noexcept { return currentBroadbandDb.load(std::memory_order_relaxed); }

private:
    void updateBellCoefficients(float gainDb)
    {
        // Bypass calculation if gain is practically 0 dB
        if (std::abs(gainDb) < 0.01f)
        {
            b0_ = 1.0f;
            b1_ = 0.0f;
            b2_ = 0.0f;
            a1_ = 0.0f;
            a2_ = 0.0f;
            return;
        }

        const float A = std::pow(10.0f, gainDb / 40.0f);
        constexpr float fc = 2000.0f;
        constexpr float q = 1.2f;

        const float w0 = 2.0f * juce::MathConstants<float>::pi * fc / static_cast<float>(sampleRate);
        const float alpha = std::sin(w0) / (2.0f * q);
        const float cosw0 = std::cos(w0);

        const float b0 = 1.0f + alpha * A;
        const float b1 = -2.0f * cosw0;
        const float b2 = 1.0f - alpha * A;
        const float a0 = 1.0f + alpha / A;
        const float a1 = -2.0f * cosw0;
        const float a2 = 1.0f - alpha / A;

        const float invA0 = 1.0f / a0;
        b0_ = b0 * invA0;
        b1_ = b1 * invA0;
        b2_ = b2 * invA0;
        a1_ = a1 * invA0;
        a2_ = a2 * invA0;
    }

    inline float processBellSample(int ch, float in) noexcept
    {
        const float out = b0_ * in + z1[ch];
        z1[ch] = b1_ * in - a1_ * out + z2[ch];
        z2[ch] = b2_ * in - a2_ * out;
        return out;
    }

    double sampleRate { 44100.0 };
    float alphaAtk { 0.99f };
    float alphaRel { 0.999f };
    float detectorEnv { 0.0f };

    juce::SmoothedValue<float> smoothedBellGainDb;
    juce::SmoothedValue<float> smoothedBroadbandGain;

    // Biquad filter Direct Form II Transposed coefficients
    float b0_ { 1.0f };
    float b1_ { 0.0f };
    float b2_ { 0.0f };
    float a1_ { 0.0f };
    float a2_ { 0.0f };

    // State memory for 2 channels
    float z1[2] { 0.0f, 0.0f };
    float z2[2] { 0.0f, 0.0f };

    // Lock-free telemetry atomics
    std::atomic<bool> duckingActive { false };
    std::atomic<bool> leadConnected { false };
    std::atomic<float> currentBellDb { 0.0f };
    std::atomic<float> currentBroadbandDb { 0.0f };
};

} // namespace AsanovSound
