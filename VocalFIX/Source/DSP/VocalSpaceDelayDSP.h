#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <algorithm>
#include "InterPluginVocalBus.h"
#include "../Common/InterPluginReverbBus.h"

namespace AsanovSound
{

/**
 * VocalSpaceDelayDSP:
 * Zero-UI Spatial DSP architecture:
 * 1. Automatic Delay Engine:
 *    - Mode 0 [AGGRESSIVE]: Slapback Delay (180 ms L / 220 ms R), HPF 350 Hz, LPF 6.0 kHz, Wet -18 dB, Auto-Duck -4 dB
 *    - Mode 1 [MELODIC]: BPM-Sync Ping-Pong Delay (1/8 L, 1/4 R), HPF 350 Hz, LPF 6.0 kHz, Wet -14 dB, Auto-Duck -3 dB
 *    - Mode 2 [BACKING]: Delay completely bypassed (0% CPU)
 * 2. Inter-Plugin Vocal Reverb Send to MasterFIX Long Plate Engine:
 *    - Melodic: 0.25f (-12.0 dB)
 *    - Aggressive: 0.08f (-22.0 dB)
 *    - Backing: 0.40f (-8.0 dB)
 *    - Internal sidechain ducking (-3.0 dB) during active singing phrases
 * 3. Inter-Plugin Broadcast:
 *    - Pushes vocal metrics to InterPluginVocalBus for guitar sidechain ducking
 */
class VocalSpaceDelayDSP
{
public:
    VocalSpaceDelayDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate > 8000.0 ? sampleRate : 44100.0;

        // Allocate delay line: 2.5 seconds max (covers down to 48 BPM quarter notes)
        maxDelaySamples = static_cast<int>(currentSampleRate * 2.5);
        delayBuffer.setSize(2, maxDelaySamples);
        delayBuffer.clear();
        delayWritePos = 0;

