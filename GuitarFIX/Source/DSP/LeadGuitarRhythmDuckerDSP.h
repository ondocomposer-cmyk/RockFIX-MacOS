#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "../Common/InterPluginLeadBus.h"
#include "InterPluginVocalBus.h"
#include <algorithm>
#include <cmath>

namespace AsanovSound
{

enum class RhythmDuckerTarget
{
    RhythmDist,   // Receiver 1: Mid-channel 2.2 kHz (Q=1.4) up to -2.2 dB, Mid broadband up to -1.0 dB. Attack 10ms, Release 80ms.
    CleanCrunch   // Receiver 2: Stereo 2.0 kHz (Q=1.3) up to -2.0 dB, Stereo broadband up to -0.8 dB. Attack 15ms, Release 115ms.
};

/**
 * LeadGuitarRhythmDuckerDSP:
 * Automatic zero-UI inter-plugin sidechain ducker from Lead Guitars to Rhythm Guitars.
 * Features:
 * - Multi-Lead Peak Maxing support via InterPluginLeadBus
 * - Formant Bell cut (2.2 kHz Mid for RHY DIST, 2.0 kHz Stereo for CLEAN / CRUNCH)
 * - Broadband micro-ducking
 * - Rule 1: Vocal -> Lead priority (std::min in negative dB)
 * - Rule 2: 50% suppression of lead ducking when lead vocal is active
 * - Rule 3: Absolute safety cap of -3.5 dB total GR (std::clamp)
 * - Real-Time Safe: zero heap allocations, sub-block updates
 */
class LeadGuitarRhythmDuckerDSP
{
public:
    explicit LeadGuitarRhythmDuckerDSP(RhythmDuckerTarget target = RhythmDuckerTarget::RhythmDist)
        : targetType(target)
    {
    }

    void setTargetType(RhythmDuckerTarget target) noexcept
    {
        targetType = target;
        reset();
    }

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
        reset();
    }

    void reset()
    {
        bellStateMid1 = bellStateMid2 = 0.0f;
        bellStateL1 = bellStateL2 = 0.0f;
        bellStateR1 = bellStateR2 = 0.0f;

        currentBellCutDb = 0.0f;
        currentBroadbandDuckDb = 0.0f;
        detectorEnv = 0.0f;
        subBlockSampleCounter = 0;

        smoothedBellCutDb.reset(currentSampleRate, 0.015);
        smoothedBellCutDb.setCurrentAndTargetValue(0.0f);

        smoothedBroadbandDuckDb.reset(currentSampleRate, 0.015);
        smoothedBroadbandDuckDb.setCurrentAndTargetValue(0.0f);

        updateCoefficients(0.0f);
    }

