#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * LeadDistSpaceDSP: High-Fidelity Solo Space Processor.
 *
 * 1. Ping-Pong Delay:
 *    - 1/8 note Left, 1/4 note Right DAW tempo synchronized (or fallback BPM).
 *    - Feedback path filters: 200 Hz HPF (de-mud) + 5.0 kHz LPF (analog warmth).
 *    - Fixed 30% feedback (3-4 lush repeats).
 *    - Fader 0..100% (default 30%).
 *
 * 2. Ambient Studio Plate / Hall Reverb:
 *    - 25 ms Pre-Delay.
 *    - Lush high-density diffusion.
 *    - Fader 0..100% (default 15%).
 *
 * 3. AUTO-DUCK FX (Default ON):
 *    - Dynamic sidechain ducking of both delay and reverb tails by -4.0 dB
 *      during active guitar playing.
 *    - When the soloist stops or pauses, the space blooms smoothly into the mix!
 */
class LeadDistSpaceDSP
{
public:
    struct BiquadCoeffs
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;

        static BiquadCoeffs makeHPF(double fs, float f0, float Q = 0.7071f)
        {
            BiquadCoeffs c;
            const double safeF0 = std::clamp((double)f0, 20.0, fs * 0.49);
            const double safeQ = std::max(0.1, (double)Q);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeF0 / fs;
            const double alpha = std::sin(w0) / (2.0 * safeQ);
            const double cosw0 = std::cos(w0);

            const double a0 = 1.0 + alpha;
            c.b0 = (float)(((1.0 + cosw0) * 0.5) / a0);
            c.b1 = (float)((-(1.0 + cosw0)) / a0);
            c.b2 = (float)(((1.0 + cosw0) * 0.5) / a0);
            c.a1 = (float)((-2.0 * cosw0) / a0);
            c.a2 = (float)((1.0 - alpha) / a0);
            return c;
        }

