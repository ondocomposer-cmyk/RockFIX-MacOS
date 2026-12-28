#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

namespace AsanovSound
{

/**
 * OthersStyleStageDSP:
 * 1. WIDE BED (65% L/R) - Constant Power Panning Matrix
 * 2. MID-SIDE FOCUS (40% Side Duck) - Dynamic M/S pocket carving for piano
 * 3. MONO / SOLO FOCUS - Direct signal with 35% Left / Center / 35% Right placement
 */
class OthersStyleStageDSP
{
public:
    OthersStyleStageDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate;
        smoothMode.reset(sampleRate, 0.05); // 50 ms smoothing
        smoothMonoPos.reset(sampleRate, 0.05);
    }

    void reset()
    {
        smoothMode.setCurrentAndTargetValue(targetMode);
        smoothMonoPos.setCurrentAndTargetValue(targetMonoPos);
    }

    void setPanMode(int mode) noexcept
    {
        targetMode = std::clamp(mode, 0, 2);
        smoothMode.setTargetValue(static_cast<float>(targetMode));
    }

    void setMonoPosition(int pos) noexcept
    {
        targetMonoPos = std::clamp(pos, 0, 2);
        smoothMonoPos.setTargetValue(static_cast<float>(targetMonoPos));
    }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numSamples == 0 || numChannels == 0)
            return;

        float* left = buffer.getWritePointer(0);
        float* right = (numChannels > 1) ? buffer.getWritePointer(1) : left;

        const int mode = targetMode;

        if (mode == 0)
        {
            // Mode 0: WIDE BED (65% L/R)
            // Constant Power Matrix:
            // L_out = 0.92388f * L_in + 0.38268f * R_in
            // R_out = 0.38268f * L_in + 0.92388f * R_in
            constexpr float c1 = 0.92387953f; // cos(22.5 deg)
            constexpr float c2 = 0.38268343f; // sin(22.5 deg)

            for (int i = 0; i < numSamples; ++i)
            {
                const float inL = left[i];
                const float inR = right[i];

                left[i] = c1 * inL + c2 * inR;
                right[i] = c2 * inL + c1 * inR;
            }
        }
        else if (mode == 1)
        {
            // Mode 1: MID-SIDE FOCUS (40% Side Duck / Mid -2.5 dB, Side +1.5 dB)
            // Mid = 0.5f * (L + R), Side = 0.5f * (L - R)
            constexpr float midGain = 0.7498942f;  // -2.5 dB = 10^(-2.5/20)
            constexpr float sideGain = 1.1885022f; // +1.5 dB = 10^(+1.5/20)

            for (int i = 0; i < numSamples; ++i)
            {
                const float inL = left[i];
                const float inR = right[i];

                const float mid = 0.5f * (inL + inR) * midGain;
                const float side = 0.5f * (inL - inR) * sideGain;

                left[i] = mid + side;
                right[i] = mid - side;
            }
        }
        else
        {
            // Mode 2: MONO / SOLO FOCUS
            // Mono sum
            const int pos = targetMonoPos;
            float gainL = 0.7071f;
            float gainR = 0.7071f;

            if (pos == 0)
            {
                // 35% Left
                gainL = 0.8870f;
                gainR = 0.4617f;
            }
            else if (pos == 2)
            {
                // 35% Right
                gainL = 0.4617f;
                gainR = 0.8870f;
            }

            for (int i = 0; i < numSamples; ++i)
            {
                const float mono = 0.5f * (left[i] + right[i]);
                left[i] = mono * gainL * 1.4142f; // normalise energy
                right[i] = mono * gainR * 1.4142f;
            }
        }
    }

private:
    double currentSampleRate { 44100.0 };
    int targetMode { 0 };
    int targetMonoPos { 1 }; // 0 = Left, 1 = Center, 2 = Right

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothMode;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothMonoPos;
};

} // namespace AsanovSound
