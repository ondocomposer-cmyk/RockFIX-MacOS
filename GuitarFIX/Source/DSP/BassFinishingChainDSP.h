#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <algorithm>

namespace BassFix
{

/**
 * BassFinishingChainDSP: Hidden Master Finishing & Conditioning Strip for Bass Guitar
 *
 * Placed strictly at the conclusion of all bass processing (post Clean/Clank/Grit sum, EQ, and Comp).
 * Hidden from the UI as a non-switchable, production-standard master strip.
 *
 * Signal Flow:
 * 1. Infrasonic Low Cut: 22.0 Hz (18 dB/oct Butterworth HPF: 2nd order Q=1.0 + 1st order)
 *    - Eliminates DC offset, subsonic rumble without compromising Low B (30.8 Hz) or Low A (27.5 Hz)
 * 2. Cardboard Mud Cut (De-box): 450.0 Hz (-2.5 dB, Bell Q=1.35)
 *    - Clears out the hollow 400-500 Hz resonance clashing with snare drum and rhythm guitars
 * 3. Harshness High Cut (LPF): 7.2 kHz (12 dB/oct Butterworth LPF: 2nd order Q=0.7071)
 *    - Tames high-frequency fret scrape and digital fuzz, preserving air for cymbals and vocals
 * 4. Bass Mono-Maker (Side-HPF): 110.0 Hz (12 dB/oct strictly on the Side M/S channel)
 *    - Collapses all energy below 110 Hz to 100% center mono while leaving stereo width above 110 Hz intact
 * 5. Transparent Soft-Clipper & True-Peak Ceiling: -1.0 dBFS (0.89125 linear)
 *    - Smoothly rounds off micro-transients from hard picks or slap without audible pumping
 */
class BassFinishingChainDSP
{
public:
    BassFinishingChainDSP() = default;
    ~BassFinishingChainDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = sampleRate > 8000.0 ? sampleRate : 44100.0;

        // 1. Infrasonic Low Cut: 22 Hz (18 dB/oct = 2nd order Q=1.0 + 1st order)
        auto sub2ndCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 22.0f, 1.0f);
        auto sub1stCoeffs = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(currentSampleRate, 22.0f);

        for (int ch = 0; ch < 2; ++ch)
        {
            subHpf2nd[ch].coefficients = sub2ndCoeffs;
            subHpf1st[ch].coefficients = sub1stCoeffs;
            subHpf2nd[ch].reset();
            subHpf1st[ch].reset();
        }

        // 2. Cardboard Mud Cut: 450 Hz Bell, Q = 1.35, -2.5 dB gain reduction
        const float mudGainLinear = juce::Decibels::decibelsToGain(-2.5f);
        auto mudCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 450.0f, 1.35f, mudGainLinear);

        for (int ch = 0; ch < 2; ++ch)
        {
            mudBell[ch].coefficients = mudCoeffs;
            mudBell[ch].reset();
        }

        // 3. Harshness High Cut: 7.2 kHz (12 dB/oct 2nd order Butterworth, Q = 0.7071)
        auto lpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 7200.0f, 0.7071f);

        for (int ch = 0; ch < 2; ++ch)
        {
            highCutLpf[ch].coefficients = lpfCoeffs;
            highCutLpf[ch].reset();
        }

        // 4. Bass Mono-Maker (Side-HPF): 110 Hz 12 dB/oct Butterworth strictly on Side channel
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
            mudBell[ch].reset();
            highCutLpf[ch].reset();
        }
        sideHpf.reset();
    }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        float* channelDataL = buffer.getWritePointer(0);
        float* channelDataR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        // Stage 1 & 2 & 3: Stereo/Dual-mono filtering
        // 1. Infrasonic Low Cut (22 Hz 18 dB/oct)
        // 2. Mud Bell (450 Hz -2.5 dB)
        // 3. High Cut LPF (7.2 kHz 12 dB/oct)
        for (int i = 0; i < numSamples; ++i)
        {
            float sL = channelDataL[i];
            sL = subHpf2nd[0].processSample(sL);
            sL = subHpf1st[0].processSample(sL);
            sL = mudBell[0].processSample(sL);
            sL = highCutLpf[0].processSample(sL);
            channelDataL[i] = sL;

            if (channelDataR != nullptr)
            {
                float sR = channelDataR[i];
                sR = subHpf2nd[1].processSample(sR);
                sR = subHpf1st[1].processSample(sR);
                sR = mudBell[1].processSample(sR);
                sR = highCutLpf[1].processSample(sR);
                channelDataR[i] = sR;
            }
        }

        // Stage 4: Bass Mono-Maker (Side-HPF at 110 Hz)
        // If buffer is stereo, decompose into Mid and Side, filter Side, and reconstruct
        if (channelDataR != nullptr)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                const float inL = channelDataL[i];
                const float inR = channelDataR[i];

                const float mid  = 0.5f * (inL + inR);
                const float side = 0.5f * (inL - inR);

                // High-pass filter Side channel at 110 Hz:
                // Energy below 110 Hz on Side approaches 0 (collapsing to pure Mid mono),
                // while energy above 110 Hz retains its full stereo width!
                const float sideFiltered = sideHpf.processSample(side);

                channelDataL[i] = mid + sideFiltered;
                channelDataR[i] = mid - sideFiltered;
            }
        }

        // Final Soft-Clipper / True-Peak ceiling runs strictly after Master Output Gain in PluginProcessor.cpp
    }

private:
    double currentSampleRate = 44100.0;

    // 1. Infrasonic 22 Hz HPF (3rd order: 2nd order + 1st order)
    juce::dsp::IIR::Filter<float> subHpf2nd[2];
    juce::dsp::IIR::Filter<float> subHpf1st[2];

    // 2. Mud Cut 450 Hz Bell
    juce::dsp::IIR::Filter<float> mudBell[2];

    // 3. High Cut 7.2 kHz LPF
    juce::dsp::IIR::Filter<float> highCutLpf[2];

    // 4. Mono-Maker Side HPF (110 Hz 12 dB/oct Butterworth)
    juce::dsp::IIR::Filter<float> sideHpf;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BassFinishingChainDSP)
};

} // namespace BassFix
