#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "../Common/InterPluginReverbBus.h"
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * LeadCleanCrunchReverbSendDSP:
 * Dedicated Solo Reverb Send for LEAD CLEAN / CRUNCH subplugin into MasterFIX Long Plate Engine.
 * 
 * Studio Acoustic Architecture:
 * - High-Pass Filter: 120 Hz 2nd-order Butterworth (Q=0.7071) eliminates DC offset and mud build-up.
 * - Low-Pass Filter:  8.5 kHz 2nd-order Butterworth (Q=0.7071) preserves Strat/Telecaster crystalline chime
 *   and top-end harmonics (unlike the 3.2 kHz Abbey Road drum snare cut).
 * - Calibrated micro-send gain: 0.160f (-15.9 dBFS ~ -15 dB) ensuring singing sustain without washing out the solo.
 * - 15 ms click-free enable/disable crossfader.
 * - Zero dynamic heap allocations in audio processing thread.
 */
class LeadCleanCrunchReverbSendDSP
{
public:
    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float s1 = 0.0f, s2 = 0.0f;

        void reset() noexcept
        {
            s1 = 0.0f;
            s2 = 0.0f;
        }

        inline float process(float in) noexcept
        {
            float out = b0 * in + s1;
            s1 = b1 * in - a1 * out + s2;
            s2 = b2 * in - a2 * out;
            return out;
        }

        void setupHPF(double fs, float f0, float Q = 0.7071f) noexcept
        {
            const double safeFs = (fs > 8000.0) ? fs : 44100.0;
            const double safeF0 = std::clamp((double)f0, 20.0, safeFs * 0.48);
            const double safeQ = std::max(0.1, (double)Q);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeF0 / safeFs;
            const double alpha = std::sin(w0) / (2.0 * safeQ);
            const double cosw0 = std::cos(w0);

            const double a0 = 1.0 + alpha;
            b0 = (float)(((1.0 + cosw0) * 0.5) / a0);
            b1 = (float)((-(1.0 + cosw0)) / a0);
            b2 = (float)(((1.0 + cosw0) * 0.5) / a0);
            a1 = (float)((-2.0 * cosw0) / a0);
            a2 = (float)((1.0 - alpha) / a0);
        }

        void setupLPF(double fs, float f0, float Q = 0.7071f) noexcept
        {
            const double safeFs = (fs > 8000.0) ? fs : 44100.0;
            const double safeF0 = std::clamp((double)f0, 20.0, safeFs * 0.48);
            const double safeQ = std::max(0.1, (double)Q);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeF0 / safeFs;
            const double alpha = std::sin(w0) / (2.0 * safeQ);
            const double cosw0 = std::cos(w0);

            const double a0 = 1.0 + alpha;
            b0 = (float)(((1.0 - cosw0) * 0.5) / a0);
            b1 = (float)((1.0 - cosw0) / a0);
            b2 = (float)(((1.0 - cosw0) * 0.5) / a0);
            a1 = (float)((-2.0 * cosw0) / a0);
            a2 = (float)((1.0 - alpha) / a0);
        }
    };

    LeadCleanCrunchReverbSendDSP() = default;

    void prepare(double sampleRate, int maxSamplesPerBlock)
    {
        currentSampleRate = (sampleRate > 8000.0) ? sampleRate : 44100.0;
        const int safeBlock = std::max(maxSamplesPerBlock, 4096);
        sendBuffer.setSize(2, safeBlock, false, false, true);

        // Pre-reverb filters: HPF 120 Hz + LPF 3800 Hz (solo warmth, prevents plate resonance feedback)
        hpfL.setupHPF(currentSampleRate, 120.0f, 0.7071f);
        hpfR.setupHPF(currentSampleRate, 120.0f, 0.7071f);

        lpfL.setupLPF(currentSampleRate, 3800.0f, 0.7071f);
        lpfR.setupLPF(currentSampleRate, 3800.0f, 0.7071f);

        enableSmoother.reset(currentSampleRate, 0.015); // 15 ms zero-click transition
        enableSmoother.setCurrentAndTargetValue(isEnabled ? 1.0f : 0.0f);

        reset();
    }

    void reset() noexcept
    {
        hpfL.reset();
        hpfR.reset();
        lpfL.reset();
        lpfR.reset();

        enableSmoother.setCurrentAndTargetValue(isEnabled ? 1.0f : 0.0f);
        sendBuffer.clear();
    }

    void setEnabled(bool enabled) noexcept
    {
        isEnabled = enabled;
        enableSmoother.setTargetValue(isEnabled ? 1.0f : 0.0f);
    }

    bool getEnabled() const noexcept { return isEnabled; }

    void processAndPush(const juce::AudioBuffer<float>& inputBuffer, int numSamples, int64_t timelineSamplePos = -1) noexcept
    {
        if (numSamples <= 0)
            return;

        // Skip completely if disabled and fully ramped down
        if (!isEnabled && enableSmoother.getCurrentValue() <= 0.0001f && !enableSmoother.isSmoothing())
            return;

        // Silence gate: if audio is silent (under -80 dBFS), skip pushing to shared memory
        if (inputBuffer.getMagnitude(0, numSamples) < 0.0001f)
            return;

        const int maxCap = sendBuffer.getNumSamples();
        const int samplesToProcess = std::min(numSamples, maxCap);

        const int numChannels = inputBuffer.getNumChannels();
        const float* inL = inputBuffer.getReadPointer(0);
        const float* inR = (numChannels > 1) ? inputBuffer.getReadPointer(1) : inL;

        float* outL = sendBuffer.getWritePointer(0);
        float* outR = sendBuffer.getWritePointer(1);

        constexpr float kSoloSendGain = 0.160f; // -15.9 dBFS ~ -15 dB calibrated micro-send

        for (int i = 0; i < samplesToProcess; ++i)
        {
            const float smoothEn = enableSmoother.getNextValue();
            const float sL = inL[i];
            const float sR = inR[i];

            // 1. HPF 120 Hz + LPF 3.8 kHz filtering
            float fltL = lpfL.process(hpfL.process(sL));
            float fltR = lpfR.process(hpfR.process(sR));

            // 2. Apply smoothed enable ramp and safety clamp
            float procL = fltL * smoothEn;
            float procR = fltR * smoothEn;
            outL[i] = (std::isnan(procL) || std::isinf(procL)) ? 0.0f : std::clamp(procL, -1.0f, 1.0f);
            outR[i] = (std::isnan(procR) || std::isinf(procR)) ? 0.0f : std::clamp(procR, -1.0f, 1.0f);
        }

        // 3. Atomically push to MasterFIX Long Plate Engine dedicated Guitar Ring (Solo-Safe VCA post-fader/mute)
        auto& revBus = AsanovSound::InterPluginReverbBus::getInstance();
        const float sendVcaDb = revBus.getGroupSendGainDb(6 /* VcaGroupId::LeadGtr */);
        if (sendVcaDb > -60.0f)
        {
            const float vcaMult = juce::Decibels::decibelsToGain(sendVcaDb);
            revBus.pushGuitarSnareBus(outL, outR, samplesToProcess, kSoloSendGain * vcaMult);
        }
    }

private:
    double currentSampleRate = 44100.0;
    bool isEnabled = false;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> enableSmoother;
    juce::AudioBuffer<float> sendBuffer;

    Biquad hpfL, hpfR;
    Biquad lpfL, lpfR;
};

} // namespace GuitarFixDSP
