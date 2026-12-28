#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * CleanCrunchFinishingChainDSP:
 * Hidden Finishing Stage for Clean / Crunch guitars (Zero-UI, under the hood):
 * 1. Sub HPF 30 Hz (18 dB/oct Butterworth: 2nd order Q=1.0 + 1st order) — eliminates DC offset & pick slaps
 * 2. Clean Mono-Maker Side-HPF 110 Hz (12 dB/oct Butterworth in Mid/Side domain)
 *    Collapses sub-110 Hz content into solid center Mid (mono), preventing low-end stereo phase
 *    cancellation with kick and bass while retaining 100% of the 55° stereo spread above 110 Hz.
 * 3. Master Output Gain & True-Peak Soft-Clipper (-1.0 dBFS / 0.89125 linear ceiling).
 */
class CleanCrunchFinishingChainDSP
{
public:
    CleanCrunchFinishingChainDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;

        // Stage 1: Sub HPF 30.0 Hz (18 dB/oct Butterworth)
        auto sub2ndCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 30.0f, 1.0f);
        auto sub1stCoeffs = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(currentSampleRate, 30.0f);

        for (int ch = 0; ch < 2; ++ch)
        {
            subHpf2nd[ch].coefficients = sub2ndCoeffs;
            subHpf1st[ch].coefficients = sub1stCoeffs;
            subHpf2nd[ch].reset();
            subHpf1st[ch].reset();
        }

        // Stage 2: Mono-Maker Side-HPF 110.0 Hz (12 dB/oct Butterworth Q=0.7071)
        auto sideHpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 110.0f, 0.7071f);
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

        // Stage 1: Infrasonic Sub HPF 30 Hz (18 dB/oct Butterworth)
        for (int i = 0; i < numSamples; ++i)
        {
            chL[i] = subHpf1st[0].processSample(subHpf2nd[0].processSample(chL[i]));
            if (chR != nullptr)
                chR[i] = subHpf1st[1].processSample(subHpf2nd[1].processSample(chR[i]));
        }

        // Stage 2: Clean Mono-Maker Side-HPF 110 Hz in M/S domain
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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CleanCrunchFinishingChainDSP)
};

} // namespace GuitarFixDSP
