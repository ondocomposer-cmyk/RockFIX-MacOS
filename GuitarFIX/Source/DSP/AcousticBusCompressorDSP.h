#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>

namespace AsanovSound
{

/**
 * AcousticBusCompressorDSP:
 * Invisible Opto/VCA Bus Leveler for Acoustic Guitars.
 * 
 * Smooths chord strums and keeps rhythmic balance tight:
 * - Fixed 3:1 ratio.
 * - Attack 25 ms (preserves pick impact and string transient snap).
 * - Release 120 ms (gentle musical release).
 * - Sidechain HPF @ 120 Hz (prevents compression pumping from boomy guitar low-end).
 * - Maximum gain reduction clamped strictly to 2.5 dB GR.
 * - Automatic soft-knee makeup gain.
 */
class AcousticBusCompressorDSP
{
public:
    AcousticBusCompressorDSP() = default;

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

        smoothedNetGainLin.reset(currentSampleRate, 0.005); // 5 ms smoothing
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

        const float attackCoeff  = std::exp(-1.0f / (float)(currentSampleRate * 0.025)); // 25.0 ms attack
        const float releaseCoeff = std::exp(-1.0f / (float)(currentSampleRate * 0.120)); // 120.0 ms release

        constexpr float kThresholdDb = -18.0f; // Calibrated for nominal acoustic guitar level
        constexpr float kKneeDb      = 3.0f;   // Soft-knee width
        constexpr float kRatio       = 3.0f;   // 3:1 ratio
        constexpr float kHalfKnee    = kKneeDb * 0.5f;
        constexpr float kInvRatio    = 1.0f / kRatio;
        constexpr float kMaxGrDb     = 2.5f;   // Clamped strictly to 2.5 dB GR

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = channelL[i];
            const float inR = channelR[i];

            // 1. Sidechain 120 Hz High-Pass Filter (Direct Form II Transposed)
            const float scL = hpfB0 * inL + scHpfStateL1;
            scHpfStateL1 = hpfB1 * inL - hpfA1 * scL + scHpfStateL2;
            scHpfStateL2 = hpfB2 * inL - hpfA2 * scL;

            const float scR = hpfB0 * inR + scHpfStateR1;
            scHpfStateR1 = hpfB1 * inR - hpfA1 * scR + scHpfStateR2;
            scHpfStateR2 = hpfB2 * inR - hpfA2 * scR;

            // Stereo linked detector (peak amplitude)
            const float scAmp = std::max(std::abs(scL), std::abs(scR));

            // Envelope follower with 25ms attack / 120ms release ballistics
            if (scAmp > detectorEnv)
                detectorEnv = scAmp + attackCoeff * (detectorEnv - scAmp);
            else
                detectorEnv = scAmp + releaseCoeff * (detectorEnv - scAmp);

            // Convert detector envelope to decibels
            const float envDb = (detectorEnv > 1.0e-5f)
                ? (20.0f * std::log10(detectorEnv))
                : -100.0f;

            // Soft-knee static gain computer
            float gainReductionDb = 0.0f;
            const float overThreshold = envDb - kThresholdDb;

            if (overThreshold <= -kHalfKnee)
            {
                gainReductionDb = 0.0f;
            }
            else if (overThreshold < kHalfKnee)
            {
                const float kneeFraction = overThreshold + kHalfKnee;
                gainReductionDb = (1.0f - kInvRatio) * (kneeFraction * kneeFraction) / (2.0f * kKneeDb);
            }
            else
            {
                gainReductionDb = (1.0f - kInvRatio) * overThreshold;
            }

            // Strictly clamp maximum compression to 2.5 dB GR
            gainReductionDb = std::clamp(gainReductionDb, 0.0f, kMaxGrDb);
            currentGrDb = gainReductionDb;

            // Automatic makeup gain (~0.8 dB)
            constexpr float kAutoMakeupDb = 0.8f;
            const float netGainDb = -gainReductionDb + kAutoMakeupDb;
            const float netGainLin = std::pow(10.0f, netGainDb / 20.0f);

            smoothedNetGainLin.setTargetValue(netGainLin);
            const float currentGain = smoothedNetGainLin.getNextValue();

            channelL[i] = inL * currentGain;
            channelR[i] = inR * currentGain;
        }
    }

    float getCurrentGainReductionDb() const noexcept { return currentGrDb; }

private:
    double currentSampleRate = 44100.0;

    // Sidechain 120 Hz Butterworth 2nd-order HPF coefficients
    float hpfB0 = 1.0f, hpfB1 = 0.0f, hpfB2 = 0.0f;
    float hpfA1 = 0.0f, hpfA2 = 0.0f;

    // Filter states
    float scHpfStateL1 = 0.0f, scHpfStateL2 = 0.0f;
    float scHpfStateR1 = 0.0f, scHpfStateR2 = 0.0f;

    float detectorEnv = 0.0f;
    float currentGrDb = 0.0f;
    juce::SmoothedValue<float> smoothedNetGainLin;

    void updateScFilterCoefficients()
    {
        constexpr double f0 = 120.0; // 120 Hz cutoff
        constexpr double Q  = 0.7071;

        const double w0    = 2.0 * juce::MathConstants<double>::pi * f0 / currentSampleRate;
        const double cosW0 = std::cos(w0);
        const double alpha = std::sin(w0) / (2.0 * Q);

        const double a0 = 1.0 + alpha;
        hpfB0 = (float)(((1.0 + cosW0) * 0.5) / a0);
        hpfB1 = (float)((-(1.0 + cosW0)) / a0);
        hpfB2 = (float)(((1.0 + cosW0) * 0.5) / a0);
        hpfA1 = (float)((-2.0 * cosW0) / a0);
        hpfA2 = (float)((1.0 - alpha) / a0);
    }
};

} // namespace AsanovSound