    /**
     * Process block with external priority signals from Vocal and Snare duckers.
     * @param buffer Audio buffer (in-place)
     * @param numSamples Number of samples to process
     * @param externalVocalDuckDb Negative dB from vocal ducker (0.0 to -2.0 dB)
     * @param externalSnareDuckDb Negative dB from snare ducker (0.0 to -4.5 dB)
     */
    void process(juce::AudioBuffer<float>& buffer, int numSamples,
                 float externalVocalDuckDb = 0.0f, float externalSnareDuckDb = 0.0f)
    {
        if (numSamples <= 0)
            return;

        const int numChannels = buffer.getNumChannels();
        if (numChannels == 0)
            return;

        auto& leadBus = InterPluginLeadBus::getInstance();
        const bool isLeadActive = leadBus.isLeadActive();

        // 1. Calculate target ducking from Lead Guitar
        float rawLeadBellCutDb = 0.0f;
        float rawLeadBroadbandDb = 0.0f;

        const float maxBellCut = (targetType == RhythmDuckerTarget::RhythmDist) ? -2.2f : -2.0f;
        const float maxBroadbandCut = (targetType == RhythmDuckerTarget::RhythmDist) ? -1.0f : -0.8f;

        if (isLeadActive)
        {
            const float leadEnv = leadBus.getLeadEnvelope();
            const float leadRms = leadBus.getLatestLeadRms();
            const float effSignal = std::max(leadEnv, leadRms);

            if (effSignal > 1.0e-5f)
            {
                const float leadDb = 20.0f * std::log10(effSignal);
                constexpr float kLeadThreshDb = -32.0f;
                if (leadDb > kLeadThreshDb)
                {
                    const float normExcess = std::clamp((leadDb - kLeadThreshDb) / 18.0f, 0.0f, 1.0f);
                    rawLeadBellCutDb = maxBellCut * normExcess;
                    rawLeadBroadbandDb = maxBroadbandCut * normExcess;
                }
                else
                {
                    // Minimal baseline duck while lead is playing
                    rawLeadBellCutDb = maxBellCut * 0.35f;
                    rawLeadBroadbandDb = maxBroadbandCut * 0.35f;
                }
            }
        }

        // 2. Rule 2: 50% suppression when lead vocal is active
        auto& vocalBus = InterPluginVocalBus::getInstance();
        bool isVocalActive = vocalBus.isLeadVocalActive() || vocalBus.isVocalActive();
        if (isVocalActive)
        {
            const float vocalLevel = std::max(vocalBus.getLeadVocalEnvelope(), vocalBus.getLatestVocalRms());
            if (vocalLevel > 1.0e-4f)
            {
                const float vocalDb = 20.0f * std::log10(vocalLevel);
                if (vocalDb > -32.0f)
                {
                    rawLeadBellCutDb *= 0.5f;
                    rawLeadBroadbandDb *= 0.5f;
                }
            }
        }

        // 3. Rule 1: Priority Vocal -> Lead (effectiveFormantDuckDb = std::min(vocalDuckDb, leadDuckDb) in negative dB)
        // Note: externalVocalDuckDb is passed as negative dB (or 0.0 dB)
        const float effectiveFormantDuckDb = std::min(externalVocalDuckDb, rawLeadBellCutDb);

        // 4. Rule 3: Absolute Safety GR Cap (clamped between -3.5 dB and 0.0 dB)
        // totalMidHighCutDb = std::clamp(snareDuckDb + effectiveFormantDuckDb, -3.5f, 0.0f)
        const float totalMidHighCutDb = std::clamp(externalSnareDuckDb + effectiveFormantDuckDb, -3.5f, 0.0f);

        // Target Bell Cut for this ducker (isolating lead contribution respecting cap)
        const float targetBellCutDb = std::clamp(totalMidHighCutDb - externalSnareDuckDb, maxBellCut, 0.0f);
        const float targetBroadbandDb = rawLeadBroadbandDb;

        // Ballistics:
        // RhythmDist: Attack 10 ms, Release 80 ms
        // CleanCrunch: Attack 15 ms, Release 115 ms
        const float atkMs = (targetType == RhythmDuckerTarget::RhythmDist) ? 0.010f : 0.015f;
        const float relMs = (targetType == RhythmDuckerTarget::RhythmDist) ? 0.080f : 0.115f;

        const float attackCoeff = std::exp(-1.0f / (float)(currentSampleRate * atkMs));
        const float releaseCoeff = std::exp(-1.0f / (float)(currentSampleRate * relMs));

        float* channelL = buffer.getWritePointer(0);
        float* channelR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        for (int i = 0; i < numSamples; ++i)
        {
            // Envelope detection (targetBellCutDb is negative, more negative means deeper cut)
            if (targetBellCutDb < detectorEnv)
                detectorEnv = attackCoeff * detectorEnv + (1.0f - attackCoeff) * targetBellCutDb;
            else
                detectorEnv = releaseCoeff * detectorEnv + (1.0f - releaseCoeff) * targetBellCutDb;

            smoothedBellCutDb.setTargetValue(detectorEnv);
            const float smoothBell = smoothedBellCutDb.getNextValue();

            smoothedBroadbandDuckDb.setTargetValue(targetBroadbandDb);
            const float smoothBroadband = smoothedBroadbandDuckDb.getNextValue();

            // Sub-block coefficient updates (every 16 samples)
            if (++subBlockSampleCounter >= 16)
            {
                subBlockSampleCounter = 0;
                if (std::abs(smoothBell - currentBellCutDb) > 0.02f)
                {
                    currentBellCutDb = smoothBell;
                    updateCoefficients(currentBellCutDb);
                }
                currentBroadbandDuckDb = smoothBroadband;
            }

            const float broadbandGain = std::pow(10.0f, currentBroadbandDuckDb / 20.0f);

            if (targetType == RhythmDuckerTarget::RhythmDist)
            {
                // Receiver 1: Mid-channel Formant Cut + Mid Broadband micro-duck
                if (channelR != nullptr)
                {
                    const float inL = channelL[i];
                    const float inR = channelR[i];
                    const float mid = 0.5f * (inL + inR);
                    const float side = 0.5f * (inL - inR);

                    // Process Mid-channel through Bell filter
                    const float filteredMid = b0 * mid + bellStateMid1;
                    bellStateMid1 = b1 * mid - a1 * filteredMid + bellStateMid2;
                    bellStateMid2 = b2 * mid - a2 * filteredMid;

                    // Apply broadband ducking to Mid-channel
                    const float duckedMid = filteredMid * broadbandGain;

                    // Reconstruct stereo
                    channelL[i] = duckedMid + side;
                    channelR[i] = duckedMid - side;
                }
                else
                {
                    // Mono
                    const float inM = channelL[i];
                    const float filteredM = b0 * inM + bellStateMid1;
                    bellStateMid1 = b1 * inM - a1 * filteredM + bellStateMid2;
                    bellStateMid2 = b2 * inM - a2 * filteredM;
                    channelL[i] = filteredM * broadbandGain;
                }
            }
            else
            {
                // Receiver 2: CleanCrunch (Stereo Formant Cut + Broadband duck)
                const float inL = channelL[i];
                const float filteredL = b0 * inL + bellStateL1;
                bellStateL1 = b1 * inL - a1 * filteredL + bellStateL2;
                bellStateL2 = b2 * inL - a2 * filteredL;
                channelL[i] = filteredL * broadbandGain;

                if (channelR != nullptr)
                {
                    const float inR = channelR[i];
                    const float filteredR = b0 * inR + bellStateR1;
                    bellStateR1 = b1 * inR - a1 * filteredR + bellStateR2;
                    bellStateR2 = b2 * inR - a2 * filteredR;
                    channelR[i] = filteredR * broadbandGain;
                }
            }
        }
    }

