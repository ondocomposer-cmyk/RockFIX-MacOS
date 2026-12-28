#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>

namespace GuitarFixDSP
{

/**
 * AcousticSubInfrasonicHPF:
 * Dedicated 2-Stage Acoustic Finishing Stage (Zero-UI, Hardcoded under the hood):
 *
 * Signal Flow:
 * [Signal after Acoustic Glue Bus Compressor]
 *        │
 *        ▼
 * [Stage 1: Hidden Low Cut HPF 30 Hz (18 dB/oct Butterworth)] ──── DC-offset & infrasonic pick-slap cut
 *        │
 *        ▼
 * [Stage 2: Hidden Side-HPF 120 Hz (12 dB/oct Butterworth)]   ──── Centering residual low-end strictly in Mid (mono)
 *        │
 *        ▼
 * [Master Gain (130 px card) -> True-Peak Clipper -1.0 dBFS]  ───► [Stereo Out]
 *
 * Benefits:
 * - Stage 1: Eliminates DC-offset and infrasonic thumps from aggressive pick slaps on the soundboard.
 * - Stage 2: M/S decomposition filters Side channel below 120 Hz (Side -> 0), locking fundamental
 *   energy below 120 Hz into solid center mono, eliminating phase smearing against kick and bass,
 *   while preserving 100% of the 75% L / 75% R acoustic stereo soundstage and air above 120 Hz.
 * - Zero heap allocations in real-time processing thread.
 */
class AcousticSubInfrasonicHPF
{
public:
    AcousticSubInfrasonicHPF() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;

        // Stage 1: HPF 30.0 Hz (18 dB/oct Butterworth: 2nd order Q=1.0 + 1st order)
        auto sub2ndCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 30.0f, 1.0f);
        auto sub1stCoeffs = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(currentSampleRate, 30.0f);

        for (int ch = 0; ch < 2; ++ch)
        {
            subHpf2nd[ch].coefficients = sub2ndCoeffs;
            subHpf1st[ch].coefficients = sub1stCoeffs;
            subHpf2nd[ch].reset();
            subHpf1st[ch].reset();
        }

        // Stage 2: Acoustic Mono-Maker Side-HPF 120.0 Hz (12 dB/oct Butterworth Q=0.7071)
        auto sideHpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 120.0f, 0.7071f);
        sideHpf.coefficients = sideHpfCoeffs;
        sideHpf.reset();
    }

    void reset() noexcept
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            subHpf2nd[ch].reset();
            subHpf1st[ch].reset();
        }
        sideHpf.reset();
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples) noexcept
    {
        if (numSamples <= 0)
            return;

        const int numChannels = buffer.getNumChannels();
        float* chL = buffer.getWritePointer(0);
        float* chR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        // Stage 1: Infrasonic Low Cut: HPF 30 Hz (18 dB/oct Butterworth)
        for (int i = 0; i < numSamples; ++i)
        {
            chL[i] = subHpf1st[0].processSample(subHpf2nd[0].processSample(chL[i]));
            if (chR != nullptr)
                chR[i] = subHpf1st[1].processSample(subHpf2nd[1].processSample(chR[i]));
        }

        // Stage 2: Acoustic Mono-Maker: Side-HPF 120 Hz (12 dB/oct Butterworth)
        // Mid = 0.5 * (L + R), Side = 0.5 * (L - R)
        // Side_filtered -> 0 below 120 Hz, collapsing sub-120 Hz energy into 100% solid center Mid
        if (chR != nullptr)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                const float inL = chL[i];
                const float inR = chR[i];

                const float mid  = 0.5f * (inL + inR);
                const float side = 0.5f * (inL - inR);

                const float sideFiltered = sideHpf.processSample(side);

                chL[i] = mid + sideFiltered;
                chR[i] = mid - sideFiltered;
            }
        }
    }

private:
    double currentSampleRate = 44100.0;
    juce::dsp::IIR::Filter<float> subHpf2nd[2];
    juce::dsp::IIR::Filter<float> subHpf1st[2];
    juce::dsp::IIR::Filter<float> sideHpf;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AcousticSubInfrasonicHPF)
};

} // namespace GuitarFixDSP
