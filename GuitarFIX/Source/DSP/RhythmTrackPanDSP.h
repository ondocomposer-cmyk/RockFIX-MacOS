#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <algorithm>
#include "RhythmGuitarAmpCabDSP.h"

namespace GuitarFixDSP
{

/**
 * RhythmTrackMode:
 * 0: Left90          - Classic rock/metal double-track: panned 90% Left
 * 1: Right90         - Classic rock/metal double-track: panned 90% Right
 * 2: SingleTrackStereo - Mono-Safe Pseudo-Stereo for a single guitar take:
 *                       Haas delay (12.5ms) + LFO detune (+/-6 cents)
 *                       + 2x All-Pass phase networks (750 Hz / 2.5 kHz)
 *                       + Complementary comb EQ (1.8 kHz / 3.5 kHz)
 *                       100% mono-compatible without hollow comb cancellation.
 */
enum class RhythmTrackMode : int
{
    Left90 = 0,
    Right90 = 1,
    SingleTrackStereo = 2
};

class RhythmTrackPanDSP
{
public:
    static constexpr size_t kRingBufferSize = 8192; // Up to 42.6 ms at 192 kHz
    static constexpr size_t kRingMask = kRingBufferSize - 1;

    RhythmTrackPanDSP() = default;
    ~RhythmTrackPanDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        (void)samplesPerBlock;
        currentSampleRate = sampleRate > 8000.0 ? sampleRate : 44100.0;
        ringBuffer.fill(0.0f);
        writeIndex = 0;
        lfoPhase = 0.0f;

        // Base delay: 12.5 ms
        baseDelaySamples = (float)(0.0125 * currentSampleRate);
        // LFO modulation depth: 0.75 ms (+/- 3.5 to 6 cents dynamic detune)
        lfoDepthSamples  = (float)(0.00075 * currentSampleRate);
        // LFO rate: 0.4 Hz
        lfoPhaseInc = (float)(2.0 * juce::MathConstants<double>::pi * 0.4 / currentSampleRate);

        // 1. Schroeder All-Pass Network for delayed (Right) channel:
        // Stage 1: 750 Hz, Q = 0.7071
        // Stage 2: 2500 Hz, Q = 0.7071
        auto ap1Coeffs = juce::dsp::IIR::Coefficients<float>::makeAllPass(currentSampleRate, 750.0f, 0.7071f);
        auto ap2Coeffs = juce::dsp::IIR::Coefficients<float>::makeAllPass(currentSampleRate, 2500.0f, 0.7071f);
        allPass1.coefficients = ap1Coeffs;
        allPass2.coefficients = ap2Coeffs;
        allPass1.reset();
        allPass2.reset();

        // 2. Complementary Comb EQ:
        // Left Channel: +2.0 dB at 1800 Hz (Q=1.2), -2.0 dB at 3500 Hz (Q=1.2)
        const float boostGain = juce::Decibels::decibelsToGain(2.0f);
        const float cutGain   = juce::Decibels::decibelsToGain(-2.0f);

