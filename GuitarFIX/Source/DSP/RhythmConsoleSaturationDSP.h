#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>

namespace AsanovSound
{

/**
 * RhythmConsoleSaturationDSP: Hidden console transformer saturation & peak soft-clipper (Cascade 4).
 * Adds Neve/API console transformer warmth, 2nd & 3rd order harmonics, and smooth micro-pick
 * peak soft-clipping (-1.5 dBFS soft knee) before the master output stage.
 */
class RhythmConsoleSaturationDSP
{
public:
    RhythmConsoleSaturationDSP() = default;

    void prepare(double /*sampleRate*/, int /*samplesPerBlock*/)
    {
        // Pure memoryless waveshaper with no sample-rate dependent states
    }

    void reset()
    {
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        if (numSamples <= 0)
            return;

        const int numChannels = buffer.getNumChannels();
        if (numChannels == 0)
            return;

        // Peak soft-clipper threshold: -1.5 dBFS
        constexpr float kSoftThreshold = 0.84139514f;
        constexpr float kHeadroom = 1.0f - kSoftThreshold; // ~0.1586f

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);

            for (int i = 0; i < numSamples; ++i)
            {
                const float in = data[i];

                // -------------------------------------------------------------
                // 1. Neve/API Console Transformer Drive & Saturation
                // Subtle drive with asymmetric core flux (2nd harm) and soft curve (3rd harm)
                // -------------------------------------------------------------
                const float x = in * 1.04f;
                const float xTanh = std::tanh(x);
                // Slight quadratic term introduces subtle even-order transformer warmth
                const float xSat = xTanh + 0.035f * (xTanh * xTanh) - 0.005f;
                // Gain normalized to retain unity RMS
                const float consoleOut = xSat * 0.965f;

                // -------------------------------------------------------------
                // 2. Peak Soft-Clipper (-1.5 dBFS soft ceiling)
                // Smoothly rounds off accidental aggressive pick attack spikes by 0.5-1.5 dB
                // -------------------------------------------------------------
                const float absVal = std::abs(consoleOut);
                float out = consoleOut;

                if (absVal > kSoftThreshold)
                {
                    const float over = absVal - kSoftThreshold;
                    const float softClipped = kSoftThreshold + kHeadroom * std::tanh(over / kHeadroom);
                    out = (consoleOut >= 0.0f) ? softClipped : -softClipped;
                }

                data[i] = out;
            }
        }
    }

    JUCE_DECLARE_NON_COPYABLE(RhythmConsoleSaturationDSP)
};

} // namespace AsanovSound
