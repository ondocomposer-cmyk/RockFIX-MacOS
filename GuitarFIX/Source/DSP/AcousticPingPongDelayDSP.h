#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * AcousticPingPongDelayDSP:
 * Studio Ping-Pong Delay with 1/8 note Left and 1/4 note Right DAW tempo synchronization.
 * - Dedicated for acoustic guitar: 180 Hz HPF + 5.5 kHz LPF damping in feedback path.
 * - Gentle analog saturation prevents runaway build-up.
 * - Cross-feedback ping-pong spatial trajectory (L -> R -> L -> R).
 * - 15 ms zero-click enable/bypass crossfader.
 * - 50 ms smoothed time-interpolation preventing pitch-zippering on BPM changes.
 * - Zero heap allocations in processBlock.
 */
class AcousticPingPongDelayDSP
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

    AcousticPingPongDelayDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 8000.0) ? sampleRate : 44100.0;

        // Max 2.5 seconds delay (supports down to 24 BPM quarter notes)
        maxDelaySamples = static_cast<int>(currentSampleRate * 2.5);
        delayBufferL.assign((size_t)maxDelaySamples, 0.0f);
        delayBufferR.assign((size_t)maxDelaySamples, 0.0f);
        writeIndex = 0;

        smoothedDelayL.reset(currentSampleRate, 0.05); // 50 ms time smoother
        smoothedDelayR.reset(currentSampleRate, 0.05);

        mixSmoother.reset(currentSampleRate, 0.02);    // 20 ms mix smoother
        enableSmoother.reset(currentSampleRate, 0.015); // 15 ms zero-click bypass smoother

        // Feedback filters: 180 Hz HPF (de-boom) + 5.5 kHz LPF (analog high-damp)
        fbHpfCoeffs = BiquadCoeffs::makeHPF(currentSampleRate, 180.0f, 0.7071f);
        fbLpfCoeffs = BiquadCoeffs::makeLPF(currentSampleRate, 5500.0f, 0.7071f);

        updateDelayTimes(currentBpm);
        smoothedDelayL.setCurrentAndTargetValue(smoothedDelayL.getTargetValue());
        smoothedDelayR.setCurrentAndTargetValue(smoothedDelayR.getTargetValue());

        reset();
    }

    void reset() noexcept
    {
        std::fill(delayBufferL.begin(), delayBufferL.end(), 0.0f);
        std::fill(delayBufferR.begin(), delayBufferR.end(), 0.0f);
        writeIndex = 0;

        lastFbL = 0.0f;
        lastFbR = 0.0f;

        hpfL.reset();
        hpfR.reset();
        lpfL.reset();
        lpfR.reset();

        enableSmoother.setCurrentAndTargetValue(isEnabled ? 1.0f : 0.0f);
        mixSmoother.setCurrentAndTargetValue(targetMix);
    }

    void setBpm(double bpm) noexcept
    {
        double clampedBpm = std::clamp(bpm, 30.0, 300.0);
        if (std::abs(clampedBpm - currentBpm) > 0.01)
        {
            currentBpm = clampedBpm;
            updateDelayTimes(currentBpm);
        }
    }

    void setParameters(bool enabled, float mixPercent) noexcept
    {
        isEnabled = enabled;
        enableSmoother.setTargetValue(isEnabled ? 1.0f : 0.0f);

        targetMix = std::clamp(mixPercent * 0.01f, 0.0f, 1.0f);
        mixSmoother.setTargetValue(targetMix);
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples) noexcept
    {
        if (numSamples <= 0 || maxDelaySamples <= 0)
            return;

        // If delay is disabled and fully faded out, pass through cleanly
        if (!isEnabled && enableSmoother.getCurrentValue() <= 0.0001f && !enableSmoother.isSmoothing())
            return;

        const int numChannels = buffer.getNumChannels();
        float* chL = buffer.getWritePointer(0);
        float* chR = (numChannels > 1) ? buffer.getWritePointer(1) : chL;

        constexpr float feedbackGain = 0.33f; // ~3-4 elegant repeats
        constexpr float wetOutputScale = 0.75f; // Musical acoustic wet scaling

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = chL[i];
            const float inR = (numChannels > 1) ? chR[i] : chL[i];

            const float curDelayL = smoothedDelayL.getNextValue();
            const float curDelayR = smoothedDelayR.getNextValue();
            const float curMix    = mixSmoother.getNextValue();
            const float curEnable = enableSmoother.getNextValue();

            // 1. Read interpolated delayed samples from circular buffers
            const float delayedL = readInterpolated(delayBufferL, (float)writeIndex - curDelayL);
            const float delayedR = readInterpolated(delayBufferR, (float)writeIndex - curDelayR);

            // 2. Filter delayed signals through HPF + LPF + Soft Saturation
            float filteredL = lpfL.process(fbLpfCoeffs, hpfL.process(fbHpfCoeffs, delayedL));
            float filteredR = lpfR.process(fbLpfCoeffs, hpfR.process(fbHpfCoeffs, delayedR));

            filteredL = softSaturate(filteredL);
            filteredR = softSaturate(filteredR);

            // 3. Ping-Pong Cross-Feedback:
            // Left delay line receives input L + Right delayed repeat
            // Right delay line receives input R + Left delayed repeat
            delayBufferL[(size_t)writeIndex] = inL + filteredR * feedbackGain;
            delayBufferR[(size_t)writeIndex] = inR + filteredL * feedbackGain;

            writeIndex = (writeIndex + 1) % (size_t)maxDelaySamples;

            // 4. Wet Mix blending (scaled by enable smoother for 15 ms zero-click transitions)
            const float wetL = delayedL * wetOutputScale * curMix * curEnable;
            const float wetR = delayedR * wetOutputScale * curMix * curEnable;

            chL[i] = inL + wetL;
            if (numChannels > 1)
                chR[i] = inR + wetR;
        }
    }

