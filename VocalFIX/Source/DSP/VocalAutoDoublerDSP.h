#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <algorithm>
#include <vector>
#include "../Common/InterPluginReverbBus.h"

namespace AsanovSound
{

/**
 * 1st-order All-Pass Filter for phase decorrelation.
 * Magnitude is unity (1.0) at all frequencies, phase shifts from 0 to -180 deg.
 */
struct AllPassFilter1st
{
    float a { 0.0f };
    float x1 { 0.0f };
    float y1 { 0.0f };

    void setFrequency(double sampleRate, float freqHz)
    {
        if (sampleRate <= 0.0)
            sampleRate = 44100.0;
        freqHz = std::clamp(freqHz, 20.0f, (float)(sampleRate * 0.48));
        float tanVal = std::tan(juce::MathConstants<float>::pi * freqHz / (float)sampleRate);
        a = (tanVal - 1.0f) / (tanVal + 1.0f);
    }

    void reset()
    {
        x1 = 0.0f;
        y1 = 0.0f;
    }

    inline float processSample(float in) noexcept
    {
        float out = a * in + x1 - a * y1;
        x1 = in;
        y1 = out;
        return out;
    }
};

/**
 * VocalAutoDoublerDSP:
 * Zero-UI Hardcoded Mono-Compatible Micro-Doubler for VocalFIX.
 *
 * Position in DSP Chain:
 *   [Input + Trim] -> [START: Low Cut] -> [HIDDEN AUTO-DOUBLER] -> [EQ] -> [DYNAMICS] -> [SPACE/DELAY] -> [OUTPUT]
 *
 * Features:
 * 1. Dry Center Core (100% phase integrity for crisp diction & consonants).
 * 2. Side Band-Limit Isolation: HPF 280 Hz (18 dB/oct) + LPF 7.5 kHz (12 dB/oct).
 * 3. Asymmetric Modulated Side Voices:
 *    - Left: 14.0 - 18.0 ms dynamic delay (LFO 0.30 Hz, ~ -7 cents), APF 320 Hz & 1.9 kHz.
 *    - Right: 19.0 - 24.0 ms dynamic delay (LFO 0.30 Hz inv 180 deg, ~ +7 cents), APF 480 Hz & 2.7 kHz.
 * 4. Consonant Transient Ducking:
 *    - HF Sidechain Detector (HPF 3.5 kHz, Atk 2 ms, Rel 25 ms) ducks send by -4.0 dB on consonants (P, T, K, S).
 * 5. Mode Matrix:
 *    - Mode 0 (Aggressive): Bypass (0.0f wet, 0% CPU skip, strict mono-center).
 *    - Mode 1 (Melodic): Active (-16.5 dB wet = 0.1496f, 45% L/R width).
 *    - Mode 2 (Backing): Active (-6.0 dB wet = 0.5012f, 70% L/R width, center dipped -1.5 dB).
 *      If Center selected: Active (-14.0 dB wet = 0.1995f, 25% L/R width).
 *    - Smoothed transition (30 ms ramp) via juce::SmoothedValue<float>.
 * 6. Mono-In -> Stereo-Out support with Zero Heap Allocations in RT audio thread.
 */
class VocalAutoDoublerDSP
{
public:
    VocalAutoDoublerDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

        // Ring buffer for up to 100 ms of delay
        int maxDelaySamples = (int)(currentSampleRate * 0.100);
        ringBufferSize = std::max(2048, maxDelaySamples + 128);
        ringBuffer.assign(ringBufferSize, 0.0f);
        writeIndex = 0;

