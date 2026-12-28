#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <algorithm>
#include "../Common/InterPluginRhythmHub.h"

namespace GuitarFixDSP
{

/**
 * RhythmLevelBalancerDSP: Automatic Loudness Equalizer for Rhythm Guitars.
 * 
 * Functions in two complementary modes:
 * 1. Single Track (Stereo Emulation): Continuously balances RMS energy between the
 *    Left (SM57 Cap Edge) and Right (Royer R-121 Ribbon) channels to maintain a solid,
 *    unwavering 50/50 phantom stereo center without phase artifacts or pumping.
 * 2. Separate Tracks (Left 90% L / Right 90% R): Uses InterPluginRhythmHub to cross-compare
 *    power between individual DAW tracks, applying a subtle differential trim (up to +/-3 dB)
 *    so left and right rhythm guitars sit at perfectly matched perceptual loudness in the mix.
 */
class RhythmLevelBalancerDSP
{
public:
    RhythmLevelBalancerDSP() = default;

    void prepare(double newSampleRate, int /*samplesPerBlock*/)
    {
        sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 44100.0;

        // RMS integration: ~250 ms time constant
        rmsCoeff = std::exp(-1.0f / (float)(sampleRate * 0.250));

        // Gain smoothing filter: ~150 ms time constant to eliminate zipper noise and flutter
        smoothCoeff = 1.0f - std::exp(-1.0f / (float)(sampleRate * 0.150));

        reset();
    }

    void reset()
    {
        powerL = 0.0f;
        powerR = 0.0f;
        smoothGainL = 1.0f;
        smoothGainR = 1.0f;
        targetGainL = 1.0f;
        targetGainR = 1.0f;
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples, int trackMode)
    {
        const int numChannels = buffer.getNumChannels();
        if (numSamples == 0 || numChannels == 0)
            return;

        // ---------------------------------------------------------------------
        // Case 1: Single Track Emulation (Dual mics inside a single stereo buffer)
        // ---------------------------------------------------------------------
        if (trackMode == 2 && numChannels >= 2)
        {
            float* dataL = buffer.getWritePointer(0);
            float* dataR = buffer.getWritePointer(1);

            for (int i = 0; i < numSamples; ++i)
            {
                const float sL = dataL[i];
                const float sR = dataR[i];

                powerL = powerL * rmsCoeff + (1.0f - rmsCoeff) * (sL * sL);
                powerR = powerR * rmsCoeff + (1.0f - rmsCoeff) * (sR * sR);

                // Update targets every 16 samples for efficiency
                if ((i & 15) == 0)
                {
                    if (powerL > 1e-6f && powerR > 1e-6f)
                    {
                        const float dbL = 10.0f * std::log10(powerL + 1e-12f);
                        const float dbR = 10.0f * std::log10(powerR + 1e-12f);
                        const float diffDb = std::clamp(dbL - dbR, -3.0f, 3.0f);

                        targetGainL = std::pow(10.0f, -0.5f * diffDb / 20.0f);
                        targetGainR = std::pow(10.0f, +0.5f * diffDb / 20.0f);
                    }
                    else
                    {
                        // Silence or pause - gently drift back to unity
                        targetGainL = 1.0f;
                        targetGainR = 1.0f;
                    }
                }

                smoothGainL += smoothCoeff * (targetGainL - smoothGainL);
                smoothGainR += smoothCoeff * (targetGainR - smoothGainR);

                dataL[i] *= smoothGainL;
                dataR[i] *= smoothGainR;
            }
            return;
        }

        // ---------------------------------------------------------------------
        // Case 2: Separate DAW Tracks (Track 0: Left 90% L, Track 1: Right 90% R)
        // ---------------------------------------------------------------------
        const float* readL = buffer.getReadPointer(0);
        const float* readR = (numChannels > 1) ? buffer.getReadPointer(1) : readL;

        float blockEnergy = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            const float monoSum = 0.5f * (readL[i] + readR[i]);
            blockEnergy += monoSum * monoSum;
        }
        const float blockPower = blockEnergy / (float)numSamples;

        auto& hub = AsanovSound::InterPluginRhythmHub::getInstance();
        const bool isLeft = (trackMode == 0);

        if (isLeft)
            hub.postLeftRms(blockPower);
        else
            hub.postRightRms(blockPower);

        // Fetch cross-track differential trim
        const float trimDb = hub.getDifferentialTrimDb(isLeft);
        const float targetGain = std::pow(10.0f, trimDb / 20.0f);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            float g = (ch == 0) ? smoothGainL : smoothGainR;

            for (int i = 0; i < numSamples; ++i)
            {
                g += smoothCoeff * (targetGain - g);
                data[i] *= g;
            }

            if (ch == 0) smoothGainL = g;
            else smoothGainR = g;
        }
    }

private:
    double sampleRate = 44100.0;
    float rmsCoeff = 0.999f;
    float smoothCoeff = 0.001f;

    float powerL = 0.0f;
    float powerR = 0.0f;

    float smoothGainL = 1.0f;
    float smoothGainR = 1.0f;
    float targetGainL = 1.0f;
    float targetGainR = 1.0f;

    JUCE_DECLARE_NON_COPYABLE(RhythmLevelBalancerDSP)
};

} // namespace GuitarFixDSP
