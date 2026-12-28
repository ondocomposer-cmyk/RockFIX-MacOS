#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>

namespace SnareFix
{

/**
 * EqualizerDSP: Specialized Macro Equalizer for Snare Drum
 *
 * Mandatory Cleanup:
 * 1. Low Cut 110 Hz: 4-pole Butterworth HPF (24 dB/oct) completely eliminating low-end
 *    sub noise, mic stand thumps, and kick drum rumble.
 * 2. High Cut 19 kHz: 2-pole Butterworth LPF protecting against ultrasonic artifacts
 *    while fully preserving 10-15 kHz snare wire air and sizzle.
 *
 * 5 Situational Macro Bands (-6.0 dB to +6.0 dB, 0 dB Unity Center):
 * 1. BODY / ТЕЛО (240 Hz, Q = 1.3): Adds meat and weight to thin snares (200-450 Hz).
 * 2. BOX / КОРОБКА (600 Hz, Q = 1.5): Tames hollow, cardboard, or "boxy" resonances (500-700 Hz).
 * 3. BITE / ПРОРЕЗКА (2.3 kHz, Q = 1.4): Cuts through dense walls of distorted guitars (2.0-2.5 kHz).
 * 4. ATTACK / АТАКА (4.0 kHz, Q = 1.6): Enhances sharp stick impact and initial crack (3.5-4.5 kHz).
 * 5. WIRES / ПРУЖИНА (10.0 kHz, Q = 1.0): Brings out airy snare wire sizzle and brightness (8-12 kHz).
 */
class EqualizerDSP
{
public:
    EqualizerDSP() = default;

    void prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        numChannels = spec.numChannels;

        for (auto& f : hpf1) f.reset();
        for (auto& f : hpf2) f.reset();
        for (auto& f : lpf1) f.reset();
        for (auto& f : bodyFilter) f.reset();
        for (auto& f : boxFilter) f.reset();
        for (auto& f : biteFilter) f.reset();
        for (auto& f : attackFilter) f.reset();
        for (auto& f : wiresFilter) f.reset();

        updateCoefficients(true);
    }

    void reset()
    {
        for (auto& f : hpf1) f.reset();
        for (auto& f : hpf2) f.reset();
        for (auto& f : lpf1) f.reset();
        for (auto& f : bodyFilter) f.reset();
        for (auto& f : boxFilter) f.reset();
        for (auto& f : biteFilter) f.reset();
        for (auto& f : attackFilter) f.reset();
        for (auto& f : wiresFilter) f.reset();
    }

    void setParameters(float bodyDb, float boxDb, float biteDb,
                       float attackDb, float wiresDb,
                       bool bypassOn)
    {
        currentBodyDb.store(bodyDb, std::memory_order_relaxed);
        currentBoxDb.store(boxDb, std::memory_order_relaxed);
        currentBiteDb.store(biteDb, std::memory_order_relaxed);
        currentAttackDb.store(attackDb, std::memory_order_relaxed);
        currentWiresDb.store(wiresDb, std::memory_order_relaxed);
        bypassActive.store(bypassOn, std::memory_order_relaxed);

        paramsDirty.store(true, std::memory_order_release);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int totalNumSamples = buffer.getNumSamples();
        const int totalNumChannels = buffer.getNumChannels();

        if (totalNumSamples <= 0 || totalNumChannels <= 0)
            return;

        if (bypassActive.load(std::memory_order_relaxed))
            return;

        if (paramsDirty.exchange(false, std::memory_order_acquire))
            updateCoefficients(false);

        const int channelsToProcess = std::min(totalNumChannels, 2);

        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            juce::dsp::AudioBlock<float> block(buffer);
            auto singleChannelBlock = block.getSingleChannelBlock((size_t)ch);
            juce::dsp::ProcessContextReplacing<float> context(singleChannelBlock);

            // Mandatory 110 Hz Low Cut & High Cut
            hpf1[(size_t)ch].process(context);
            hpf2[(size_t)ch].process(context);
            lpf1[(size_t)ch].process(context);

            // 5 Macro Bands
            bodyFilter[(size_t)ch].process(context);
            boxFilter[(size_t)ch].process(context);
            biteFilter[(size_t)ch].process(context);
            attackFilter[(size_t)ch].process(context);
            wiresFilter[(size_t)ch].process(context);
        }

