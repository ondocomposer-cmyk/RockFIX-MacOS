#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>

namespace AsanovSound
{

/**
 * RhythmDynamicTightDSP: Hidden studio dynamic tight filter (Cascade 1).
 * Tames palm mute low-end thump at 105 Hz (Dynamic Bell Q=1.8, Attack 8ms, Release 45ms, GR max 3.5 dB)
 * without thinning open strings or lead articulation.
 */
class RhythmDynamicTightDSP
{
public:
    RhythmDynamicTightDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
        reset();
    }

    void reset()
    {
        bpStateL1 = bpStateL2 = 0.0f;
        bpStateR1 = bpStateR2 = 0.0f;
        bellStateL1 = bellStateL2 = 0.0f;
        bellStateR1 = bellStateR2 = 0.0f;

        detectorEnv = 0.0f;
        currentGrDb = 0.0f;
        smoothedGainReductionDb.reset(currentSampleRate, 0.010); // 10 ms coefficient smoothing
        smoothedGainReductionDb.setCurrentAndTargetValue(0.0f);

        updateCoefficients(0.0f);
    }

    /**
     * Process stereo audio buffer through hidden dynamic tight stage.
     */
    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        if (numSamples <= 0)
            return;

        const int numChannels = buffer.getNumChannels();
        if (numChannels == 0)
            return;

        float* channelL = buffer.getWritePointer(0);
        float* channelR = (numChannels > 1) ? buffer.getWritePointer(1) : channelL;

        const float attackCoeff = std::exp(-1.0f / (float)(currentSampleRate * 0.008));  // 8.0 ms attack
        const float releaseCoeff = std::exp(-1.0f / (float)(currentSampleRate * 0.045)); // 45.0 ms release

        constexpr float kThresholdLin = 0.12589254f; // -18.0 dBFS threshold for 105 Hz band

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = channelL[i];
            const float inR = channelR[i];

            // 1. Sidechain 105 Hz Bandpass Filter (Direct Form II Transposed)
            const float bpL = bpB0 * inL + bpStateL1;
            bpStateL1 = bpB1 * inL - bpA1 * bpL + bpStateL2;
            bpStateL2 = bpB2 * inL - bpA2 * bpL;

            const float bpR = bpB0 * inR + bpStateR1;
            bpStateR1 = bpB1 * inR - bpA1 * bpR + bpStateR2;
            bpStateR2 = bpB2 * inR - bpA2 * bpR;

            // Stereo linked peak power in 105 Hz band
            const float bandAmp = std::max(std::abs(bpL), std::abs(bpR));

            // Envelope ballistics
            if (bandAmp > detectorEnv)
                detectorEnv = attackCoeff * detectorEnv + (1.0f - attackCoeff) * bandAmp;
            else
                detectorEnv = releaseCoeff * detectorEnv + (1.0f - releaseCoeff) * bandAmp;

            // Calculate gain reduction in dB
            float grDb = 0.0f;
            if (detectorEnv > kThresholdLin)
            {
                const float envDb = 20.0f * std::log10(detectorEnv + 1e-12f);
                const float excessDb = envDb - (-18.0f);
                // Ratio 2.5:1 dynamic slope
                grDb = excessDb * (1.0f - 1.0f / 2.5f);
                grDb = std::clamp(grDb, 0.0f, 3.5f); // Max 3.5 dB clamp
            }

            smoothedGainReductionDb.setTargetValue(grDb);
            const float currentSmoothGr = smoothedGainReductionDb.getNextValue();

            // Update bell filter coefficients if gain reduction changed meaningfully
            if (std::abs(currentSmoothGr - currentGrDb) > 0.02f)
            {
                currentGrDb = currentSmoothGr;
                updateCoefficients(currentGrDb);
            }

            // 2. Apply Dynamic Bell Filter (-currentGrDb at 105 Hz, Q=1.8)
            const float outL = bellB0 * inL + bellStateL1;
            bellStateL1 = bellB1 * inL - bellA1 * outL + bellStateL2;
            bellStateL2 = bellB2 * inL - bellA2 * outL;

            const float outR = bellB0 * inR + bellStateR1;
            bellStateR1 = bellB1 * inR - bellA1 * outR + bellStateR2;
            bellStateR2 = bellB2 * inR - bellA2 * outR;

            channelL[i] = outL;
            if (numChannels > 1)
                channelR[i] = outR;
        }
    }

    float getCurrentTightReductionDb() const noexcept { return currentGrDb; }

private:
    double currentSampleRate { 44100.0 };

    // 105 Hz Bandpass (Q=1.8) filter coefficients
    float bpB0 { 0.0f }, bpB1 { 0.0f }, bpB2 { 0.0f };
    float bpA1 { 0.0f }, bpA2 { 0.0f };
    float bpStateL1 { 0.0f }, bpStateL2 { 0.0f };
    float bpStateR1 { 0.0f }, bpStateR2 { 0.0f };

    // Dynamic 105 Hz Bell Filter coefficients
    float bellB0 { 1.0f }, bellB1 { 0.0f }, bellB2 { 0.0f };
    float bellA1 { 0.0f }, bellA2 { 0.0f };
    float bellStateL1 { 0.0f }, bellStateL2 { 0.0f };
    float bellStateR1 { 0.0f }, bellStateR2 { 0.0f };

    float detectorEnv { 0.0f };
    float currentGrDb { 0.0f };
    juce::SmoothedValue<float> smoothedGainReductionDb;

    void updateCoefficients(float grDb)
    {
        const double w0 = 2.0 * juce::MathConstants<double>::pi * 105.0 / currentSampleRate;
        const double cosW0 = std::cos(w0);
        const double sinW0 = std::sin(w0);
        constexpr double Q = 1.8;
        const double alpha = sinW0 / (2.0 * Q);

        // Constant skirt gain bandpass coefficients
        const double bpA0 = 1.0 + alpha;
        bpB0 = (float)(alpha / bpA0);
        bpB1 = 0.0f;
        bpB2 = (float)(-alpha / bpA0);
        bpA1 = (float)(-2.0 * cosW0 / bpA0);
        bpA2 = (float)((1.0 - alpha) / bpA0);

        // Dynamic Bell Filter: Cut by grDb (Gain = -grDb)
        const double gainDb = -static_cast<double>(grDb);
        const double A = std::pow(10.0, gainDb / 40.0);

        const double bellA0 = 1.0 + alpha / A;
        bellB0 = (float)((1.0 + alpha * A) / bellA0);
        bellB1 = (float)((-2.0 * cosW0) / bellA0);
        bellB2 = (float)((1.0 - alpha * A) / bellA0);
        bellA1 = (float)((-2.0 * cosW0) / bellA0);
        bellA2 = (float)((1.0 - alpha / A) / bellA0);
    }

    JUCE_DECLARE_NON_COPYABLE(RhythmDynamicTightDSP)
};

} // namespace AsanovSound
