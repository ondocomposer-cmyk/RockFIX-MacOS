#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * LeadCleanCrunchCompressorDSP: Opto Tube Sustain Engine for Clean / Crunch Solos.
 * Models an optical leveler (LA-2A / Tube-Tech CL1B) with a soft 4.0 dB knee:
 * - Hardcoded Attack: 12.0 ms (cushions harsh initial pick strike while preserving tactility of bends).
 * - Hardcoded Ratio: 3.5:1.
 * - Detector Sidechain HPF: 110 Hz (ignores subsonic pick slap).
 * - Fader 1: SUSTAIN PUMP (0..100%, drives target GR from 0 up to -8.0 dB with Auto-Makeup).
 * - Fader 2: RELEASE / TAIL (140..450 ms, controls smooth sustain breath).
 * - Zero Snare Ducking: Completely immune from snare ducking to float over the rhythm section.
 */
class LeadCleanCrunchCompressorDSP
{
public:
    LeadCleanCrunchCompressorDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate;

        // Detector Sidechain HPF at 110 Hz
        detectorHpfL.prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
        detectorHpfR.prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
        auto coeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 110.0f, 0.707f);
        detectorHpfL.coefficients = coeffs;
        detectorHpfR.coefficients = coeffs;

        envelope = 0.0f;
        gainReductionDb.store(0.0f, std::memory_order_relaxed);
        updateCoefficients();
    }

    void reset()
    {
        detectorHpfL.reset();
        detectorHpfR.reset();
        envelope = 0.0f;
        gainReductionDb.store(0.0f, std::memory_order_relaxed);
    }

    void setParameters(float sustainPct, float releaseTimeMs) noexcept
    {
        sustainPct = std::clamp(sustainPct, 0.0f, 100.0f);
        releaseTimeMs = std::clamp(releaseTimeMs, 140.0f, 450.0f);

        if (std::abs(sustainPct - paramSustain) > 0.1f ||
            std::abs(releaseTimeMs - paramReleaseMs) > 1.0f)
        {
            paramSustain = sustainPct;
            paramReleaseMs = releaseTimeMs;
            updateCoefficients();
        }
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        if (numSamples <= 0 || currentSampleRate <= 0.0)
            return;

        const int numChannels = std::min(2, buffer.getNumChannels());
        const float* inL = buffer.getReadPointer(0);
        const float* inR = (numChannels > 1) ? buffer.getReadPointer(1) : inL;

        float* outL = buffer.getWritePointer(0);
        float* outR = (numChannels > 1) ? buffer.getWritePointer(1) : outL;

        float maxGRThisBlock = 0.0f;

        // Threshold and ratio constants
        // 0% sustain -> threshold -6 dB (minimal GR), 100% sustain -> threshold -36 dB (deep -8 dB GR)
        const float thresholdDb = -6.0f - (paramSustain * 0.01f) * 30.0f;
        const float ratio = 3.5f;
        const float kneeDb = 4.0f;

        // Auto-Makeup gain calculation
        // Compensates for compressed body and pulls quiet sustain up
        const float maxExpectedGR = (paramSustain * 0.01f) * 8.0f;
        const float autoMakeupDb = maxExpectedGR * 0.75f;
        const float autoMakeupLin = juce::Decibels::decibelsToGain(autoMakeupDb);

        for (int i = 0; i < numSamples; ++i)
        {
            float sL = inL[i];
            float sR = inR[i];

            // 1. Filter detector signal with 110 Hz HPF
            float detL = detectorHpfL.processSample(sL);
            float detR = detectorHpfR.processSample(sR);
            float detSignal = std::max(std::abs(detL), std::abs(detR));

            // 2. Ballistics envelope
            float targetEnv = detSignal;
            if (targetEnv > envelope)
                envelope += attackCoeff * (targetEnv - envelope);
            else
                envelope += releaseCoeff * (targetEnv - envelope);

            // 3. Opto Soft-Knee gain reduction computation
            float envDb = juce::Decibels::gainToDecibels(std::max(envelope, 1e-6f));
            float grDb = 0.0f;

            if (envDb <= thresholdDb - kneeDb * 0.5f)
            {
                grDb = 0.0f;
            }
            else if (envDb >= thresholdDb + kneeDb * 0.5f)
            {
                grDb = (1.0f - 1.0f / ratio) * (thresholdDb - envDb);
            }
            else
            {
                // Quadratic spline soft-knee transition
                float diff = envDb - thresholdDb + kneeDb * 0.5f;
                grDb = (1.0f - 1.0f / ratio) * (diff * diff) / (2.0f * kneeDb) * -1.0f;
            }

            // Cap maximum gain reduction at -10.0 dB
            grDb = std::clamp(grDb, -10.0f, 0.0f);
            if (std::abs(grDb) > maxGRThisBlock)
                maxGRThisBlock = std::abs(grDb);

            float compGainLin = juce::Decibels::decibelsToGain(grDb) * autoMakeupLin;

            // 4. Apply compression + auto-makeup to audio
            outL[i] = sL * compGainLin;
            if (numChannels > 1)
                outR[i] = sR * compGainLin;
        }

        // Store peak gain reduction for UI metering
        gainReductionDb.store(maxGRThisBlock, std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept
    {
        return gainReductionDb.load(std::memory_order_relaxed);
    }

private:
    double currentSampleRate { 44100.0 };
    float paramSustain { 0.0f };       // 0..100%
    float paramReleaseMs { 280.0f };   // 140..450 ms

    float attackCoeff  { 0.0f };
    float releaseCoeff { 0.0f };
    float envelope     { 0.0f };

    std::atomic<float> gainReductionDb { 0.0f };

    juce::dsp::IIR::Filter<float> detectorHpfL;
    juce::dsp::IIR::Filter<float> detectorHpfR;

    void updateCoefficients()
    {
        if (currentSampleRate <= 0.0)
            return;

        // Hardcoded 12.0 ms attack time
        const float attackTimeSec = 0.012f;
        attackCoeff = 1.0f - std::exp(-1.0f / (attackTimeSec * (float)currentSampleRate));

        // Release time 140..450 ms
        const float releaseTimeSec = std::max(0.010f, paramReleaseMs * 0.001f);
        releaseCoeff = 1.0f - std::exp(-1.0f / (releaseTimeSec * (float)currentSampleRate));
    }
};

} // namespace GuitarFixDSP