        // Band-limit filters for side branch: HPF 280 Hz (18 dB/oct) + LPF 7.5 kHz (12 dB/oct)
        sideHpf2nd.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 280.0f, 0.7071f);
        sideHpf1st.coefficients = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(currentSampleRate, 280.0f);
        sideLpf2nd.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 7500.0f, 0.7071f);

        // Consonant transient analysis filter: HPF 3.5 kHz
        consonantHpf.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 3500.0f, 0.7071f);

        // Envelope coefficients: Atk 2 ms, Rel 25 ms
        duckAlphaAtk = std::exp(-1.0f / (float)(currentSampleRate * 0.002));
        duckAlphaRel = std::exp(-1.0f / (float)(currentSampleRate * 0.025));

        // Decorrelation All-Pass Filters
        apfLeft1.setFrequency(currentSampleRate, 320.0f);
        apfLeft2.setFrequency(currentSampleRate, 1900.0f);
        apfRight1.setFrequency(currentSampleRate, 480.0f);
        apfRight2.setFrequency(currentSampleRate, 2700.0f);

        // LFO Phase increment (0.30 Hz)
        lfoPhaseInc = (float)(2.0 * juce::MathConstants<double>::pi * 0.30 / currentSampleRate);
        lfoPhase = 0.0f;

        // Smoothed values with 30 ms ramp
        wetGainSmoothed.reset(currentSampleRate, 0.03);
        widthSmoothed.reset(currentSampleRate, 0.03);
        centerGainSmoothed.reset(currentSampleRate, 0.03);

        masterScaleSmoothed.reset(currentSampleRate, 0.025);
        masterScaleSmoothed.setCurrentAndTargetValue(1.0f);

        updateModeTargets(currentMode, currentSpread);
        wetGainSmoothed.setCurrentAndTargetValue(targetWetGain);
        widthSmoothed.setCurrentAndTargetValue(targetWidth);
        centerGainSmoothed.setCurrentAndTargetValue(targetCenterGain);

        reset();
    }

    void reset()
    {
        std::fill(ringBuffer.begin(), ringBuffer.end(), 0.0f);
        writeIndex = 0;
        lfoPhase = 0.0f;
        consonantEnv = 0.0f;
        masterScaleSmoothed.setCurrentAndTargetValue(1.0f);

        sideHpf2nd.reset();
        sideHpf1st.reset();
        sideLpf2nd.reset();
        consonantHpf.reset();

        apfLeft1.reset();
        apfLeft2.reset();
        apfRight1.reset();
        apfRight2.reset();
    }

    void setMode(int modeIndex, bool backingSpread = true)
    {
        if (modeIndex != currentMode || backingSpread != currentSpread)
        {
            currentMode = modeIndex;
            currentSpread = backingSpread;
            updateModeTargets(currentMode, currentSpread);
        }
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();

        if (numSamples == 0 || numChannels == 0)
            return;

        // Query MasterFIX Space Status & Blend Scale
        auto& reverbHub = InterPluginReverbBus::getInstance();
        const bool masterActive = reverbHub.hasActiveMasterReverb();
        const bool masterReverbOn = reverbHub.isMasterReverbEnabled();
        const float targetMasterScale = (masterActive && !masterReverbOn) ? 0.0f : reverbHub.getMasterSpaceScale();
        masterScaleSmoothed.setTargetValue(targetMasterScale);

        // Check if doubler is completely bypassed (Mode 0: 0% CPU skip, or Master Space is OFF)
        const bool isBypassed = ((currentMode == 0 &&
                                 wetGainSmoothed.getCurrentValue() < 0.0001f &&
                                 wetGainSmoothed.getTargetValue() < 0.0001f) ||
                                (masterScaleSmoothed.getCurrentValue() < 0.0001f &&
                                 masterScaleSmoothed.getTargetValue() < 0.0001f));
        if (isBypassed)
        {
            // Aggressive Mode / Space OFF: Keep strict mono center
            if (numChannels >= 2)
            {
                // Ensure mono consistency if mono-in was provided
                const float* l = buffer.getReadPointer(0);
                const float* r = buffer.getReadPointer(1);
                float* outL = buffer.getWritePointer(0);
                float* outR = buffer.getWritePointer(1);
                for (int i = 0; i < numSamples; ++i)
                {
                    float center = 0.5f * (l[i] + r[i]);
                    outL[i] = center;
                    outR[i] = center;
                }
            }
            return;
        }

        const float* inL = buffer.getReadPointer(0);
        const float* inR = (numChannels > 1) ? buffer.getReadPointer(1) : inL;

        float* outL = buffer.getWritePointer(0);
        float* outR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        const float duckFactor = 0.631f; // -4.0 dB ducking on sharp consonants

        for (int i = 0; i < numSamples; ++i)
        {
            float sL = inL[i];
            float sR = inR[i];
            float dryCenter = 0.5f * (sL + sR);

            // 1. Consonant Transient Detection (HPF 3.5 kHz sidechain)
            float hf = consonantHpf.processSample(dryCenter);
            float hfMag = std::abs(hf);
            if (hfMag > consonantEnv)
                consonantEnv = duckAlphaAtk * consonantEnv + (1.0f - duckAlphaAtk) * hfMag;
            else
                consonantEnv = duckAlphaRel * consonantEnv + (1.0f - duckAlphaRel) * hfMag;

            // Ducking gain: when consonant energy rises above 0.04f, duck up to -4.0 dB (0.631f)
            float duckGain = 1.0f;
            const float thresh = 0.04f;
            if (consonantEnv > thresh)
            {
                float excess = std::clamp((consonantEnv - thresh) * 8.0f, 0.0f, 1.0f);
                duckGain = 1.0f - excess * (1.0f - duckFactor);
            }

            // 2. Side Band-Limit Isolation (HPF 280 Hz 18 dB/oct + LPF 7.5 kHz 12 dB/oct)
            float sideFiltered = sideHpf1st.processSample(sideHpf2nd.processSample(dryCenter));
            sideFiltered = sideLpf2nd.processSample(sideFiltered);

            // 3. Write send to ring buffer with consonant transient ducking
            ringBuffer[writeIndex] = sideFiltered * duckGain;

            // 4. LFO and Modulated Delay Lines
            // Left Voice: 14.0 - 18.0 ms (Center 16.0 ms, Excursion 2.0 ms) -> ~ -7 cents Doppler shift
            float lfoSin = std::sin(lfoPhase);
            float delayMsL = 16.0f + 2.0f * lfoSin;
            float delaySamplesL = (delayMsL * 0.001f) * (float)currentSampleRate;

            // Right Voice: 19.0 - 24.0 ms (Center 21.5 ms, Excursion 2.5 ms, phase shifted 180 deg) -> ~ +7 cents
            float delayMsR = 21.5f - 2.5f * lfoSin;
            float delaySamplesR = (delayMsR * 0.001f) * (float)currentSampleRate;

            // Advance LFO phase
            lfoPhase += lfoPhaseInc;
            if (lfoPhase >= 2.0f * juce::MathConstants<float>::pi)
                lfoPhase -= 2.0f * juce::MathConstants<float>::pi;

            // Read with linear interpolation
            float voiceL_raw = readInterpolated(delaySamplesL);
            float voiceR_raw = readInterpolated(delaySamplesR);

            // Advance write index
            writeIndex = (writeIndex + 1) % ringBufferSize;

            // 5. Phase Decorrelation (Cascaded 1st-order All-Pass Filters)
            // Left: 320 Hz and 1.9 kHz
            float voiceL = apfLeft2.processSample(apfLeft1.processSample(voiceL_raw));
            // Right: 480 Hz and 2.7 kHz
            float voiceR = apfRight2.processSample(apfRight1.processSample(voiceR_raw));

            // 6. Stereo Width & Panning
            float curWet = wetGainSmoothed.getNextValue();
            float curWidth = widthSmoothed.getNextValue();
            float curCenter = centerGainSmoothed.getNextValue();
            float mScale = masterScaleSmoothed.getNextValue();

            float effWet = curWet * std::min(mScale, 2.0f);
            float effWidth = curWidth * std::min(mScale, 1.0f);
            float effCenter = (mScale < 0.001f) ? 1.0f : (curCenter + (1.0f - curCenter) * (1.0f - std::min(mScale, 1.0f)));

            // Panning coefficients based on width
            float pL_L = 0.5f + 0.5f * effWidth;
            float pL_R = 0.5f - 0.5f * effWidth;
            float pR_L = 0.5f - 0.5f * effWidth;
            float pR_R = 0.5f + 0.5f * effWidth;

            float sideL = voiceL * pL_L + voiceR * pR_L;
            float sideR = voiceL * pL_R + voiceR * pR_R;

            // 7. Combine Dry Center Core + Wet Decorrelated Sides
            float finalL = dryCenter * effCenter + sideL * effWet;
            float finalR = dryCenter * effCenter + sideR * effWet;

            if (outR != nullptr)
            {
                outL[i] = finalL;
                outR[i] = finalR;
            }
            else
            {
                // Mono output fold-down (comb-free thanks to decorrelated allpass + band-limiting)
                outL[i] = 0.5f * (finalL + finalR);
            }
        }
    }

