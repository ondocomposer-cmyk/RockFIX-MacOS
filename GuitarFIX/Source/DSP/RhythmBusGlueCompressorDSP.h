#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>

namespace AsanovSound
{

/**
 * RhythmBusGlueCompressorDSP: Hidden studio rhythm bus glue compressor (Cascade 3).
 * VCA/SSL topology with soft-knee (2.5 dB), sidechain HPF at 90 Hz, 30ms attack, 80ms release,
 * ratio 2.5:1, and automatic makeup gain.
 * Glues double-tracked guitars into a single cohesive wall of sound.
 */
class RhythmBusGlueCompressorDSP
{
public:
    RhythmBusGlueCompressorDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
        reset();
    }

    void reset()
    {
        scHpfStateL1 = scHpfStateL2 = 0.0f;
        scHpfStateR1 = scHpfStateR2 = 0.0f;

        detectorEnv = 0.0f;
        currentGrDb = 0.0f;

        smoothedNetGainLin.reset(currentSampleRate, 0.005); // 5 ms gain smoothing
        smoothedNetGainLin.setCurrentAndTargetValue(1.0f);

        updateScFilterCoefficients();
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        if (numSamples <= 0)
            return;

        const int numChannels = buffer.getNumChannels();
        if (numChannels == 0)
            return;

        float* channelL = buffer.getWritePointer(0);
        float* channelR = (numChannels > 1) ? buffer.getWritePointer(1) : channelL;

        const float attackCoeff  = std::exp(-1.0f / (float)(currentSampleRate * 0.030)); // 30.0 ms attack
        const float releaseCoeff = std::exp(-1.0f / (float)(currentSampleRate * 0.080)); // 80.0 ms release

        constexpr float kThresholdDb = -16.0f; // Calibrated for -15 dBFS amp/cab block
        constexpr float kKneeDb      = 2.5f;   // Soft-knee width
        constexpr float kRatio       = 2.5f;   // Fixed 2.5:1 glue ratio
        constexpr float kHalfKnee    = kKneeDb * 0.5f;
        constexpr float kInvRatio    = 1.0f / kRatio;

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = channelL[i];
            const float inR = channelR[i];

            // 1. Sidechain 90 Hz High-Pass Filter (Direct Form II Transposed)
            const float scL = hpfB0 * inL + scHpfStateL1;
            scHpfStateL1 = hpfB1 * inL - hpfA1 * scL + scHpfStateL2;
            scHpfStateL2 = hpfB2 * inL - hpfA2 * scL;

            const float scR = hpfB0 * inR + scHpfStateR1;
            scHpfStateR1 = hpfB1 * inR - hpfA1 * scR + scHpfStateR2;
            scHpfStateR2 = hpfB2 * inR - hpfA2 * scR;

            // Stereo linked detector (maximum of both channels)
            const float scAmp = std::max(std::abs(scL), std::abs(scR));

            // Envelope follower with 30ms attack / 80ms release ballistics
            if (scAmp > detectorEnv)
                detectorEnv = attackCoeff * detectorEnv + (1.0f - attackCoeff) * scAmp;
            else
                detectorEnv = releaseCoeff * detectorEnv + (1.0f - releaseCoeff) * scAmp;

            // 2. Soft-Knee Static Characteristic
            const float envDb = 20.0f * std::log10(detectorEnv + 1e-12f);
            float grDb = 0.0f;

            if (envDb < (kThresholdDb - kHalfKnee))
            {
                grDb = 0.0f; // Below knee: linear
            }
            else if (envDb > (kThresholdDb + kHalfKnee))
            {
                // Above knee: full ratio compression
                grDb = (envDb - kThresholdDb) * (1.0f - kInvRatio);
            }
            else
            {
                // In soft-knee: quadratic interpolation
                const float delta = envDb - kThresholdDb + kHalfKnee;
                grDb = (1.0f - kInvRatio) * (delta * delta) / (2.0f * kKneeDb);
            }

            // Clamp max glue compression to a safe 4.5 dB
            grDb = std::clamp(grDb, 0.0f, 4.5f);
            currentGrDb = grDb;

            // 3. Auto-Makeup Gain: +CurrentGR * 0.65 dB
            // Net gain in dB = -grDb + (grDb * 0.65f) = -grDb * 0.35f
            const float netGainDb = -grDb * 0.35f;
            const float targetNetGainLin = std::pow(10.0f, netGainDb / 20.0f);

            smoothedNetGainLin.setTargetValue(targetNetGainLin);
            const float g = smoothedNetGainLin.getNextValue();

            channelL[i] = inL * g;
            if (numChannels > 1)
                channelR[i] = inR * g;
        }
    }

    float getCurrentGainReductionDb() const noexcept { return currentGrDb; }

private:
    double currentSampleRate { 44100.0 };

    // 90 Hz Butterworth High-Pass coefficients (12 dB/oct)
    float hpfB0 { 1.0f }, hpfB1 { 0.0f }, hpfB2 { 0.0f };
    float hpfA1 { 0.0f }, hpfA2 { 0.0f };
    float scHpfStateL1 { 0.0f }, scHpfStateL2 { 0.0f };
    float scHpfStateR1 { 0.0f }, scHpfStateR2 { 0.0f };

    float detectorEnv { 0.0f };
    float currentGrDb { 0.0f };
    juce::SmoothedValue<float> smoothedNetGainLin;

    void updateScFilterCoefficients()
    {
        const double w0 = 2.0 * juce::MathConstants<double>::pi * 90.0 / currentSampleRate;
        const double cosW0 = std::cos(w0);
        const double sinW0 = std::sin(w0);
        constexpr double Q = 0.7071067811865475; // Butterworth Q
        const double alpha = sinW0 / (2.0 * Q);

        const double a0 = 1.0 + alpha;
        hpfB0 = (float)((1.0 + cosW0) * 0.5 / a0);
        hpfB1 = (float)(-(1.0 + cosW0) / a0);
        hpfB2 = (float)((1.0 + cosW0) * 0.5 / a0);
        hpfA1 = (float)(-2.0 * cosW0 / a0);
        hpfA2 = (float)((1.0 - alpha) / a0);
    }

    JUCE_DECLARE_NON_COPYABLE(RhythmBusGlueCompressorDSP)
};

} // namespace AsanovSound
