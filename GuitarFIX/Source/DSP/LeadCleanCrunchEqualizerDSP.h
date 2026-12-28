#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>

namespace GuitarFixDSP
{

/**
 * LeadCleanCrunchEqualizerDSP: 5-Band Surgical Solo Equalizer.
 * Tailored specifically for solo clean/crunch single-note articulation and singing sustain:
 * 1. LOW CUT: HPF 18 dB/oct (120..170 Hz) to clear low-end headroom for bass guitar.
 * 2. LEAD BODY: Bell 320 Hz (0..+4.5 dB, Q=1.3) making single notes fat and warm.
 * 3. NOSE CUT: Bell 650 Hz (0..-4.0 dB, Q=2.0) removing boxy honk.
 * 4. VOCAL SING: Bell 1.8 kHz (0..+4.0 dB, Q=1.5) vocal formant bite and vocal duetting clarity.
 * 5. AIR / SILK: High Shelf 8.5 kHz (0..+3.5 dB, Q=0.8) silky top without digital harshness.
 * Hidden Hard LPF: Fixed 12.5 kHz (18 dB/oct) Butterworth to eliminate fizz.
 */
class LeadCleanCrunchEqualizerDSP
{
public:
    LeadCleanCrunchEqualizerDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate;

        for (int ch = 0; ch < 2; ++ch)
        {
            hpf12[(size_t)ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
            hpf6[(size_t)ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
            bodyFilter[(size_t)ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
            noseFilter[(size_t)ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
            singFilter[(size_t)ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
            silkFilter[(size_t)ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
            hardLpf12[(size_t)ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
            hardLpf6[(size_t)ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
        }

        updateFilters();
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            hpf12[ch].reset();
            hpf6[ch].reset();
            bodyFilter[ch].reset();
            noseFilter[ch].reset();
            singFilter[ch].reset();
            silkFilter[ch].reset();
            hardLpf12[ch].reset();
            hardLpf6[ch].reset();
        }
    }

    void setParameters(float hpfPct, float bodyPct, float nosePct, float singPct, float silkPct) noexcept
    {
        hpfPct  = std::clamp(hpfPct,  0.0f, 100.0f);
        bodyPct = std::clamp(bodyPct, 0.0f, 100.0f);
        nosePct = std::clamp(nosePct, 0.0f, 100.0f);
        singPct = std::clamp(singPct, 0.0f, 100.0f);
        silkPct = std::clamp(silkPct, 0.0f, 100.0f);

        if (std::abs(hpfPct - paramHpf) > 0.1f ||
            std::abs(bodyPct - paramBody) > 0.1f ||
            std::abs(nosePct - paramNose) > 0.1f ||
            std::abs(singPct - paramSing) > 0.1f ||
            std::abs(silkPct - paramSilk) > 0.1f)
        {
            paramHpf  = hpfPct;
            paramBody = bodyPct;
            paramNose = nosePct;
            paramSing = singPct;
            paramSilk = silkPct;
            updateFilters();
        }
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        if (numSamples <= 0 || currentSampleRate <= 0.0)
            return;

        juce::dsp::AudioBlock<float> block(buffer);
        const int numChannels = std::min(2, (int)buffer.getNumChannels());

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto chBlock = block.getSingleChannelBlock((size_t)ch);
            juce::dsp::ProcessContextReplacing<float> ctx(chBlock);

            // 1. HPF 18 dB/oct (12 dB/oct + 6 dB/oct cascade)
            hpf12[(size_t)ch].process(ctx);
            hpf6[(size_t)ch].process(ctx);

            // 2. LEAD BODY (320 Hz)
            bodyFilter[(size_t)ch].process(ctx);

            // 3. NOSE CUT (650 Hz)
            noseFilter[(size_t)ch].process(ctx);

            // 4. VOCAL SING (1.8 kHz)
            singFilter[(size_t)ch].process(ctx);

            // 5. AIR / SILK (8.5 kHz High Shelf)
            silkFilter[(size_t)ch].process(ctx);

            // 6. Hard LPF 12.5 kHz (18 dB/oct)
            hardLpf12[(size_t)ch].process(ctx);
            hardLpf6[(size_t)ch].process(ctx);
        }
    }

private:
    double currentSampleRate { 44100.0 };

    float paramHpf  { 0.0f };
    float paramBody { 0.0f };
    float paramNose { 0.0f };
    float paramSing { 0.0f };
    float paramSilk { 0.0f };

    // 18 dB/oct Low Cut: 12 dB/oct + 6 dB/oct
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> hpf12[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> hpf6[2];

    // 3 Peaking bands + 1 High Shelf
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> bodyFilter[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> noseFilter[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> singFilter[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> silkFilter[2];

    // Hard 18 dB/oct LPF at 12.5 kHz
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> hardLpf12[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> hardLpf6[2];

    void updateFilters()
    {
        if (currentSampleRate <= 0.0)
            return;

        // 1. HPF Low Cut: 120..170 Hz
        float hpfFreq = 120.0f + (paramHpf * 0.01f) * 50.0f;
        auto cHpf12 = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, hpfFreq, 0.707f);
        auto cHpf6  = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(currentSampleRate, hpfFreq);

        // 2. LEAD BODY: 320 Hz, 0..+4.5 dB, Q=1.3
        float bodyGainDb = +(paramBody * 0.01f) * 4.5f;
        auto cBody = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 320.0f, 1.3f, juce::Decibels::decibelsToGain(bodyGainDb));

        // 3. NOSE CUT: 650 Hz, 0..-4.0 dB, Q=2.0
        float noseGainDb = -(paramNose * 0.01f) * 4.0f;
        auto cNose = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 650.0f, 2.0f, juce::Decibels::decibelsToGain(noseGainDb));

        // 4. VOCAL SING: 1.8 kHz, 0..+4.0 dB, Q=1.5
        float singGainDb = +(paramSing * 0.01f) * 4.0f;
        auto cSing = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 1800.0f, 1.5f, juce::Decibels::decibelsToGain(singGainDb));

        // 5. AIR / SILK: 8.5 kHz High Shelf, 0..+3.5 dB, Q=0.8
        float silkGainDb = +(paramSilk * 0.01f) * 3.5f;
        auto cSilk = juce::dsp::IIR::Coefficients<float>::makeHighShelf(currentSampleRate, 8500.0f, 0.8f, juce::Decibels::decibelsToGain(silkGainDb));

        // 6. Hard LPF: 12.5 kHz (18 dB/oct)
        auto cLpf12 = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 12500.0f, 0.707f);
        auto cLpf6  = juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass(currentSampleRate, 12500.0f);

        for (int ch = 0; ch < 2; ++ch)
        {
            *hpf12[ch].state     = *cHpf12;
            *hpf6[ch].state      = *cHpf6;
            *bodyFilter[ch].state= *cBody;
            *noseFilter[ch].state= *cNose;
            *singFilter[ch].state= *cSing;
            *silkFilter[ch].state= *cSilk;
            *hardLpf12[ch].state = *cLpf12;
            *hardLpf6[ch].state  = *cLpf6;
        }
    }
};

} // namespace GuitarFixDSP