    bool isLeadDuckingActive() const noexcept
    {
        return InterPluginLeadBus::getInstance().isLeadActive();
    }

    float getCurrentGainReductionDb() const noexcept
    {
        return currentBellCutDb + currentBroadbandDuckDb;
    }

private:
    RhythmDuckerTarget targetType { RhythmDuckerTarget::RhythmDist };
    double currentSampleRate { 44100.0 };

    float currentBellCutDb { 0.0f };
    float currentBroadbandDuckDb { 0.0f };
    float detectorEnv { 0.0f };
    int subBlockSampleCounter { 0 };

    juce::SmoothedValue<float> smoothedBellCutDb;
    juce::SmoothedValue<float> smoothedBroadbandDuckDb;

    // Filter states
    float bellStateMid1 { 0.0f }, bellStateMid2 { 0.0f };
    float bellStateL1 { 0.0f }, bellStateL2 { 0.0f };
    float bellStateR1 { 0.0f }, bellStateR2 { 0.0f };

    // Biquad coefficients
    float b0 { 1.0f };
    float b1 { 0.0f };
    float b2 { 0.0f };
    float a1 { 0.0f };
    float a2 { 0.0f };

    void updateCoefficients(float duckingCutDb)
    {
        // Frequency and Q according to target:
        // RhythmDist: 2200 Hz, Q = 1.4
        // CleanCrunch: 2000 Hz, Q = 1.3
        const float f0 = (targetType == RhythmDuckerTarget::RhythmDist) ? 2200.0f : 2000.0f;
        const float Q  = (targetType == RhythmDuckerTarget::RhythmDist) ? 1.4f   : 1.3f;

        // duckingCutDb is negative (cut)
        const float gainDb = duckingCutDb;

        const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0 / currentSampleRate;
        const double alpha = std::sin(w0) / (2.0 * (double)Q);
        const double A = std::pow(10.0, (double)gainDb / 40.0);
        const double cos_w0 = std::cos(w0);

        const double a0 = 1.0 + alpha / A;
        b0 = (float)((1.0 + alpha * A) / a0);
        b1 = (float)((-2.0 * cos_w0) / a0);
        b2 = (float)((1.0 - alpha * A) / a0);
        a1 = (float)((-2.0 * cos_w0) / a0);
        a2 = (float)((1.0 - alpha / A) / a0);
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadGuitarRhythmDuckerDSP)
};

} // namespace AsanovSound
