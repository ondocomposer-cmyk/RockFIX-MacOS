#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <atomic>
#include "InterPluginVocalBus.h"
#include "InterPluginSnareHitBus.h"

namespace AsanovSound
{

class OthersEqMatrixDSP
{
public:
    OthersEqMatrixDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate;

        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
        spec.numChannels = 2;

        lowCutFilter.prepare(spec);
        deMudFilter.prepare(spec);
        highCutFilter.prepare(spec);
        vocalDuckFilter.prepare(spec);
        snareDuckFilter.prepare(spec);

        vocalDuckGain.reset(sampleRate, 0.015); // 15 ms smoothing
        snareDuckGain.reset(sampleRate, 0.005); // 5 ms attack

        vocalDuckAttackCoeff  = std::exp(-1.0f / (float)(std::max(1000.0, sampleRate) * 0.015)); // 15 ms attack
        vocalDuckReleaseCoeff = std::exp(-1.0f / (float)(std::max(1000.0, sampleRate) * 0.110)); // 110 ms release
        vocalDuckEnvDb = 0.0f;

        vocalDuckGain.setCurrentAndTargetValue(1.0f);
        snareDuckGain.setCurrentAndTargetValue(1.0f);

        updateFilters();
    }

    void reset()
    {
        lowCutFilter.reset();
        deMudFilter.reset();
        highCutFilter.reset();
        vocalDuckFilter.reset();
        snareDuckFilter.reset();
        vocalDuckGain.setCurrentAndTargetValue(1.0f);
        snareDuckGain.setCurrentAndTargetValue(1.0f);
        vocalDuckEnvDb = 0.0f;
        snareHoldTimer = 0.0f;
    }

    void setLowCut(float freqHz) noexcept
    {
        lowCutFreq = std::clamp(freqHz, 20.0f, 400.0f);
        needsFilterUpdate.store(true, std::memory_order_relaxed);
    }

    void setDeMud(float cutDb) noexcept
    {
        deMudGainDb = -std::clamp(cutDb, 0.0f, 24.0f);
        needsFilterUpdate.store(true, std::memory_order_relaxed);
    }

    void setHighCut(float freqHz) noexcept
    {
        highCutFreq = std::clamp(freqHz, 5000.0f, 20000.0f);
        needsFilterUpdate.store(true, std::memory_order_relaxed);
    }

    void setVocalDuckEnabled(bool enabled) noexcept
    {
        vocalDuckEnabled = enabled;
    }

    void setSnareDuckEnabled(bool enabled) noexcept
    {
        snareDuckEnabled = enabled;
    }

    bool isVocalDuckActive() const noexcept { return vocalDuckActive.load(std::memory_order_relaxed); }
    bool isSnareDuckActive() const noexcept { return snareDuckActive.load(std::memory_order_relaxed); }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        if (numSamples == 0 || currentSampleRate <= 0.0)
            return;

        if (needsFilterUpdate.exchange(false, std::memory_order_relaxed))
            updateFilters();

        // 1. Proportional Vocal Sidechain envelope tracking (200 ms freshness check + Attack 15 ms / Release 110 ms)
        float targetVocalCutDb = 0.0f;
        if (vocalDuckEnabled)
        {
            const float vocalRms = InterPluginVocalBus::getInstance().getFreshVocalRms(200);
            if (vocalRms > 3.16e-3f) // > -50 dBFS floor
            {
                const float vocalDb = 20.0f * std::log10(vocalRms + 1e-12f);
                constexpr float kThreshDb = -32.0f;
                if (vocalDb > kThreshDb)
                {
                    const float normFactor = std::clamp((vocalDb - kThreshDb) / 14.0f, 0.0f, 1.0f);
                    targetVocalCutDb = 2.5f * normFactor; // 0.0 .. 2.5 dB cut
                }
            }
        }

        // Advance asymmetric block envelope (Atk 15 ms, Rel 110 ms) across block samples
        for (int i = 0; i < numSamples; ++i)
        {
            if (targetVocalCutDb > vocalDuckEnvDb)
                vocalDuckEnvDb = vocalDuckAttackCoeff * vocalDuckEnvDb + (1.0f - vocalDuckAttackCoeff) * targetVocalCutDb;
            else
                vocalDuckEnvDb = vocalDuckReleaseCoeff * vocalDuckEnvDb + (1.0f - vocalDuckReleaseCoeff) * targetVocalCutDb;
        }

        vocalDuckActive.store(vocalDuckEnvDb > 0.10f, std::memory_order_relaxed);
        const float targetVocalGain = juce::Decibels::decibelsToGain(-vocalDuckEnvDb);
        vocalDuckGain.setTargetValue(targetVocalGain);

        // 2. Check Snare Sidechain transient hit
        bool snareTriggered = false;
        if (snareDuckEnabled)
        {
            float vel = 0.0f;
            if (InterPluginSnareHitBus::getInstance().consumeHitIfUpdated(lastSnareHitCounter, vel))
            {
                // Trigger 20 ms hold
                snareHoldTimer = 0.020f;
            }

            if (snareHoldTimer > 0.0f)
            {
                snareTriggered = true;
                snareHoldTimer -= static_cast<float>(numSamples) / static_cast<float>(currentSampleRate);
            }
        }
        snareDuckActive.store(snareTriggered, std::memory_order_relaxed);