        // Abbey Road loop filter in feedback: HPF 350 Hz, LPF 6.0 kHz
        auto fbHpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 350.0f, 0.7071f);
        auto fbLpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 6000.0f, 0.7071f);
        for (int ch = 0; ch < 2; ++ch)
        {
            fbHpf[ch].coefficients = fbHpfCoeffs;
            fbLpf[ch].coefficients = fbLpfCoeffs;
            fbHpf[ch].reset();
            fbLpf[ch].reset();
        }

        tempWetBuffer.setSize(2, samplesPerBlock);

        // Master space blend scale smoothing (25 ms)
        smoothedMasterScale.reset(currentSampleRate, 0.025);
        smoothedMasterScale.setCurrentAndTargetValue(1.0f);

        // Space Duck detector coefficients: Atk 10 ms, Rel 250 ms
        duckAlphaAtk = std::exp(-1.0f / (float)(currentSampleRate * 0.010));
        duckAlphaRel = std::exp(-1.0f / (float)(currentSampleRate * 0.250));

        reset();
    }

    void reset()
    {
        delayBuffer.clear();
        delayWritePos = 0;
        for (int ch = 0; ch < 2; ++ch)
        {
            fbHpf[ch].reset();
            fbLpf[ch].reset();
        }
        duckEnvelope = 0.0f;
        smoothedMasterScale.setCurrentAndTargetValue(1.0f);
    }

    void setMode(int mode) noexcept
    {
        currentMode = mode;
    }

    // Backwards-compatible overload
    void setParameters(int mode, float /*delayMix*/ = 0.0f, float /*reverbMix*/ = 0.0f, float /*spaceDuckAmount*/ = 0.0f) noexcept
    {
        setMode(mode);
    }

    void process(juce::AudioBuffer<float>& buffer, double bpm = 120.0)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();

        if (numSamples == 0 || numChannels == 0)
            return;

        const float* inL = buffer.getReadPointer(0);
        const float* inR = buffer.getReadPointer(numChannels > 1 ? 1 : 0);

        // -------------------------------------------------------------
        // 1. Envelope Tracking for Sidechain Ducking
        // -------------------------------------------------------------
        for (int i = 0; i < numSamples; ++i)
        {
            float drySamp = std::max(std::abs(inL[i]), std::abs(inR[i]));
            if (drySamp > duckEnvelope)
                duckEnvelope = duckAlphaAtk * duckEnvelope + (1.0f - duckAlphaAtk) * drySamp;
            else
                duckEnvelope = duckAlphaRel * duckEnvelope + (1.0f - duckAlphaRel) * drySamp;
        }

        // -------------------------------------------------------------
        // Query MasterFIX Space Status & Blend Scale
        // -------------------------------------------------------------
        auto& reverbHub = InterPluginReverbBus::getInstance();
        const bool masterActive = reverbHub.hasActiveMasterReverb();
        const bool masterReverbOn = reverbHub.isMasterReverbEnabled();
        const float targetMasterScale = (masterActive && !masterReverbOn) ? 0.0f : reverbHub.getMasterSpaceScale();
        smoothedMasterScale.setTargetValue(targetMasterScale);

        // -------------------------------------------------------------
        // 2. Inter-Plugin Reverb Send to MasterFIX Long Plate Engine
        // -------------------------------------------------------------
        // Base send coefficients per vocal mode:
        // Melodic: 0.25f (-12.0 dB)
        // Aggressive: 0.08f (-22.0 dB)
        // Backing: 0.40f (-8.0 dB)
        float baseReverbSend = 0.25f;
        if (currentMode == 0)
            baseReverbSend = 0.08f;
        else if (currentMode == 2)
            baseReverbSend = 0.40f;

        // Internal sidechain ducking of reverb send: -3.0 dB (0.7079f) during active singing
        const float duckThresh = 0.0316f; // -30 dBFS
        float sendDuckFactor = 1.0f;
        if (duckEnvelope > duckThresh)
        {
            float normDuck = std::clamp((duckEnvelope - duckThresh) / 0.10f, 0.0f, 1.0f);
            sendDuckFactor = 1.0f - normDuck * (1.0f - 0.7079f); // Smooth drop to 0.7079 (-3 dB)
        }
        float finalReverbSend = baseReverbSend * sendDuckFactor;

        // Push send to MasterFIX shared memory bus (pre-delay, post-dynamics)
        // Send fixed nominal proportion into MasterFIX Long Plate (MasterFIX wetGainSmoothed handles global Space Amount
        // uniformly across Drums, Guitars and Vocals without double attenuation), respecting Solo-Safe VCA trim/mute.
        if (!masterActive || masterReverbOn)
        {
            const int vcaGroupIdx = (currentMode == 2) ? 9 /* BackVoc */ : 8 /* LeadVoc */;
            const float vcaSendDb = reverbHub.getGroupSendGainDb(vcaGroupIdx);
            if (vcaSendDb > -60.0f)
            {
                const float vcaMult = juce::Decibels::decibelsToGain(vcaSendDb);
                reverbHub.pushVocalReverbBus(inL, inR, numSamples, finalReverbSend * vcaMult);
            }
        }

        // -------------------------------------------------------------
        // 3. Local Vocal Delay Engine (Zero-UI)
        // -------------------------------------------------------------
        // Backing mode: Delay is completely bypassed (0% CPU)
        // Or if master reverb space is disabled: Delay is completely bypassed (0% CPU)
        const bool isSpaceBypassed = (smoothedMasterScale.getCurrentValue() < 0.0001f &&
                                      smoothedMasterScale.getTargetValue() < 0.0001f);
        if (currentMode == 2 || isSpaceBypassed)
        {
            if (isSpaceBypassed)
                delayBuffer.clear();
            return;
        }

        if (tempWetBuffer.getNumSamples() < numSamples)
            tempWetBuffer.setSize(2, numSamples, false, false, true);

        tempWetBuffer.clear();
        float* wetL = tempWetBuffer.getWritePointer(0);
        float* wetR = tempWetBuffer.getWritePointer(numChannels > 1 ? 1 : 0);

        int delaySamplesL = 0;
        int delaySamplesR = 0;
        float wetMix = 0.0f;
        float feedback = 0.0f;
        float minDuckGain = 1.0f;

        if (currentMode == 0) // AGGRESSIVE: Slapback Delay 180 ms L / 220 ms R, -18 dB wet, -4 dB duck
        {
            delaySamplesL = static_cast<int>(currentSampleRate * 0.180);
            delaySamplesR = static_cast<int>(currentSampleRate * 0.220);
            wetMix = 0.1259f; // -18.0 dB
            feedback = 0.22f; // Short controlled slap
            minDuckGain = 0.6310f; // -4.0 dB ducking during scream
        }
        else // MELODIC: BPM-Sync Ping-Pong Delay (1/8 L, 1/4 R), -14 dB wet, -3 dB duck
        {
            double safeBpm = (bpm > 30.0 && bpm < 360.0) ? bpm : 120.0;
            double secPerBeat = 60.0 / safeBpm;
            delaySamplesL = static_cast<int>(currentSampleRate * (secPerBeat * 0.50)); // 1/8 note
            delaySamplesR = static_cast<int>(currentSampleRate * secPerBeat);          // 1/4 note
            wetMix = 0.1995f; // -14.0 dB
            feedback = 0.32f; // ~3-4 musical repeats
            minDuckGain = 0.7079f; // -3.0 dB ducking during singing
        }

        delaySamplesL = std::clamp(delaySamplesL, 1, maxDelaySamples - 1);
        delaySamplesR = std::clamp(delaySamplesR, 1, maxDelaySamples - 1);

        for (int i = 0; i < numSamples; ++i)
        {
            float drySampL = inL[i];
            float drySampR = inR[i];

            int readPosL = delayWritePos - delaySamplesL;
            if (readPosL < 0) readPosL += maxDelaySamples;

            int readPosR = delayWritePos - delaySamplesR;
            if (readPosR < 0) readPosR += maxDelaySamples;

            float tapL = delayBuffer.getSample(0, readPosL);
            float tapR = delayBuffer.getSample(1, readPosR);

            wetL[i] = tapL;
            wetR[i] = tapR;

            // Ping-pong cross feedback with Abbey Road filter
            float nextInL = drySampL + tapR * feedback;
            float nextInR = drySampR + tapL * feedback;

            nextInL = fbLpf[0].processSample(fbHpf[0].processSample(nextInL));
            nextInR = fbLpf[1].processSample(fbHpf[1].processSample(nextInR));

            // Soft saturation in feedback loop
            nextInL = std::clamp(nextInL, -1.2f, 1.2f);
            nextInR = std::clamp(nextInR, -1.2f, 1.2f);

            delayBuffer.setSample(0, delayWritePos, nextInL);
            delayBuffer.setSample(1, delayWritePos, nextInR);

            delayWritePos = (delayWritePos + 1) % maxDelaySamples;
        }

        // Delay duck gain calculation
        float delayDuckGain = 1.0f;
        if (duckEnvelope > duckThresh)
        {
            float normDuck = std::clamp((duckEnvelope - duckThresh) / 0.10f, 0.0f, 1.0f);
            delayDuckGain = 1.0f - normDuck * (1.0f - minDuckGain);
        }

        // Sum ducked wet delay into buffer scaled by Master Space Amount
        float effWet = wetMix * delayDuckGain;
        float* outL = buffer.getWritePointer(0);
        float* outR = buffer.getWritePointer(numChannels > 1 ? 1 : 0);

        for (int i = 0; i < numSamples; ++i)
        {
            const float s = smoothedMasterScale.getNextValue();
            const float currentEffWet = effWet * s;
            outL[i] += wetL[i] * currentEffWet;
            if (numChannels > 1)
                outR[i] += wetR[i] * currentEffWet;
        }
    }

private:
    double currentSampleRate { 44100.0 };
    int currentMode { 0 };

    juce::AudioBuffer<float> delayBuffer;
    int maxDelaySamples { 110250 };
    int delayWritePos { 0 };

    juce::dsp::IIR::Filter<float> fbHpf[2];
    juce::dsp::IIR::Filter<float> fbLpf[2];

    juce::AudioBuffer<float> tempWetBuffer;

    juce::SmoothedValue<float> smoothedMasterScale;

    float duckAlphaAtk { 0.0f };
    float duckAlphaRel { 0.0f };
    float duckEnvelope { 0.0f };
};

} // namespace AsanovSound
