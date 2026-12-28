#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>
#include "InterPluginVocalBus.h"

namespace GuitarFixDSP
{

/**
 * LeadDistEqualizerDSP: 4-Band Surgical Solo Equalizer + Tape Warmth & Dynamic Vocal Ducking.
 *
 * Under the hood (Hardcoded DSP):
 * - Sub HPF: 18 dB/oct Butterworth, range 120..200 Hz (default 140 Hz, controlled by LOW CUT).
 * - Safety LPF: 10.5 kHz 18 dB/oct Butterworth to cut digital fizz/fuzz while retaining cut.
 * - Tape Warmth Saturation: parallel polynomial saturation of 300 Hz - 1.0 kHz (1-2% THD).
 * - Snare Sidechain Ducker: strictly EXCLUDED (solo floats continuously over the kit).
 * - Dynamic Vocal Ducking (InterPluginVocalBus): 1.2 - 3.5 kHz dips by up to -2.5 dB and overall -1.5 dB when vocal is singing.
 *
 * User Faders:
 * 1. LOW CUT: 120..200 Hz (18 dB/oct HPF)
 * 2. BODY / WARMTH: 320 Hz Bell (0..+4.0 dB, Q=1.3)
 * 3. AGGRESSION / BITE: 2.5 kHz Bell (0..+4.0 dB, Q=1.6)
 * 4. BRIGHT / CUT: 5.5 kHz Bell (0..+4.5 dB, Q=1.8)
 */
class LeadDistEqualizerDSP
{
public:
    LeadDistEqualizerDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;

        for (int ch = 0; ch < 2; ++ch)
        {
            // Sub HPF: 18 dB/oct (12 dB/oct biquad + 6 dB/oct 1st order)
            subHpf12[(size_t)ch].prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });
            subHpf6[(size_t)ch].prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });

            // User EQ Bands
            bodyFilter[(size_t)ch].prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });
            aggressionFilter[(size_t)ch].prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });
            brightFilter[(size_t)ch].prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });

            // Safety LPF: 10.5 kHz 18 dB/oct
            safetyLpf12[(size_t)ch].prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });
            safetyLpf6[(size_t)ch].prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });

            // Tape Warmth Bandpass: 300 Hz - 1000 Hz
            tapeBandpass[(size_t)ch].prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });
        }

        // Fixed Safety LPF 10.5 kHz (18 dB/oct)
        auto lpf12Coeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 10500.0f, 0.707f);
        auto lpf6Coeffs = juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass(currentSampleRate, 10500.0f);
        *safetyLpf12[0].state = *lpf12Coeffs;
        *safetyLpf12[1].state = *lpf12Coeffs;
        *safetyLpf6[0].state = *lpf6Coeffs;
        *safetyLpf6[1].state = *lpf6Coeffs;

        // Tape Warmth Bandpass centered at 550 Hz, Q=0.8 (~300 Hz to 1000 Hz)
        auto bandCoeffs = juce::dsp::IIR::Coefficients<float>::makeBandPass(currentSampleRate, 550.0f, 0.8f);
        *tapeBandpass[0].state = *bandCoeffs;
        *tapeBandpass[1].state = *bandCoeffs;

        // Vocal Dynamic Ducking state
        vocalDuckBellStateL1 = vocalDuckBellStateL2 = 0.0f;
        vocalDuckBellStateR1 = vocalDuckBellStateR2 = 0.0f;
        currentVocalDuckDb = 0.0f;
        detectorVocalEnv = 0.0f;
        smoothedVocalDuckDb.reset(currentSampleRate, 0.015);
        smoothedVocalDuckDb.setCurrentAndTargetValue(0.0f);
        updateVocalDuckCoefficients(0.0f);

        updateFilters();
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            subHpf12[ch].reset();
            subHpf6[ch].reset();
            bodyFilter[ch].reset();
            aggressionFilter[ch].reset();
            brightFilter[ch].reset();
            safetyLpf12[ch].reset();
            safetyLpf6[ch].reset();
            tapeBandpass[ch].reset();
        }

        vocalDuckBellStateL1 = vocalDuckBellStateL2 = 0.0f;
        vocalDuckBellStateR1 = vocalDuckBellStateR2 = 0.0f;
        currentVocalDuckDb = 0.0f;
        detectorVocalEnv = 0.0f;
        smoothedVocalDuckDb.reset(currentSampleRate, 0.015);
        smoothedVocalDuckDb.setCurrentAndTargetValue(0.0f);
    }

    void setParameters(float hpfFreqHz, float bodyGainDb, float aggressionGainDb, float brightGainDb) noexcept
    {
        hpfFreqHz        = std::clamp(hpfFreqHz, 120.0f, 200.0f);
        bodyGainDb       = std::clamp(bodyGainDb, 0.0f, 4.0f);
        aggressionGainDb = std::clamp(aggressionGainDb, 0.0f, 4.0f);
        brightGainDb     = std::clamp(brightGainDb, 0.0f, 4.5f);

        if (std::abs(hpfFreqHz - paramHpf) > 0.5f ||
            std::abs(bodyGainDb - paramBody) > 0.05f ||
            std::abs(aggressionGainDb - paramAggression) > 0.05f ||
            std::abs(brightGainDb - paramBright) > 0.05f)
        {
            paramHpf        = hpfFreqHz;
            paramBody       = bodyGainDb;
            paramAggression = aggressionGainDb;
            paramBright     = brightGainDb;
            updateFilters();
        }
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        if (numSamples <= 0 || currentSampleRate <= 0.0)
            return;

        const int numChannels = std::min(2, buffer.getNumChannels());

        // 1. Process Tape Warmth Saturation in parallel for 300 Hz - 1.0 kHz band
        processTapeWarmth(buffer, numSamples, numChannels);

        // 2. Process Sub HPF, 4 User EQ Bands, and Safety LPF
        juce::dsp::AudioBlock<float> block(buffer);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto chBlock = block.getSingleChannelBlock((size_t)ch);
            juce::dsp::ProcessContextReplacing<float> ctx(chBlock);

            // Sub HPF 18 dB/oct
            subHpf12[(size_t)ch].process(ctx);
            subHpf6[(size_t)ch].process(ctx);

            // User EQ Bands
            bodyFilter[(size_t)ch].process(ctx);
            aggressionFilter[(size_t)ch].process(ctx);
            brightFilter[(size_t)ch].process(ctx);

            // Hardcoded Safety LPF 10.5 kHz 18 dB/oct
            safetyLpf12[(size_t)ch].process(ctx);
            safetyLpf6[(size_t)ch].process(ctx);
        }

        // 3. Process Dynamic Vocal Ducking (InterPluginVocalBus)
        processDynamicVocalDucking(buffer, numSamples, numChannels);
    }

