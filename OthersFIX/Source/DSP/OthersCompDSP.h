#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <atomic>
#include <algorithm>

namespace AsanovSound
{

/**
 * OthersCompDSP:
 * Studio Opto/VCA Hybrid Compressor.
 * - Ratio: Fixed 3:1
 * - Target Gain Reduction: 0 to -8.0 dB
 * - Attack: 10.0 ms to 35.0 ms
 * - Release: 80 ms to 250 ms (adaptable to DAW tempo)
 * - Hidden Detector HPF: 120 Hz
 * - Auto-Makeup Gain: Gain_makeup = 10^(CurrentGR * 0.70 / 20.0)
 */
class OthersCompDSP
{
public:
    OthersCompDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate;

        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
        spec.numChannels = 1;

        detectorHpf.prepare(spec);
        detectorHpf.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 120.0f, 0.7071f);

        detectorBuffer.setSize(1, samplesPerBlock);

        envelope = 0.0f;
        gainReductionDb.store(0.0f, std::memory_order_relaxed);
        updateCoefficients();
    }

    void reset()
    {
        detectorHpf.reset();
        envelope = 0.0f;
        gainReductionDb.store(0.0f, std::memory_order_relaxed);
    }

    void setDensity(float targetGrDb) noexcept
    {
        densityDb = std::clamp(targetGrDb, 0.0f, 8.0f);
        updateCoefficients();
    }

    void setAttackMs(float ms) noexcept
    {
        attackMs = std::clamp(ms, 10.0f, 35.0f);
        updateCoefficients();
    }

    void setReleaseMs(float ms) noexcept
    {
        releaseMs = std::clamp(ms, 80.0f, 250.0f);
        updateCoefficients();
    }

    void setTempoBpm(double bpm) noexcept
    {
        if (bpm > 40.0 && bpm < 300.0)
        {
            currentBpm = bpm;
            // Optionally adapt release to quarter-note or 8th-note pulse
        }
    }

    float getGainReductionDb() const noexcept
    {
        return gainReductionDb.load(std::memory_order_relaxed);
    }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numSamples == 0 || currentSampleRate <= 0.0)
            return;

        if (densityDb < 0.1f)
        {
            gainReductionDb.store(0.0f, std::memory_order_relaxed);
            return;
        }

        // 1. Prepare detector sidechain buffer (mono mix)
        detectorBuffer.setSize(1, numSamples, false, false, true);
        float* detData = detectorBuffer.getWritePointer(0);

        const float* left = buffer.getReadPointer(0);
        const float* right = (numChannels > 1) ? buffer.getReadPointer(1) : left;

        for (int i = 0; i < numSamples; ++i)
        {
            detData[i] = 0.5f * (std::abs(left[i]) + std::abs(right[i]));
        }

        // 2. Filter detector through 120 Hz HPF (removes pumping from bass notes)
        juce::dsp::AudioBlock<float> detBlock(detectorBuffer);
        juce::dsp::ProcessContextReplacing<float> detContext(detBlock);
        detectorHpf.process(detContext);

        // 3. Dynamic compression calculation
        // Threshold derived from densityDb
        // Threshold: - (24.0f - densityDb * 2.0f) dBFS
        const float thresholdDb = -18.0f - (8.0f - densityDb) * 1.5f;
        const float thresholdLinear = std::pow(10.0f, thresholdDb / 20.0f);
        constexpr float ratio = 3.0f;
        constexpr float slope = 1.0f - 1.0f / ratio; // 0.6667

        float maxBlockGrDb = 0.0f;

        float* outL = buffer.getWritePointer(0);
        float* outR = (numChannels > 1) ? buffer.getWritePointer(1) : outL;

        for (int i = 0; i < numSamples; ++i)
        {
            const float detSample = std::abs(detData[i]);

            // Opto/VCA non-linear ballistic envelope follower
            if (detSample > envelope)
                envelope = attackCoeff * envelope + (1.0f - attackCoeff) * detSample;
            else
                envelope = releaseCoeff * envelope + (1.0f - releaseCoeff) * detSample;

            float grDb = 0.0f;
            if (envelope > thresholdLinear)
            {
                const float envDb = 20.0f * std::log10(std::max(envelope, 1.0e-5f));
                grDb = (envDb - thresholdDb) * slope;
                grDb = std::clamp(grDb, 0.0f, densityDb);
            }

            if (grDb > maxBlockGrDb)
                maxBlockGrDb = grDb;

            // Auto-Makeup Gain: Gain_makeup = 10^(grDb * 0.70f / 20.0f)
            const float makeupDb = grDb * 0.70f;
            const float totalGainDb = -grDb + makeupDb;
            const float totalGain = std::pow(10.0f, totalGainDb / 20.0f);

            outL[i] *= totalGain;
            outR[i] *= totalGain;
        }

        // Smooth telemetry output
        const float prevGR = gainReductionDb.load(std::memory_order_relaxed);
        const float smoothedGR = prevGR * 0.8f + maxBlockGrDb * 0.2f;
        gainReductionDb.store(smoothedGR, std::memory_order_relaxed);
    }

private:
    void updateCoefficients()
    {
        if (currentSampleRate <= 0.0)
            return;

        attackCoeff = std::exp(-1.0f / (static_cast<float>(currentSampleRate) * (attackMs * 0.001f)));
        releaseCoeff = std::exp(-1.0f / (static_cast<float>(currentSampleRate) * (releaseMs * 0.001f)));
    }

    double currentSampleRate { 44100.0 };
    double currentBpm { 120.0 };

    float densityDb { 4.0f }; // Target GR: 0 .. 8 dB
    float attackMs { 20.0f };
    float releaseMs { 120.0f };

    float attackCoeff { 0.0f };
    float releaseCoeff { 0.0f };

    float envelope { 0.0f };
    std::atomic<float> gainReductionDb { 0.0f };

    juce::AudioBuffer<float> detectorBuffer;
    juce::dsp::IIR::Filter<float> detectorHpf;
};

} // namespace AsanovSound
