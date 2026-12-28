#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * LeadDistCompressorDSP: Opto/FET Soft-Knee Solo Sustain Compressor.
 * Tailored specifically for High-Gain Lead Guitar Solos:
 * - Fixed Ratio: 4:1
 * - Attack Time: 18.0 ms (cushions aggressive pick clicks without dulling fast legato)
 * - Detector Sidechain HPF: 140 Hz (prevents low-frequency palm-mutes from pulling down sustain)
 * - Auto-Makeup Gain: Gain_makeup = 10^(CurrentGR * 0.70 / 20.0)
 * - Fader 1: SUSTAIN / DENSITY (0%..100%, 0% = Clean Bypass, 100% = capped strictly at -5.0 dB GR)
 * - Fader 2: RELEASE (60..350 ms, default 180 ms)
 * - Snare Sidechain Ducker is completely excluded (solo floats continuously).
 */
class LeadDistCompressorDSP
{
public:
    LeadDistCompressorDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;

        // Detector Sidechain HPF at 140 Hz
        detectorHpfL.prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });
        detectorHpfR.prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });
        auto coeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 140.0f, 0.707f);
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
        releaseTimeMs = std::clamp(releaseTimeMs, 60.0f, 350.0f);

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

        // If sustain is 0%, complete clean bypass
        if (paramSustain <= 0.001f)
        {
            gainReductionDb.store(0.0f, std::memory_order_relaxed);
            return;
        }

        const int numChannels = std::min(2, buffer.getNumChannels());
        const float* inL = buffer.getReadPointer(0);
        const float* inR = (numChannels > 1) ? buffer.getReadPointer(1) : inL;

        float* outL = buffer.getWritePointer(0);
        float* outR = (numChannels > 1) ? buffer.getWritePointer(1) : outL;

        float maxGRThisBlock = 0.0f;

        // Dynamic threshold scaling:
        // At 0%: threshold -4 dB
        // At 100%: threshold -28 dB
        const float thresholdDb = -4.0f - (paramSustain * 0.01f) * 24.0f;
        constexpr float ratio = 4.0f;
        constexpr float kneeDb = 4.0f;
        // Strictly cap gain reduction depth at -5.0 dB GR max
        const float maxAllowedGR = std::min(5.0f, (paramSustain * 0.01f) * 5.0f);

        for (int i = 0; i < numSamples; ++i)
        {
            float sL = inL[i];
            float sR = inR[i];

            // 1. Filter detector signal with 140 Hz HPF
            float detL = detectorHpfL.processSample(sL);
            float detR = detectorHpfR.processSample(sR);
            float detSignal = std::max(std::abs(detL), std::abs(detR));

            // 2. Ballistics envelope
            float targetEnv = detSignal;
            if (targetEnv > envelope)
                envelope = attackCoeff * (envelope - targetEnv) + targetEnv;
            else
                envelope = releaseCoeff * (envelope - targetEnv) + targetEnv;

            // 3. Log detector level
            float envDb = 20.0f * std::log10(std::max(envelope, 1e-6f));

            // 4. Soft-Knee Opto/FET Compression
            float grDb = 0.0f;
            const float diff = envDb - thresholdDb;

            if (diff > kneeDb * 0.5f)
            {
                // Above knee
                grDb = diff * (1.0f - 1.0f / ratio);
            }
            else if (diff > -kneeDb * 0.5f)
            {
                // In soft knee
                float kneeArg = diff + kneeDb * 0.5f;
                grDb = (kneeArg * kneeArg) / (2.0f * kneeDb) * (1.0f - 1.0f / ratio);
            }

            // Strictly clamp GR to max -5.0 dB
            grDb = std::clamp(grDb, 0.0f, maxAllowedGR);

            if (grDb > maxGRThisBlock)
                maxGRThisBlock = grDb;

            // 5. Auto-Makeup Gain: Gain_makeup = 10^(CurrentGR * 0.70 / 20.0)
            const float makeupDb = grDb * 0.70f;
            const float compGainLin = juce::Decibels::decibelsToGain(-grDb + makeupDb);

            outL[i] = sL * compGainLin;
            outR[i] = sR * compGainLin;
        }

        gainReductionDb.store(maxGRThisBlock, std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept
    {
        return gainReductionDb.load(std::memory_order_relaxed);
    }

private:
    double currentSampleRate { 44100.0 };
    float paramSustain { 0.0f };       // 0..100%
    float paramReleaseMs { 180.0f };   // 60..350 ms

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

        // 18.0 ms attack
        attackCoeff = std::exp(-1.0f / (float)(currentSampleRate * 0.018));
        // User release 60..350 ms
        releaseCoeff = std::exp(-1.0f / (float)(currentSampleRate * (paramReleaseMs * 0.001f)));
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadDistCompressorDSP)
};

} // namespace GuitarFixDSP