private:
    double currentSampleRate { 44100.0 };

    float paramHpf        { 140.0f }; // 120..200 Hz
    float paramBody       { 0.0f };   // 0..+4.0 dB
    float paramAggression { 0.0f };   // 0..+4.0 dB
    float paramBright     { 0.0f };   // 0..+4.5 dB

    // Sub HPF: 18 dB/oct
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> subHpf12[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> subHpf6[2];

    // User EQ Bands
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> bodyFilter[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> aggressionFilter[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> brightFilter[2];

    // Safety LPF 10.5 kHz
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> safetyLpf12[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> safetyLpf6[2];

    // Tape Warmth Filter
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> tapeBandpass[2];
    juce::AudioBuffer<float> tapeBuffer;

    // Vocal Ducking State
    float vocalDuckBellStateL1 { 0.0f };
    float vocalDuckBellStateL2 { 0.0f };
    float vocalDuckBellStateR1 { 0.0f };
    float vocalDuckBellStateR2 { 0.0f };
    float currentVocalDuckDb { 0.0f };
    float detectorVocalEnv { 0.0f };
    juce::SmoothedValue<float> smoothedVocalDuckDb;

    float vdB0 { 1.0f }, vdB1 { 0.0f }, vdB2 { 0.0f }, vdA1 { 0.0f }, vdA2 { 0.0f };

    void updateFilters()
    {
        if (currentSampleRate <= 0.0)
            return;

        // Sub HPF 18 dB/oct
        auto hpf12 = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, paramHpf, 0.707f);
        auto hpf6 = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(currentSampleRate, paramHpf);
        *subHpf12[0].state = *hpf12;
        *subHpf12[1].state = *hpf12;
        *subHpf6[0].state  = *hpf6;
        *subHpf6[1].state  = *hpf6;

        // BODY / WARMTH: Bell 320 Hz, Q=1.3
        auto bodyCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 320.0f, 1.3f, juce::Decibels::decibelsToGain(paramBody));
        *bodyFilter[0].state = *bodyCoeffs;
        *bodyFilter[1].state = *bodyCoeffs;

        // AGGRESSION / BITE: Bell 2.5 kHz, Q=1.6
        auto aggCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 2500.0f, 1.6f, juce::Decibels::decibelsToGain(paramAggression));
        *aggressionFilter[0].state = *aggCoeffs;
        *aggressionFilter[1].state = *aggCoeffs;

        // BRIGHT / CUT: Bell 5.5 kHz, Q=1.8
        auto brightCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 5500.0f, 1.8f, juce::Decibels::decibelsToGain(paramBright));
        *brightFilter[0].state = *brightCoeffs;
        *brightFilter[1].state = *brightCoeffs;
    }

    void processTapeWarmth(juce::AudioBuffer<float>& buffer, int numSamples, int numChannels)
    {
        if (tapeBuffer.getNumSamples() < numSamples)
            tapeBuffer.setSize(2, numSamples, false, false, true);

        for (int ch = 0; ch < numChannels; ++ch)
            tapeBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

        juce::dsp::AudioBlock<float> tapeBlock(tapeBuffer);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto chBlock = tapeBlock.getSingleChannelBlock((size_t)ch);
            juce::dsp::ProcessContextReplacing<float> ctx(chBlock);
            tapeBandpass[(size_t)ch].process(ctx);
        }

        // Apply soft polynomial saturation (THD ~1-2%) and blend back in at ~12%
        constexpr float blendWet = 0.12f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* dest = buffer.getWritePointer(ch);
            const float* bandData = tapeBuffer.getReadPointer(ch);

            for (int i = 0; i < numSamples; ++i)
            {
                float x = bandData[i] * 1.5f;
                // Soft cubic tape curve: x - 0.2*x^3
                float sat = x - 0.20f * (x * x * x);
                dest[i] += (sat - x) * blendWet;
            }
        }
    }

    void updateVocalDuckCoefficients(float duckingDb)
    {
        // 2200 Hz, Q = 1.0 (covers 1.2 kHz - 3.5 kHz)
        constexpr float f0 = 2200.0f;
        constexpr float Q = 1.0f;
        const float gainDb = -duckingDb;

        const double w0 = 2.0 * juce::MathConstants<double>::pi * f0 / currentSampleRate;
        const double alpha = std::sin(w0) / (2.0 * Q);
        const double A = std::pow(10.0, gainDb / 40.0);
        const double cos_w0 = std::cos(w0);

        const double a0 = 1.0 + alpha / A;
        vdB0 = (float)((1.0 + alpha * A) / a0);
        vdB1 = (float)((-2.0 * cos_w0) / a0);
        vdB2 = (float)((1.0 - alpha * A) / a0);
        vdA1 = (float)((-2.0 * cos_w0) / a0);
        vdA2 = (float)((1.0 - alpha / A) / a0);
    }

    void processDynamicVocalDucking(juce::AudioBuffer<float>& buffer, int numSamples, int numChannels)
    {
        auto& vocalBus = AsanovSound::InterPluginVocalBus::getInstance();
        const bool isVocalActive = vocalBus.isVocalActive();

        float targetDuckDb = 0.0f;
        if (isVocalActive)
        {
            const float vocalRms = vocalBus.getLatestVocalRms();
            if (vocalRms > 3.16e-3f) // -50 dBFS gate floor
            {
                const float vocalDb = 20.0f * std::log10(vocalRms + 1e-12f);
                constexpr float kVocalThresholdDb = -32.0f;
                if (vocalDb > kVocalThresholdDb)
                {
                    const float excessDb = vocalDb - kVocalThresholdDb;
                    // Max 2.5 dB dip in 1.2 - 3.5 kHz
                    targetDuckDb = std::clamp(excessDb * 0.30f, 0.0f, 2.5f);
                }
            }
        }

        const float attackCoeff  = std::exp(-1.0f / (float)(currentSampleRate * 0.015)); // 15 ms attack
        const float releaseCoeff = std::exp(-1.0f / (float)(currentSampleRate * 0.120)); // 120 ms release

        float* ch0 = buffer.getWritePointer(0);
        float* ch1 = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        for (int i = 0; i < numSamples; ++i)
        {
            if (targetDuckDb > detectorVocalEnv)
                detectorVocalEnv = attackCoeff * detectorVocalEnv + (1.0f - attackCoeff) * targetDuckDb;
            else
                detectorVocalEnv = releaseCoeff * detectorVocalEnv + (1.0f - releaseCoeff) * targetDuckDb;

            smoothedVocalDuckDb.setTargetValue(detectorVocalEnv);
            const float smoothDuck = smoothedVocalDuckDb.getNextValue();

            if (std::abs(smoothDuck - currentVocalDuckDb) > 0.02f)
            {
                currentVocalDuckDb = smoothDuck;
                updateVocalDuckCoefficients(currentVocalDuckDb);
            }

            // Broadband ducking scaling: up to -1.5 dB attenuation when ducking is fully engaged
            const float broadbandGain = juce::Decibels::decibelsToGain(-(currentVocalDuckDb / 2.5f) * 1.5f);

            // Channel 0
            float s0 = ch0[i] * broadbandGain;
            float out0 = vdB0 * s0 + vocalDuckBellStateL1;
            vocalDuckBellStateL1 = vdB1 * s0 - vdA1 * out0 + vocalDuckBellStateL2;
            vocalDuckBellStateL2 = vdB2 * s0 - vdA2 * out0;
            ch0[i] = out0;

            // Channel 1
            if (ch1 != nullptr)
            {
                float s1 = ch1[i] * broadbandGain;
                float out1 = vdB0 * s1 + vocalDuckBellStateR1;
                vocalDuckBellStateR1 = vdB1 * s1 - vdA1 * out1 + vocalDuckBellStateR2;
                vocalDuckBellStateR2 = vdB2 * s1 - vdA2 * out1;
                ch1[i] = out1;
            }
        }
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadDistEqualizerDSP)
};

} // namespace GuitarFixDSP