        static BiquadCoeffs makeLPF(double fs, float f0, float Q = 0.7071f)
        {
            BiquadCoeffs c;
            const double safeF0 = std::clamp((double)f0, 20.0, fs * 0.49);
            const double safeQ = std::max(0.1, (double)Q);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeF0 / fs;
            const double alpha = std::sin(w0) / (2.0 * safeQ);
            const double cosw0 = std::cos(w0);

            const double a0 = 1.0 + alpha;
            c.b0 = (float)(((1.0 - cosw0) * 0.5) / a0);
            c.b1 = (float)((1.0 - cosw0) / a0);
            c.b2 = (float)(((1.0 - cosw0) * 0.5) / a0);
            c.a1 = (float)((-2.0 * cosw0) / a0);
            c.a2 = (float)((1.0 - alpha) / a0);
            return c;
        }
    };

    struct FilterState
    {
        float s1 = 0.0f, s2 = 0.0f;
        void reset() { s1 = 0.0f; s2 = 0.0f; }

        inline float process(const BiquadCoeffs& c, float x) noexcept
        {
            const float y = c.b0 * x + s1;
            s1 = c.b1 * x - c.a1 * y + s2;
            s2 = c.b2 * x - c.a2 * y;
            return y;
        }
    };

    LeadDistSpaceDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = (sampleRate > 8000.0) ? sampleRate : 44100.0;

        // Allocate Delay buffer (max 2.5 seconds)
        maxDelaySamples = static_cast<int>(currentSampleRate * 2.5);
        delayBufferL.assign((size_t)maxDelaySamples, 0.0f);
        delayBufferR.assign((size_t)maxDelaySamples, 0.0f);
        delayWriteIdx = 0;

        // Allocate Reverb Pre-delay (50 ms capacity, using 25 ms)
        preDelaySamples = static_cast<int>(currentSampleRate * 0.025);
        int maxPreDelayCap = static_cast<int>(currentSampleRate * 0.050) + 16;
        preDelayBufferL.assign((size_t)maxPreDelayCap, 0.0f);
        preDelayBufferR.assign((size_t)maxPreDelayCap, 0.0f);
        preDelayWriteIdx = 0;

        // Setup JUCE Reverb
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = currentSampleRate;
        spec.maximumBlockSize = (juce::uint32)samplesPerBlock;
        spec.numChannels = 2;
        reverbEngine.prepare(spec);

        juce::dsp::Reverb::Parameters rParams;
        rParams.roomSize = 0.65f;
        rParams.damping = 0.40f;
        rParams.wetLevel = 1.0f;
        rParams.dryLevel = 0.0f;
        rParams.width = 1.0f;
        rParams.freezeMode = 0.0f;
        reverbEngine.setParameters(rParams);

        // Pre-allocate temporary dry/wet buffers
        tempWetDelay.setSize(2, samplesPerBlock);
        tempWetReverb.setSize(2, samplesPerBlock);

        // Feedback filters: 200 Hz HPF + 5.0 kHz LPF
        fbHpfCoeffs = BiquadCoeffs::makeHPF(currentSampleRate, 200.0f, 0.7071f);
        fbLpfCoeffs = BiquadCoeffs::makeLPF(currentSampleRate, 5000.0f, 0.7071f);
        fbHpfL.reset(); fbLpfL.reset();
        fbHpfR.reset(); fbLpfR.reset();

        lastFeedbackL = 0.0f;
        lastFeedbackR = 0.0f;

        smoothedDelayL.reset(currentSampleRate, 0.05);
        smoothedDelayR.reset(currentSampleRate, 0.05);
        smoothedDelayMix.reset(currentSampleRate, 0.02);
        smoothedReverbMix.reset(currentSampleRate, 0.02);
        smoothedDuckGain.reset(currentSampleRate, 0.015);

        detectorEnv = 0.0f;

        recalculateDelays();
    }

    void reset()
    {
        std::fill(delayBufferL.begin(), delayBufferL.end(), 0.0f);
        std::fill(delayBufferR.begin(), delayBufferR.end(), 0.0f);
        delayWriteIdx = 0;

        std::fill(preDelayBufferL.begin(), preDelayBufferL.end(), 0.0f);
        std::fill(preDelayBufferR.begin(), preDelayBufferR.end(), 0.0f);
        preDelayWriteIdx = 0;

        reverbEngine.reset();

        fbHpfL.reset(); fbLpfL.reset();
        fbHpfR.reset(); fbLpfR.reset();
        lastFeedbackL = 0.0f;
        lastFeedbackR = 0.0f;

        detectorEnv = 0.0f;
    }

    void setBpm(double bpm) noexcept
    {
        const double safeBpm = std::clamp(bpm, 20.0, 300.0);
        if (std::abs(safeBpm - currentBpm) > 0.1)
        {
            currentBpm = safeBpm;
            recalculateDelays();
        }
    }

    void setParameters(float delayMixPct, float reverbMixPct, bool autoDuckEnabled) noexcept
    {
        paramDelayMix  = std::clamp(delayMixPct, 0.0f, 100.0f);
        paramReverbMix = std::clamp(reverbMixPct, 0.0f, 100.0f);
        paramAutoDuck  = autoDuckEnabled;
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        if (numSamples <= 0 || currentSampleRate <= 0.0)
            return;

        const int numChannels = std::min(2, buffer.getNumChannels());

        if (tempWetDelay.getNumSamples() < numSamples)
            tempWetDelay.setSize(2, numSamples, false, false, true);
        if (tempWetReverb.getNumSamples() < numSamples)
            tempWetReverb.setSize(2, numSamples, false, false, true);

        tempWetDelay.clear();
        tempWetReverb.clear();

        const float* dryInL = buffer.getReadPointer(0);
        const float* dryInR = (numChannels > 1) ? buffer.getReadPointer(1) : dryInL;

        float* wetDelayL = tempWetDelay.getWritePointer(0);
        float* wetDelayR = tempWetDelay.getWritePointer(1);

        float* wetRevL = tempWetReverb.getWritePointer(0);
        float* wetRevR = tempWetReverb.getWritePointer(1);

        // 1. Calculate Auto-Duck Gain (-4.0 dB when playing)
        float targetDuckGain = 1.0f;
        if (paramAutoDuck)
        {
            // Attack 15 ms, Release 180 ms
            const float atkCoeff = std::exp(-1.0f / (float)(currentSampleRate * 0.015));
            const float relCoeff = std::exp(-1.0f / (float)(currentSampleRate * 0.180));

            for (int i = 0; i < numSamples; ++i)
            {
                float dryMag = std::max(std::abs(dryInL[i]), std::abs(dryInR[i]));
                if (dryMag > detectorEnv)
                    detectorEnv = atkCoeff * detectorEnv + (1.0f - atkCoeff) * dryMag;
                else
                    detectorEnv = relCoeff * detectorEnv + (1.0f - relCoeff) * dryMag;
            }

            // Threshold ~ -36 dBFS (0.0158 lin)
            if (detectorEnv > 0.0158f)
            {
                // -4.0 dB ducking = 0.630957f
                targetDuckGain = 0.630957f;
            }
        }
        else
        {
            detectorEnv = 0.0f;
            targetDuckGain = 1.0f;
        }

        smoothedDuckGain.setTargetValue(targetDuckGain);

        // 2. Process Ping-Pong Delay (1/8 Left, 1/4 Right, 30% feedback)
        const float targetDelayMixLin = (paramDelayMix * 0.01f) * 0.85f;
        smoothedDelayMix.setTargetValue(targetDelayMixLin);

        const int bufLen = maxDelaySamples;
        constexpr float kFeedback = 0.30f; // Fixed 30% feedback

        for (int i = 0; i < numSamples; ++i)
        {
            const float inMono = 0.5f * (dryInL[i] + dryInR[i]);

            // Filtered cross-feedbacks:
            // Input + filtered opposite feedback
            const float injectL = inMono + lastFeedbackR * kFeedback;
            const float injectR = inMono + lastFeedbackL * kFeedback;

            // Soft saturation in feedback loop to prevent runaway and add analog warmth
            delayBufferL[(size_t)delayWriteIdx] = std::tanh(injectL);
            delayBufferR[(size_t)delayWriteIdx] = std::tanh(injectR);

            const float currentDlyL = smoothedDelayL.getNextValue();
            const float currentDlyR = smoothedDelayR.getNextValue();

            // Read with linear interpolation
            auto readSample = [bufLen](const std::vector<float>& buf, int wIdx, float dSamples) -> float
            {
                float rPos = (float)wIdx - dSamples;
                while (rPos < 0.0f) rPos += (float)bufLen;
                int idx0 = (int)rPos;
                int idx1 = (idx0 + 1) % bufLen;
                float frac = rPos - (float)idx0;
                return buf[(size_t)idx0] * (1.0f - frac) + buf[(size_t)idx1] * frac;
            };

            const float tapL = readSample(delayBufferL, delayWriteIdx, currentDlyL);
            const float tapR = readSample(delayBufferR, delayWriteIdx, currentDlyR);

            // Filter through 200 Hz HPF + 5 kHz LPF for next feedback
            lastFeedbackL = fbLpfL.process(fbLpfCoeffs, fbHpfL.process(fbHpfCoeffs, tapL));
            lastFeedbackR = fbLpfR.process(fbLpfCoeffs, fbHpfR.process(fbHpfCoeffs, tapR));

            wetDelayL[i] = tapL;
            wetDelayR[i] = tapR;

            delayWriteIdx = (delayWriteIdx + 1) % bufLen;
        }

        // 3. Process Ambient Reverb (25 ms Pre-delay + Studio Plate)
        const float targetRevMixLin = (paramReverbMix * 0.01f) * 0.50f;
        smoothedReverbMix.setTargetValue(targetRevMixLin);

        const int preBufLen = (int)preDelayBufferL.size();
        for (int i = 0; i < numSamples; ++i)
        {
            preDelayBufferL[(size_t)preDelayWriteIdx] = dryInL[i];
            preDelayBufferR[(size_t)preDelayWriteIdx] = dryInR[i];

            int readIdx = preDelayWriteIdx - preDelaySamples;
            while (readIdx < 0) readIdx += preBufLen;

            wetRevL[i] = preDelayBufferL[(size_t)readIdx];
            wetRevR[i] = preDelayBufferR[(size_t)readIdx];

            preDelayWriteIdx = (preDelayWriteIdx + 1) % preBufLen;
        }

        // Process through Reverb Engine
        juce::dsp::AudioBlock<float> revBlock(tempWetReverb);
        juce::dsp::ProcessContextReplacing<float> revCtx(revBlock);
        reverbEngine.process(revCtx);

        // 4. Blend Delay and Reverb with Auto-Ducking into Output Buffer
        float* outL = buffer.getWritePointer(0);
        float* outR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        for (int i = 0; i < numSamples; ++i)
        {
            const float duck = smoothedDuckGain.getNextValue();
            const float dMix = smoothedDelayMix.getNextValue() * duck;
            const float rMix = smoothedReverbMix.getNextValue() * duck;

            outL[i] += wetDelayL[i] * dMix + wetRevL[i] * rMix;
            if (outR != nullptr)
                outR[i] += wetDelayR[i] * dMix + wetRevR[i] * rMix;
        }
    }

