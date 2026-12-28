#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <atomic>

namespace AsanovSound
{

/**
 * VocalStartStageDSP:
 * - Input Trim (-12..+12 dB)
 * - 18 dB/oct Low Cut / Tight HPF (80..160 Hz)
 */
class VocalStartStageDSP
{
public:
    VocalStartStageDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

        for (int ch = 0; ch < 2; ++ch)
        {
            hpf2nd[ch].reset();
            hpf1st[ch].reset();
        }

        updateFilters(currentHpfFreq);
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            hpf2nd[ch].reset();
            hpf1st[ch].reset();
        }
    }

    void setParameters(float trimDb, float hpfFreq, int vocalMode, bool stereoSpread70 = false)
    {
        juce::ignoreUnused(vocalMode, stereoSpread70);
        inputGainLin = std::pow(10.0f, trimDb / 20.0f);

        if (std::abs(hpfFreq - currentHpfFreq) > 0.5f)
        {
            currentHpfFreq = hpfFreq;
            updateFilters(currentHpfFreq);
        }
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();

        if (numSamples == 0 || numChannels == 0)
            return;

        // 1. Apply Input Trim
        buffer.applyGain(inputGainLin);

        // 2. Apply 18 dB/oct HPF (Low Cut / Tight)
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            auto& f2 = hpf2nd[ch < 2 ? ch : 0];
            auto& f1 = hpf1st[ch < 2 ? ch : 0];

            for (int i = 0; i < numSamples; ++i)
            {
                data[i] = f1.processSample(f2.processSample(data[i]));
            }
        }
    }

private:
    void updateFilters(float freq)
    {
        freq = std::clamp(freq, 40.0f, 400.0f);
        auto coefs2nd = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, freq, 0.7071f);
        auto coefs1st = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(currentSampleRate, freq);

        for (int ch = 0; ch < 2; ++ch)
        {
            hpf2nd[ch].coefficients = coefs2nd;
            hpf1st[ch].coefficients = coefs1st;
        }
    }

    double currentSampleRate { 44100.0 };
    float inputGainLin { 1.0f };
    float currentHpfFreq { 90.0f };

    juce::dsp::IIR::Filter<float> hpf2nd[2];
    juce::dsp::IIR::Filter<float> hpf1st[2];
};

} // namespace AsanovSound
