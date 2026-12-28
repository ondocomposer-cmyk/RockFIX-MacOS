#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>

namespace KickFixer
{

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
        for (auto& f : lpf2) f.reset();
        for (auto& f : bodyFilter) f.reset();
        for (auto& f : mudFilter) f.reset();
        for (auto& f : plasticFilter) f.reset();
        for (auto& f : attackFilter) f.reset();
        for (auto& f : clickFilter) f.reset();

        updateCoefficients(true);
    }

    void reset()
    {
        for (auto& f : hpf1) f.reset();
        for (auto& f : hpf2) f.reset();
        for (auto& f : lpf1) f.reset();
        for (auto& f : lpf2) f.reset();
        for (auto& f : bodyFilter) f.reset();
        for (auto& f : mudFilter) f.reset();
        for (auto& f : plasticFilter) f.reset();
        for (auto& f : attackFilter) f.reset();
        for (auto& f : clickFilter) f.reset();
    }

    void setParameters(float bodyDb, float mudDb, float plasticDb,
                       float attackDb, float clickDb,
                       bool bypassOn)
    {
        currentBodyDb.store(bodyDb, std::memory_order_relaxed);
        currentMudDb.store(mudDb, std::memory_order_relaxed);
        currentPlasticDb.store(plasticDb, std::memory_order_relaxed);
        currentAttackDb.store(attackDb, std::memory_order_relaxed);
        currentClickDb.store(clickDb, std::memory_order_relaxed);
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

            // 40 Hz HPF & 12 kHz LPF are always active
            hpf1[ch].process(context);
            hpf2[ch].process(context);
            lpf1[ch].process(context);
            lpf2[ch].process(context);

            bodyFilter[ch].process(context);
            mudFilter[ch].process(context);
            plasticFilter[ch].process(context);
            attackFilter[ch].process(context);
            clickFilter[ch].process(context);
        }

        // If mono input into stereo buffer, copy left to right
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

        // 1. Low Cut 25 Hz (24 dB/oct = 4th order Butterworth, 2 cascaded biquads)
        if (force || !hpfInitialized)
        {
            auto c1 = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 25.0, 0.5411961f);
            auto c2 = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 25.0, 1.3065630f);
            for (auto& f : hpf1) f.coefficients = c1;
            for (auto& f : hpf2) f.coefficients = c2;
            hpfInitialized = true;
        }

        // 2. High Cut 12 kHz (24 dB/oct = 4th order Butterworth)
        if (force || !lpfInitialized)
        {
            double cutoffLp = std::min(12000.0, sampleRate * 0.45);
            auto c1 = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, cutoffLp, 0.5411961f);
            auto c2 = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, cutoffLp, 1.3065630f);
            for (auto& f : lpf1) f.coefficients = c1;
            for (auto& f : lpf2) f.coefficients = c2;
            lpfInitialized = true;
        }

        // 3. Body: Peak 60 Hz, Q = 1.6, Gain: 0 to +6 dB
        float bodyDb = currentBodyDb.load(std::memory_order_relaxed);
        auto bodyC = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sampleRate, 60.0, 1.6f, juce::Decibels::decibelsToGain(bodyDb));
        for (auto& f : bodyFilter) f.coefficients = bodyC;

        // 4. Mud: Peak 250 Hz, Q = 1.4, Gain: -6 to 0 dB
        float mudDb = currentMudDb.load(std::memory_order_relaxed);
        auto mudC = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sampleRate, 250.0, 1.4f, juce::Decibels::decibelsToGain(mudDb));
        for (auto& f : mudFilter) f.coefficients = mudC;

        // 5. Plastic: Peak 800 Hz, Q = 2.5, Gain: -6 to 0 dB
        float plasticDb = currentPlasticDb.load(std::memory_order_relaxed);
        auto plasticC = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sampleRate, 800.0, 2.5f, juce::Decibels::decibelsToGain(plasticDb));
        for (auto& f : plasticFilter) f.coefficients = plasticC;

        // 6. Attack: Peak 3.5 kHz, Q = 1.2, Gain: 0 to +5 dB
        float attackDb = currentAttackDb.load(std::memory_order_relaxed);
        auto attackC = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sampleRate, 3500.0, 1.2f, juce::Decibels::decibelsToGain(attackDb));
        for (auto& f : attackFilter) f.coefficients = attackC;

        // 7. Click: High Shelf 8.0 kHz, Q = 0.8, Gain: 0 to +5 dB
        float clickDb = currentClickDb.load(std::memory_order_relaxed);
        auto clickC = juce::dsp::IIR::Coefficients<float>::makeHighShelf(
            sampleRate, 8000.0, 0.8f, juce::Decibels::decibelsToGain(clickDb));
        for (auto& f : clickFilter) f.coefficients = clickC;
    }

    double sampleRate = 44100.0;
    size_t numChannels = 2;
    bool hpfInitialized = false;
    bool lpfInitialized = false;

    // Filters (stereo pairs: ch 0 = Left, ch 1 = Right)
    std::array<juce::dsp::IIR::Filter<float>, 2> hpf1;
    std::array<juce::dsp::IIR::Filter<float>, 2> hpf2;
    std::array<juce::dsp::IIR::Filter<float>, 2> lpf1;
    std::array<juce::dsp::IIR::Filter<float>, 2> lpf2;

    std::array<juce::dsp::IIR::Filter<float>, 2> bodyFilter;
    std::array<juce::dsp::IIR::Filter<float>, 2> mudFilter;
    std::array<juce::dsp::IIR::Filter<float>, 2> plasticFilter;
    std::array<juce::dsp::IIR::Filter<float>, 2> attackFilter;
    std::array<juce::dsp::IIR::Filter<float>, 2> clickFilter;

    std::atomic<float> currentBodyDb    { 0.0f };
    std::atomic<float> currentMudDb     { 0.0f };
    std::atomic<float> currentPlasticDb { 0.0f };
    std::atomic<float> currentAttackDb  { 0.0f };
    std::atomic<float> currentClickDb   { 0.0f };

    std::atomic<bool> cleanupActive { true };
    std::atomic<bool> bypassActive  { false };
    std::atomic<bool> paramsDirty   { true };
};

} // namespace KickFixer