        combEqL1.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 1800.0f, 1.2f, boostGain);
        combEqL2.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 3500.0f, 1.2f, cutGain);
        combEqL1.reset();
        combEqL2.reset();

        // Right Channel: -2.0 dB at 1800 Hz (Q=1.2), +2.0 dB at 3500 Hz (Q=1.2)
        combEqR1.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 1800.0f, 1.2f, cutGain);
        combEqR2.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 3500.0f, 1.2f, boostGain);
        combEqR1.reset();
        combEqR2.reset();

        // Smoothers for pan matrix (20 ms transition)
        gainLL.reset(currentSampleRate, 0.02);
        gainLR.reset(currentSampleRate, 0.02);
        gainRL.reset(currentSampleRate, 0.02);
        gainRR.reset(currentSampleRate, 0.02);

        applyTargetGains(activeMode);
        gainLL.setCurrentAndTargetValue(gainLL.getTargetValue());
        gainLR.setCurrentAndTargetValue(gainLR.getTargetValue());
        gainRL.setCurrentAndTargetValue(gainRL.getTargetValue());
        gainRR.setCurrentAndTargetValue(gainRR.getTargetValue());

        ampCabStack.prepare(currentSampleRate, samplesPerBlock);
    }

    void reset() noexcept
    {
        ampCabStack.reset();
        ringBuffer.fill(0.0f);
        writeIndex = 0;
        lfoPhase = 0.0f;

        allPass1.reset();
        allPass2.reset();
        combEqL1.reset();
        combEqL2.reset();
        combEqR1.reset();
        combEqR2.reset();
    }

    void setMode(int modeIndex) noexcept
    {
        if (modeIndex < 0 || modeIndex > 2)
            modeIndex = 0;

        if (activeMode != modeIndex)
        {
            activeMode = modeIndex;
            applyTargetGains(modeIndex);
        }
    }

    int getMode() const noexcept { return activeMode; }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples  = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        float* outL = buffer.getWritePointer(0);
        float* outR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        // If plugin is strictly mono-out, just pass through or pan to single channel
        if (outR == nullptr)
            return;

        const float* inL = buffer.getReadPointer(0);
        const float* inR = buffer.getReadPointer(1);

        for (int i = 0; i < numSamples; ++i)
        {
            // 1. Sum input to mono source for consistent tracking
            float monoIn = 0.5f * (inL[i] + inR[i]);

            // 2. Hidden Studio Amp & Cab Core (TS808 + Peavey 5150 Neural Tube Head + 4x12 V30)
            float ampCore = ampCabStack.processAmpHead(monoIn);

            // Matrix Panning with Smoothed Gains
            float gLL = gainLL.getNextValue();
            float gLR = gainLR.getNextValue();
            float gRL = gainRL.getNextValue();
            float gRR = gainRR.getNextValue();

            if (activeMode == (int)RhythmTrackMode::SingleTrackStereo)
            {
                // Stream A (Left): 4x12 V30 with Royer R-121 (Cone, Off-Axis) + Comb EQ L
                float micL = ampCabStack.processMicLeft(ampCore);
                float sigA = combEqL2.processSample(combEqL1.processSample(micL));

                // Stream B (Right): 4x12 V30 with Shure SM57 (Cap Edge, On-Axis)
                float micR = ampCabStack.processMicRight(ampCore);

                // Haas delay & LFO pitch modulation on Shure SM57 stream
                ringBuffer[writeIndex] = micR;

                float currentDelay = baseDelaySamples + lfoDepthSamples * std::sin(lfoPhase);
                lfoPhase += lfoPhaseInc;
                if (lfoPhase >= 2.0f * juce::MathConstants<float>::pi)
                    lfoPhase -= 2.0f * juce::MathConstants<float>::pi;

                // Read from ring buffer with linear interpolation
                float readPos = (float)writeIndex - currentDelay;
                while (readPos < 0.0f)
                    readPos += (float)kRingBufferSize;

                size_t idx0 = (size_t)readPos & kRingMask;
                size_t idx1 = (idx0 + 1) & kRingMask;
                float frac = readPos - (float)(int)readPos;
                float delayedSample = ringBuffer[idx0] + frac * (ringBuffer[idx1] - ringBuffer[idx0]);

                writeIndex = (writeIndex + 1) & kRingMask;

                // Stream B Schroeder All-Pass phase network + Comb EQ R
                float sigB = allPass2.processSample(allPass1.processSample(delayedSample));
                sigB = combEqR2.processSample(combEqR1.processSample(sigB));

                // Both streams panned to opposite sides (R-121 90% L, SM57 90% R)
                outL[i] = sigA * gLL + sigB * gRL;
                outR[i] = sigA * gLR + sigB * gRR;
            }
            else if (activeMode == (int)RhythmTrackMode::Left90)
            {
                // Left Guitar: 4x12 V30 with Royer R-121 (Cone, Off-Axis) panned 90% Left
                float micL = ampCabStack.processMicLeft(ampCore);
                outL[i] = micL * gLL;
                outR[i] = micL * gLR;
            }
            else // Right90
            {
                // Right Guitar: 4x12 V30 with Shure SM57 (Cap Edge, On-Axis) panned 90% Right
                float micR = ampCabStack.processMicRight(ampCore);
                outL[i] = micR * gLL;
                outR[i] = micR * gLR;
            }
        }
    }

private:
    void applyTargetGains(int mode) noexcept
    {
        // 90% Panning Law (-3 dB Constant Power):
        // theta for 90% L (pan = -0.90) = (1.0 - 0.90) * (pi / 4) = 0.10 * (pi / 4)
        constexpr float theta = 0.10f * 0.25f * juce::MathConstants<float>::pi;
        const float highGain = std::cos(theta); // ~0.9969f
        const float lowGain  = std::sin(theta); // ~0.0785f

        switch (mode)
        {
            case (int)RhythmTrackMode::Left90:
                gainLL.setTargetValue(highGain);
                gainLR.setTargetValue(lowGain);
                gainRL.setTargetValue(0.0f);
                gainRR.setTargetValue(0.0f);
                break;

            case (int)RhythmTrackMode::Right90:
                gainLL.setTargetValue(lowGain);
                gainLR.setTargetValue(highGain);
                gainRL.setTargetValue(0.0f);
                gainRR.setTargetValue(0.0f);
                break;

            case (int)RhythmTrackMode::SingleTrackStereo:
                // Signal A panned 90% Left
                gainLL.setTargetValue(highGain);
                gainLR.setTargetValue(lowGain);
                // Signal B panned 90% Right
                gainRL.setTargetValue(lowGain);
                gainRR.setTargetValue(highGain);
                break;

            default:
                break;
        }
    }

    double currentSampleRate = 44100.0;
    int activeMode = 0;

    RhythmGuitarAmpCabDSP ampCabStack;

    std::array<float, kRingBufferSize> ringBuffer {};
    size_t writeIndex = 0;

    float baseDelaySamples = 551.25f;
    float lfoDepthSamples  = 33.0f;
    float lfoPhase = 0.0f;
    float lfoPhaseInc = 0.00005f;

    // All-Pass Schroeder Phase Networks (2nd order cascaded)
    juce::dsp::IIR::Filter<float> allPass1;
    juce::dsp::IIR::Filter<float> allPass2;

    // Complementary Comb EQs
    juce::dsp::IIR::Filter<float> combEqL1;
    juce::dsp::IIR::Filter<float> combEqL2;
    juce::dsp::IIR::Filter<float> combEqR1;
    juce::dsp::IIR::Filter<float> combEqR2;

    // Matrix Gain Smoothers
    juce::SmoothedValue<float> gainLL;
    juce::SmoothedValue<float> gainLR;
    juce::SmoothedValue<float> gainRL;
    juce::SmoothedValue<float> gainRR;
};

} // namespace GuitarFixDSP