private:
    double currentSampleRate = 44100.0;
    double currentBpm = 120.0;
    int maxDelaySamples = 0;
    size_t writeIndex = 0;

    bool isEnabled = false;
    float targetMix = 0.25f;

    std::vector<float> delayBufferL;
    std::vector<float> delayBufferR;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedDelayL;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedDelayR;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> mixSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> enableSmoother;

    BiquadCoeffs fbHpfCoeffs;
    BiquadCoeffs fbLpfCoeffs;
    FilterState hpfL, hpfR;
    FilterState lpfL, lpfR;

    float lastFbL = 0.0f;
    float lastFbR = 0.0f;

    void updateDelayTimes(double bpm) noexcept
    {
        // 1/8 note on Left (30 / BPM seconds)
        // 1/4 note on Right (60 / BPM seconds)
        const double eighthSec = 30.0 / bpm;
        const double quarterSec = 60.0 / bpm;

        const float samplesL = (float)(eighthSec * currentSampleRate);
        const float samplesR = (float)(quarterSec * currentSampleRate);

        smoothedDelayL.setTargetValue(samplesL);
        smoothedDelayR.setTargetValue(samplesR);
    }

    inline float readInterpolated(const std::vector<float>& buf, float readPos) const noexcept
    {
        while (readPos < 0.0f)
            readPos += (float)maxDelaySamples;
        while (readPos >= (float)maxDelaySamples)
            readPos -= (float)maxDelaySamples;

        const size_t i0 = (size_t)readPos;
        const size_t i1 = (i0 + 1) % (size_t)maxDelaySamples;
        const float frac = readPos - (float)i0;

        return buf[i0] + frac * (buf[i1] - buf[i0]);
    }

    static inline float softSaturate(float x) noexcept
    {
        if (x > 1.2f) return 1.0f;
        if (x < -1.2f) return -1.0f;
        return x - 0.15f * (x * x * x);
    }
};

} // namespace GuitarFixDSP