        // If mono input into stereo buffer, duplicate left to right
        if (totalNumChannels > 1 && channelsToProcess == 1)
        {
            buffer.copyFrom(1, 0, buffer, 0, 0, totalNumSamples);
        }
    }

    double getSampleRate() const noexcept { return sampleRate; }

private:
    void updateCoefficients(bool force)
    {
        if (sampleRate <= 0.0)
            return;

        // 1. Mandatory Low Cut 110 Hz (4-pole 24 dB/oct Butterworth)
        if (force || !hpfInitialized)
        {
            auto c1 = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 110.0, 0.5411961f);
            auto c2 = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 110.0, 1.3065630f);
            for (auto& f : hpf1) f.coefficients = c1;
            for (auto& f : hpf2) f.coefficients = c2;
            hpfInitialized = true;
        }

        // 2. High Cut 19 kHz (2-pole Butterworth)
        if (force || !lpfInitialized)
        {
            double cutoffLp = std::min(19000.0, sampleRate * 0.46);
            auto c1 = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, (float)cutoffLp, 0.7071f);
            for (auto& f : lpf1) f.coefficients = c1;
            lpfInitialized = true;
        }

        // 3. Body: Peak 240 Hz, Q = 1.3, Gain: -6.0 to +6.0 dB
        float bodyDb = currentBodyDb.load(std::memory_order_relaxed);
        auto bodyC = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sampleRate, 240.0, 1.3f, juce::Decibels::decibelsToGain(bodyDb));
        for (auto& f : bodyFilter) f.coefficients = bodyC;

        // 4. Box: Peak 600 Hz, Q = 1.5, Gain: -6.0 to +6.0 dB
        float boxDb = currentBoxDb.load(std::memory_order_relaxed);
        auto boxC = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sampleRate, 600.0, 1.5f, juce::Decibels::decibelsToGain(boxDb));
        for (auto& f : boxFilter) f.coefficients = boxC;

        // 5. Bite: Peak 2300 Hz, Q = 1.4, Gain: -6.0 to +6.0 dB
        float biteDb = currentBiteDb.load(std::memory_order_relaxed);
        auto biteC = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sampleRate, 2300.0, 1.4f, juce::Decibels::decibelsToGain(biteDb));
        for (auto& f : biteFilter) f.coefficients = biteC;

        // 6. Attack: Peak 4000 Hz, Q = 1.6, Gain: -6.0 to +6.0 dB
        float attackDb = currentAttackDb.load(std::memory_order_relaxed);
        auto attackC = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sampleRate, 4000.0, 1.6f, juce::Decibels::decibelsToGain(attackDb));
        for (auto& f : attackFilter) f.coefficients = attackC;

        // 7. Wires: High-Shelf 10000 Hz, Q = 1.0, Gain: -6.0 to +6.0 dB
        float wiresDb = currentWiresDb.load(std::memory_order_relaxed);
        auto wiresC = juce::dsp::IIR::Coefficients<float>::makeHighShelf(
            sampleRate, 10000.0, 1.0f, juce::Decibels::decibelsToGain(wiresDb));
        for (auto& f : wiresFilter) f.coefficients = wiresC;
    }

    double sampleRate = 44100.0;
    size_t numChannels = 2;

    std::atomic<float> currentBodyDb { 0.0f };
    std::atomic<float> currentBoxDb { 0.0f };
    std::atomic<float> currentBiteDb { 0.0f };
    std::atomic<float> currentAttackDb { 0.0f };
    std::atomic<float> currentWiresDb { 0.0f };
    std::atomic<bool> bypassActive { false };
    std::atomic<bool> paramsDirty { true };

    bool hpfInitialized = false;
    bool lpfInitialized = false;

    // Filters per stereo channel
    std::array<juce::dsp::IIR::Filter<float>, 2> hpf1;
    std::array<juce::dsp::IIR::Filter<float>, 2> hpf2;
    std::array<juce::dsp::IIR::Filter<float>, 2> lpf1;

    std::array<juce::dsp::IIR::Filter<float>, 2> bodyFilter;
    std::array<juce::dsp::IIR::Filter<float>, 2> boxFilter;
    std::array<juce::dsp::IIR::Filter<float>, 2> biteFilter;
    std::array<juce::dsp::IIR::Filter<float>, 2> attackFilter;
    std::array<juce::dsp::IIR::Filter<float>, 2> wiresFilter;
};

} // namespace SnareFix
