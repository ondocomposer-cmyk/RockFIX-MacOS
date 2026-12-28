#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>

namespace TomFix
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
        for (auto& f : attackFilter) f.reset();
        for (auto& f : clickFilter) f.reset();
    }

    void setParameters(float bodyDb, float mudCutDb,
                       float attackDb, float clickDb,
                       bool bypassOn)
    {
        currentBodyDb.store(bodyDb, std::memory_order_relaxed);
        currentMudCutDb.store(mudCutDb, std::memory_order_relaxed);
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

            // 1. Low cut below 50 Hz & High cut above 12 kHz (24 dB/oct Butterworth)
            hpf1[ch].process(context);
            hpf2[ch].process(context);
            lpf1[ch].process(context);
            lpf2[ch].process(context);

            // 2. Tom Body (100 Hz), Narrow Mud Cut (200-800 Hz), Attack (4.5 kHz), Click (8.0 kHz)
            bodyFilter[ch].process(context);
            mudFilter[ch].process(context);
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

    float calculateMagnitudeDb(double freq) const
    {
        if (sampleRate <= 0.0 || freq <= 0.0)
            return 0.0f;

        // Sum magnitude responses in dB of each filter stage
        double mag = 1.0;

        auto evalCoeffs = [freq, this](const juce::dsp::IIR::Coefficients<float>::Ptr& c) -> double
        {
            if (c == nullptr) return 1.0;
            return c->getMagnitudeForFrequency(freq, sampleRate);
        };

        mag *= evalCoeffs(hpfCoeff1);
        mag *= evalCoeffs(hpfCoeff2);
        mag *= evalCoeffs(lpfCoeff1);
        mag *= evalCoeffs(lpfCoeff2);
        mag *= evalCoeffs(bodyCoeff);
        mag *= evalCoeffs(mudCoeff);
        mag *= evalCoeffs(attackCoeff);
        mag *= evalCoeffs(clickCoeff);

        float magDb = (float)juce::Decibels::gainToDecibels(std::max(1.0e-5, mag));
        return std::clamp(magDb, -48.0f, +18.0f);
    }

private:
    void updateCoefficients(bool force)
    {
        if (sampleRate <= 0.0)
            return;

        // 1. Low Cut 50 Hz (24 dB/oct = 4th order Butterworth, 2 cascaded biquads)
        if (force || !hpfInitialized)
        {
            hpfCoeff1 = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 50.0, 0.5411961f);
            hpfCoeff2 = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 50.0, 1.3065630f);
            for (auto& f : hpf1) f.coefficients = hpfCoeff1;
            for (auto& f : hpf2) f.coefficients = hpfCoeff2;
            hpfInitialized = true;
        }

        // 2. High Cut 12 kHz (24 dB/oct = 4th order Butterworth)
        if (force || !lpfInitialized)
        {
            double cutoffLp = std::min(12000.0, sampleRate * 0.45);
            lpfCoeff1 = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, cutoffLp, 0.5411961f);
            lpfCoeff2 = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, cutoffLp, 1.3065630f);
            for (auto& f : lpf1) f.coefficients = lpfCoeff1;
            for (auto& f : lpf2) f.coefficients = lpfCoeff2;
            lpfInitialized = true;
        }

        // 3. Tom Body: Peak 100 Hz, Q = 1.4, Gain: 0 to +6 dB
        float bodyDb = currentBodyDb.load(std::memory_order_relaxed);
        bodyCoeff = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sampleRate, 100.0, 1.4f, juce::Decibels::decibelsToGain(bodyDb));
        for (auto& f : bodyFilter) f.coefficients = bodyCoeff;

        // 4. Narrow Mud Notch/Cut: Fixed at 400 Hz, narrow Q = 2.8, Gain: 0 to -6 dB
        float mudCutDb = currentMudCutDb.load(std::memory_order_relaxed);
        mudCoeff = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sampleRate, 400.0, 2.8f, juce::Decibels::decibelsToGain(mudCutDb));
        for (auto& f : mudFilter) f.coefficients = mudCoeff;

        // 5. Attack Click: Peak 4.5 kHz, Q = 1.5, Gain: 0 to +6 dB
        float attackDb = currentAttackDb.load(std::memory_order_relaxed);
        attackCoeff = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sampleRate, 4500.0, 1.5f, juce::Decibels::decibelsToGain(attackDb));
        for (auto& f : attackFilter) f.coefficients = attackCoeff;

        // 6. Click / Snap: Peak 8.0 kHz, Q = 1.2, Gain: 0 to +6 dB
        float clickDb = currentClickDb.load(std::memory_order_relaxed);
        clickCoeff = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            sampleRate, 8000.0, 1.2f, juce::Decibels::decibelsToGain(clickDb));
        for (auto& f : clickFilter) f.coefficients = clickCoeff;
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
    std::array<juce::dsp::IIR::Filter<float>, 2> attackFilter;
    std::array<juce::dsp::IIR::Filter<float>, 2> clickFilter;

    juce::dsp::IIR::Coefficients<float>::Ptr hpfCoeff1;
    juce::dsp::IIR::Coefficients<float>::Ptr hpfCoeff2;
    juce::dsp::IIR::Coefficients<float>::Ptr lpfCoeff1;
    juce::dsp::IIR::Coefficients<float>::Ptr lpfCoeff2;
    juce::dsp::IIR::Coefficients<float>::Ptr bodyCoeff;
    juce::dsp::IIR::Coefficients<float>::Ptr mudCoeff;
    juce::dsp::IIR::Coefficients<float>::Ptr attackCoeff;
    juce::dsp::IIR::Coefficients<float>::Ptr clickCoeff;

    std::atomic<float> currentBodyDb    { 0.0f };
    std::atomic<float> currentMudCutDb  { 0.0f };
    std::atomic<float> currentAttackDb  { 0.0f };
    std::atomic<float> currentClickDb   { 0.0f };

    std::atomic<bool> bypassActive { false };
    std::atomic<bool> paramsDirty  { true };
};

} // namespace TomFix