        // Target snare duck gain: -3.0 dB when hit
        const float targetSnareGain = snareTriggered ? 0.7079458f : 1.0f;
        snareDuckGain.setTargetValue(targetSnareGain);

        // Update dynamic duck filter coefficients if needed
        updateDuckFilters();

        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);

        lowCutFilter.process(context);
        deMudFilter.process(context);
        highCutFilter.process(context);

        if (vocalDuckEnabled)
            vocalDuckFilter.process(context);

        if (snareDuckEnabled)
            snareDuckFilter.process(context);
    }

    float getMagnitudeForFrequency(float freqHz) const noexcept
    {
        float mag = 1.0f;

        // 1. Low Cut 18 dB/oct (3rd order Butterworth approximation)
        if (freqHz < lowCutFreq * 4.0f)
        {
            float ratio = freqHz / std::max(20.0f, lowCutFreq);
            float hpfMag = 1.0f / std::sqrt(1.0f + std::pow(1.0f / ratio, 6.0f));
            mag *= hpfMag;
        }

        // 2. De-Mud Bell (400 Hz, Q = 1.4)
        {
            float w0 = 2.0f * 3.14159265f * 400.0f;
            float w = 2.0f * 3.14159265f * freqHz;
            float delta = std::abs(w - w0) / (w0 / 1.4f);
            float bellDb = deMudGainDb / (1.0f + delta * delta);
            mag *= std::pow(10.0f, bellDb / 20.0f);
        }

        // 3. High Cut 12 dB/oct (2nd order Butterworth)
        if (freqHz > highCutFreq * 0.25f)
        {
            float ratio = freqHz / highCutFreq;
            float lpfMag = 1.0f / std::sqrt(1.0f + std::pow(ratio, 4.0f));
            mag *= lpfMag;
        }

        // 4. Vocal Duck Bell (2.2 kHz, -2.5 dB)
        if (vocalDuckEnabled && vocalDuckActive.load(std::memory_order_relaxed))
        {
            float w0 = 2.0f * 3.14159265f * 2200.0f;
            float w = 2.0f * 3.14159265f * freqHz;
            float delta = std::abs(w - w0) / (w0 / 1.0f);
            float bellDb = -2.5f / (1.0f + delta * delta);
            mag *= std::pow(10.0f, bellDb / 20.0f);
        }

        // 5. Snare Duck Bell (3.5 kHz, -3.0 dB)
        if (snareDuckEnabled && snareDuckActive.load(std::memory_order_relaxed))
        {
            float w0 = 2.0f * 3.14159265f * 3500.0f;
            float w = 2.0f * 3.14159265f * freqHz;
            float delta = std::abs(w - w0) / (w0 / 1.2f);
            float bellDb = -3.0f / (1.0f + delta * delta);
            mag *= std::pow(10.0f, bellDb / 20.0f);
        }

        return mag;
    }

    float getLowCutFreq() const noexcept { return lowCutFreq; }
    float getDeMudGainDb() const noexcept { return deMudGainDb; }
    float getHighCutFreq() const noexcept { return highCutFreq; }

private:
    void updateFilters()
    {
        if (currentSampleRate <= 0.0)
            return;

        // 1. Low Cut HPF 18 dB/oct (Cascaded 12 dB/oct Butterworth + 6 dB/oct high-pass)
        lowCutFilter.get<0>().coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, lowCutFreq, 0.7071f);
        lowCutFilter.get<1>().coefficients = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(currentSampleRate, lowCutFreq);

        // 2. De-Mud Bell at 400 Hz, Q = 1.4
        const float deMudLin = std::pow(10.0f, deMudGainDb / 20.0f);
        deMudFilter.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 400.0f, 1.4f, deMudLin);

        // 3. High Cut LPF 12 dB/oct (2nd order Butterworth)
        highCutFilter.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, highCutFreq, 0.7071f);
    }

    void updateDuckFilters()
    {
        if (currentSampleRate <= 0.0)
            return;

        // Vocal duck filter at 2.2 kHz
        const float vGain = vocalDuckGain.getNextValue();
        vocalDuckFilter.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 2200.0f, 1.0f, vGain);

        // Snare duck filter at 3.5 kHz
        const float sGain = snareDuckGain.getNextValue();
        snareDuckFilter.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 3500.0f, 1.2f, sGain);
    }

    double currentSampleRate { 44100.0 };
    std::atomic<bool> needsFilterUpdate { true };

    float lowCutFreq { 100.0f };
    float deMudGainDb { 0.0f };
    float highCutFreq { 15000.0f };

    bool vocalDuckEnabled { true };
    bool snareDuckEnabled { true };
    std::atomic<bool> vocalDuckActive { false };
    std::atomic<bool> snareDuckActive { false };

    uint64_t lastSnareHitCounter { 0 };
    float snareHoldTimer { 0.0f };
    float vocalDuckAttackCoeff { 0.99f };
    float vocalDuckReleaseCoeff { 0.999f };
    float vocalDuckEnvDb { 0.0f };

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> vocalDuckGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> snareDuckGain;

    // Filters
    juce::dsp::ProcessorChain<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Filter<float>> lowCutFilter;
    juce::dsp::IIR::Filter<float> deMudFilter;
    juce::dsp::IIR::Filter<float> highCutFilter;
    juce::dsp::IIR::Filter<float> vocalDuckFilter;
    juce::dsp::IIR::Filter<float> snareDuckFilter;
};

} // namespace AsanovSound