private:
    double currentSampleRate { 44100.0 };
    double currentBpm { 120.0 };

    float paramDelayMix  { 30.0f }; // 0..100%
    float paramReverbMix { 15.0f }; // 0..100%
    bool  paramAutoDuck  { true };

    // Delay Buffers
    std::vector<float> delayBufferL;
    std::vector<float> delayBufferR;
    int maxDelaySamples { 0 };
    int delayWriteIdx { 0 };

    // Pre-Delay Buffers for Reverb
    std::vector<float> preDelayBufferL;
    std::vector<float> preDelayBufferR;
    int preDelaySamples { 0 };
    int preDelayWriteIdx { 0 };

    // Reverb Engine
    juce::dsp::Reverb reverbEngine;

    // Temporary Buffers
    juce::AudioBuffer<float> tempWetDelay;
    juce::AudioBuffer<float> tempWetReverb;

    // Feedback Filters
    BiquadCoeffs fbHpfCoeffs;
    BiquadCoeffs fbLpfCoeffs;
    FilterState fbHpfL, fbLpfL;
    FilterState fbHpfR, fbLpfR;
    float lastFeedbackL { 0.0f };
    float lastFeedbackR { 0.0f };

    // Smoothers
    juce::SmoothedValue<float> smoothedDelayL;
    juce::SmoothedValue<float> smoothedDelayR;
    juce::SmoothedValue<float> smoothedDelayMix;
    juce::SmoothedValue<float> smoothedReverbMix;
    juce::SmoothedValue<float> smoothedDuckGain;

    float detectorEnv { 0.0f };

    void recalculateDelays()
    {
        if (currentSampleRate <= 0.0 || currentBpm <= 0.0)
            return;

        const double beatSec = 60.0 / currentBpm;
        // 1/8 note = beatSec * 0.5
        const double dlySecL = beatSec * 0.5;
        // 1/4 note = beatSec * 1.0
        const double dlySecR = beatSec * 1.0;

        const float targetL = (float)std::clamp(dlySecL * currentSampleRate, 10.0, (double)(maxDelaySamples - 8));
        const float targetR = (float)std::clamp(dlySecR * currentSampleRate, 10.0, (double)(maxDelaySamples - 8));

        smoothedDelayL.setTargetValue(targetL);
        smoothedDelayR.setTargetValue(targetR);
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadDistSpaceDSP)
};

} // namespace GuitarFixDSP
