#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * LeadCleanCrunchPingPongDelayDSP:
 * Classic Solo Ping-Pong Delay with 1/8 note Left and 1/4 note Right DAW tempo synchronization.
 * Specially calibrated for Lead Clean / Crunch solos:
 * - 160 Hz HPF + 7.5 kHz LPF damping in feedback path preserves crystalline chime without fizz.
 * - Gentle tape saturation in feedback loop enriches single-note sustain without runaway build-up.
 * - Cross-feedback ping-pong spatial trajectory (L -> R -> L -> R).
 * - 15 ms zero-click enable/bypass crossfader.
 * - 50 ms smoothed time-interpolation preventing pitch-zippering on BPM changes.
 * - Zero heap allocations in process.
 */
class LeadCleanCrunchPingPongDelayDSP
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

    LeadCleanCrunchPingPongDelayDSP() = default;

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
        smoothedDuckGain.reset(currentSampleRate, 0.015); // 15 ms auto-duck smoother

        // Feedback filters: 160 Hz HPF (de-mud) + 7.5 kHz LPF (analog solo high-damp)
        fbHpfCoeffs = BiquadCoeffs::makeHPF(currentSampleRate, 160.0f, 0.7071f);
        fbLpfCoeffs = BiquadCoeffs::makeLPF(currentSampleRate, 7500.0f, 0.7071f);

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

        hpfL.reset();
        hpfR.reset();
        lpfL.reset();
        lpfR.reset();

        detectorEnv = 0.0f;
        smoothedDuckGain.setCurrentAndTargetValue(1.0f);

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

    void setParameters(bool enabled, float mixPercent, bool autoDuck = true) noexcept
    {
        isEnabled = enabled;
        enableSmoother.setTargetValue(isEnabled ? 1.0f : 0.0f);

        targetMix = std::clamp(mixPercent * 0.01f, 0.0f, 1.0f);
        mixSmoother.setTargetValue(targetMix);

        paramAutoDuck = autoDuck;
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

        // Auto-Duck calculation (-4.0 dB when soloist is actively playing)
        float targetDuckGain = 1.0f;
        if (paramAutoDuck)
        {
            const float atkCoeff = std::exp(-1.0f / (float)(currentSampleRate * 0.015));
            const float relCoeff = std::exp(-1.0f / (float)(currentSampleRate * 0.180));

            for (int i = 0; i < numSamples; ++i)
            {
                float dryMag = std::max(std::abs(chL[i]), std::abs(chR[i]));
                if (dryMag > detectorEnv)
                    detectorEnv = atkCoeff * detectorEnv + (1.0f - atkCoeff) * dryMag;
                else
                    detectorEnv = relCoeff * detectorEnv + (1.0f - relCoeff) * dryMag;
            }

            if (detectorEnv > 0.0158f) // ~ -36 dBFS threshold
                targetDuckGain = 0.630957f; // -4.0 dB duck
        }
        else
        {
            detectorEnv = 0.0f;
            targetDuckGain = 1.0f;
        }

        smoothedDuckGain.setTargetValue(targetDuckGain);

        constexpr float feedbackGain = 0.38f; // ~4-5 singing repeats for solos
        constexpr float wetOutputScale = 0.85f; // Musical solo wet scaling

        for (int i = 0; i < numSamples; ++i)
        {
            const float inL = chL[i];
            const float inR = (numChannels > 1) ? chR[i] : chL[i];

            const float curDelayL = smoothedDelayL.getNextValue();
            const float curDelayR = smoothedDelayR.getNextValue();
            const float curMix    = mixSmoother.getNextValue();
            const float curEnable = enableSmoother.getNextValue();
            const float curDuck   = smoothedDuckGain.getNextValue();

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

            // 4. Wet Mix blending (scaled by enable smoother for 15 ms zero-click transitions and ducking)
            const float wetL = delayedL * wetOutputScale * curMix * curEnable * curDuck;
            const float wetR = delayedR * wetOutputScale * curMix * curEnable * curDuck;

            chL[i] = std::clamp(inL + wetL, -1.0f, 1.0f);
            if (numChannels > 1)
                chR[i] = std::clamp(inR + wetR, -1.0f, 1.0f);
        }
    }

private:
    void updateDelayTimes(double bpm) noexcept
    {
        // 1/8 note = 30.0 / bpm seconds
        // 1/4 note = 60.0 / bpm seconds
        const double secPerQuarter = 60.0 / bpm;
        const double secPerEighth  = 30.0 / bpm;

        const float targetSamplesL = static_cast<float>(secPerEighth * currentSampleRate);
        const float targetSamplesR = static_cast<float>(secPerQuarter * currentSampleRate);

        const float safeL = std::clamp(targetSamplesL, 10.0f, static_cast<float>(maxDelaySamples - 2));
        const float safeR = std::clamp(targetSamplesR, 10.0f, static_cast<float>(maxDelaySamples - 2));

        smoothedDelayL.setTargetValue(safeL);
        smoothedDelayR.setTargetValue(safeR);
    }

    inline float readInterpolated(const std::vector<float>& buf, float readPos) const noexcept
    {
        const int cap = maxDelaySamples;
        while (readPos < 0.0f)
            readPos += (float)cap;
        while (readPos >= (float)cap)
            readPos -= (float)cap;

        const int i0 = static_cast<int>(readPos);
        const int i1 = (i0 + 1) % cap;
        const float frac = readPos - static_cast<float>(i0);

        return buf[(size_t)i0] + frac * (buf[(size_t)i1] - buf[(size_t)i0]);
    }

    inline float softSaturate(float x) const noexcept
    {
        // Gentle analog tape saturation curve
        return std::tanh(x * 1.05f) * 0.952f;
    }

    double currentSampleRate = 44100.0;
    double currentBpm = 120.0;
    int maxDelaySamples = 0;
    size_t writeIndex = 0;

    bool isEnabled = false;
    bool paramAutoDuck = true;
    float targetMix = 0.25f;
    float detectorEnv = 0.0f;

    std::vector<float> delayBufferL;
    std::vector<float> delayBufferR;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedDelayL;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedDelayR;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> mixSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> enableSmoother;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedDuckGain;

    BiquadCoeffs fbHpfCoeffs;
    BiquadCoeffs fbLpfCoeffs;
    FilterState hpfL, hpfR;
    FilterState lpfL, lpfR;
};

} // namespace GuitarFixDSP