private:
    inline float readInterpolated(float delaySamples) const noexcept
    {
        float readPos = (float)writeIndex - delaySamples;
        while (readPos < 0.0f)
            readPos += (float)ringBufferSize;

        int i0 = (int)readPos;
        int i1 = (i0 + 1) % ringBufferSize;
        float frac = readPos - (float)i0;

        return ringBuffer[i0] + frac * (ringBuffer[i1] - ringBuffer[i0]);
    }

    void updateModeTargets(int mode, bool spread)
    {
        if (mode == 0) // AGGRESSIVE (Bypass, 0% CPU skip, strict mono-center)
        {
            targetWetGain = 0.0f;
            targetWidth = 0.0f;
            targetCenterGain = 1.0f;
        }
        else if (mode == 1) // MELODIC (Active Micro-Halo: -21.0 dB, 45% L/R)
        {
            targetWetGain = 0.0891f;   // -21.0 dB
            targetWidth = 0.45f;      // 45% L / 45% R
            targetCenterGain = 1.0f;   // Pure center integrity
        }
        else // BACKING / HARMONY (Active Wide Spread: -6.0 dB, 70% L/R)
        {
            if (spread)
            {
                targetWetGain = 0.5012f;   // -6.0 dB
                targetWidth = 0.70f;      // 70% L / 70% R
                targetCenterGain = 0.8414f; // -1.5 dB center dip to clear space for lead vocal
            }
            else
            {
                // Compact Center Mode
                targetWetGain = 0.1995f;   // -14.0 dB
                targetWidth = 0.25f;      // 25% L / 25% R
                targetCenterGain = 1.0f;
            }
        }

        wetGainSmoothed.setTargetValue(targetWetGain);
        widthSmoothed.setTargetValue(targetWidth);
        centerGainSmoothed.setTargetValue(targetCenterGain);
    }

    double currentSampleRate { 44100.0 };
    int currentMode { 0 };
    bool currentSpread { true };

    float targetWetGain { 0.0f };
    float targetWidth { 0.0f };
    float targetCenterGain { 1.0f };

    juce::SmoothedValue<float> wetGainSmoothed;
    juce::SmoothedValue<float> widthSmoothed;
    juce::SmoothedValue<float> centerGainSmoothed;
    juce::SmoothedValue<float> masterScaleSmoothed;

    // Ring buffer
    std::vector<float> ringBuffer;
    int ringBufferSize { 4096 };
    int writeIndex { 0 };

    // LFO
    float lfoPhase { 0.0f };
    float lfoPhaseInc { 0.0f };

    // Consonant detector
    juce::dsp::IIR::Filter<float> consonantHpf;
    float consonantEnv { 0.0f };
    float duckAlphaAtk { 0.0f };
    float duckAlphaRel { 0.0f };

    // Side Band-Limit Filters
    juce::dsp::IIR::Filter<float> sideHpf2nd;
    juce::dsp::IIR::Filter<float> sideHpf1st;
    juce::dsp::IIR::Filter<float> sideLpf2nd;

    // All-Pass Decorrelators
    AllPassFilter1st apfLeft1;
    AllPassFilter1st apfLeft2;
    AllPassFilter1st apfRight1;
    AllPassFilter1st apfRight2;
};

} // namespace AsanovSound
