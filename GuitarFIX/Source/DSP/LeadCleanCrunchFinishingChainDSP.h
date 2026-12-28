#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * LeadCleanCrunchFinishingChainDSP: 2-Stage Zero-UI Finishing Chain for Lead Clean / Crunch.
 * Stage 1: Sub HPF 30 Hz (18 dB/oct Butterworth) - completely strips DC offset and pick slap subsonic rumble.
 * Stage 2: Smoothing LPF 12.5 kHz (18 dB/oct Butterworth) - strips digital fizz, preserving warm singing solo tone.
 */
class LeadCleanCrunchFinishingChainDSP
{
public:
    LeadCleanCrunchFinishingChainDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate;

        for (int ch = 0; ch < 2; ++ch)
        {
            subHpf12[ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
            subHpf6[ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });

            smoothLpf12[ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
            smoothLpf6[ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
        }

        updateFilters();
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            subHpf12[(size_t)ch].reset();
            subHpf6[(size_t)ch].reset();
            smoothLpf12[(size_t)ch].reset();
            smoothLpf6[(size_t)ch].reset();
        }
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        if (numSamples <= 0 || currentSampleRate <= 0.0)
            return;

        juce::dsp::AudioBlock<float> block(buffer);
        const int numChannels = std::min(2, buffer.getNumChannels());

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto chBlock = block.getSingleChannelBlock((size_t)ch);
            juce::dsp::ProcessContextReplacing<float> ctx(chBlock);

            // Stage 1: Sub HPF 30 Hz (18 dB/oct = 12 dB/oct + 6 dB/oct)
            subHpf12[(size_t)ch].process(ctx);
            subHpf6[(size_t)ch].process(ctx);

            // Stage 2: Smoothing LPF 12.5 kHz (18 dB/oct = 12 dB/oct + 6 dB/oct)
            smoothLpf12[(size_t)ch].process(ctx);
            smoothLpf6[(size_t)ch].process(ctx);
        }
    }

private:
    double currentSampleRate { 44100.0 };

    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> subHpf12[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> subHpf6[2];

    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> smoothLpf12[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> smoothLpf6[2];

    void updateFilters()
    {
        if (currentSampleRate <= 0.0)
            return;

        // Stage 1: Sub HPF 30 Hz (18 dB/oct)
        auto cHpf12 = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 30.0f, 0.707f);
        auto cHpf6  = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(currentSampleRate, 30.0f);

        // Stage 2: Smoothing LPF 12.5 kHz (18 dB/oct)
        auto cLpf12 = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 12500.0f, 0.707f);
        auto cLpf6  = juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass(currentSampleRate, 12500.0f);

        for (int ch = 0; ch < 2; ++ch)
        {
            *subHpf12[ch].state    = *cHpf12;
            *subHpf6[ch].state     = *cHpf6;
            *smoothLpf12[ch].state = *cLpf12;
            *smoothLpf6[ch].state  = *cLpf6;
        }
    }
};

} // namespace GuitarFixDSP
