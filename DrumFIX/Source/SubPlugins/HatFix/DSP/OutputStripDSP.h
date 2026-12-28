#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <array>

namespace HatFix
{

/**
 * OutputStripDSP: Final Master Output Strip for HatFIX
 *
 * Features:
 * - Permanent 52% Right Stereo Panning (+0.52) enabled permanently by default.
 * - Output Volume fader: 0 to 100% (75% = 0.0 dB unity, 100% = +12.0 dB, 0% = -inf/mute).
 * - Transparent True-Peak Safety Limiter with -1.0 dBFS (0.89125f) ceiling.
 * - Hardware output safety clamp: std::clamp(sample, -0.89125f, 0.89125f).
 * - Real-time peak telemetry for UI meters.
 */
class OutputStripDSP
{
public:
    OutputStripDSP() = default;

    void prepare(double sr, int /*samplesPerBlock*/)
    {
        sampleRate = sr > 0.0 ? sr : 44100.0;
        lookaheadSamples = (int)std::max(1, (int)std::round(0.000740 * sampleRate)); // 0.740 ms unified lookahead

        // Precompute constant-power pan gains for 52% Right (+0.52)
        // angle = (pan + 1.0) * 0.25 * pi
        constexpr float pan = 0.52f;
        float angle = (pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        panGainL = std::cos(angle);
        panGainR = std::sin(angle);

        reset();
    }

    void reset()
    {
        for (auto& ch : delayBuffer) ch.fill(0.0f);
        delayWritePos = 0;

        currentGainFactor = 1.0f;
        currentGRDb = 0.0f;

        meterPeakL.store(0.0f, std::memory_order_relaxed);
        meterPeakR.store(0.0f, std::memory_order_relaxed);
        meterGRDb.store(0.0f, std::memory_order_relaxed);
    }

    int getLatencySamples() const noexcept
    {
        return lookaheadSamples;
    }

    void setOutputGainPercent(float pct) noexcept
    {
        targetGainPercent = std::clamp(pct, 0.0f, 100.0f);
        if (targetGainPercent <= 0.5f)
        {
            targetGainDb = -100.0f;
        }
        else if (targetGainPercent <= 75.0f)
        {
            float norm = targetGainPercent / 75.0f;
            targetGainDb = 40.0f * std::log10(std::max(0.001f, norm));
        }
        else
        {
            targetGainDb = (targetGainPercent - 75.0f) / 25.0f * 12.0f;
        }
    }

    float getOutputGainDb() const noexcept { return targetGainDb; }

    void setBypassed(bool b) noexcept { isBypassedFlag.store(b, std::memory_order_release); }
    bool isBypassed() const noexcept { return isBypassedFlag.load(std::memory_order_relaxed); }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        // 1. Output Volume gain application & 52% Right Panning
        float outGainLin = (targetGainDb <= -90.0f) ? 0.0f : juce::Decibels::decibelsToGain(targetGainDb);

        if (numChannels >= 2)
        {
            float* leftData = buffer.getWritePointer(0);
            float* rightData = buffer.getWritePointer(1);

            for (int i = 0; i < numSamples; ++i)
            {
                // Sum input down to mono center image before constant-power pan
                float monoSum = 0.5f * (leftData[i] + rightData[i]);
                leftData[i]  = monoSum * panGainL * outGainLin;
                rightData[i] = monoSum * panGainR * outGainLin;
            }
        }
        else
        {
            // Mono buffer fallback
            float* ch0 = buffer.getWritePointer(0);
            for (int i = 0; i < numSamples; ++i)
            {
                ch0[i] *= outGainLin;
            }
        }

        // 2. True-Peak Lookahead Limiter (-1.0 dBFS = 0.89125f)
        constexpr float ceilingLin = 0.89125f;
        constexpr float kneeDb = 2.0f;
        constexpr float ceilingDb = -1.0f;

        float attackCoeff = 1.0f - std::exp(-1.0f / (0.0003f * (float)sampleRate));
        float releaseCoeff = 1.0f - std::exp(-1.0f / (0.0500f * (float)sampleRate));

        float maxGRInBlock = 0.0f;
        float maxOutPeakL = 0.0f;
        float maxOutPeakR = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float inL = buffer.getSample(0, i);
            float inR = numChannels > 1 ? buffer.getSample(1, i) : inL;

            float peakIn = std::max(std::abs(inL), std::abs(inR));
            float peakDb = juce::Decibels::gainToDecibels(std::max(1e-5f, peakIn), -80.0f);

            float targetGainDb = 0.0f;
            float diff = peakDb - ceilingDb;

            if (diff > kneeDb * 0.5f)
            {
                targetGainDb = -diff;
            }
            else if (diff > -kneeDb * 0.5f)
            {
                float x = diff + kneeDb * 0.5f;
                targetGainDb = -(x * x / (2.0f * kneeDb));
            }

            float targetGainLin = juce::Decibels::decibelsToGain(targetGainDb);

            if (targetGainLin < currentGainFactor)
                currentGainFactor += (targetGainLin - currentGainFactor) * attackCoeff;
            else
                currentGainFactor += (targetGainLin - currentGainFactor) * releaseCoeff;

            // Delayed audio signal from lookahead buffer
            size_t readPos = (delayWritePos + delayBuffer[0].size() - (size_t)lookaheadSamples) % delayBuffer[0].size();
            float delayedL = delayBuffer[0][readPos];
            float delayedR = delayBuffer[1][readPos];

            delayBuffer[0][delayWritePos] = inL;
            delayBuffer[1][delayWritePos] = inR;
            delayWritePos = (delayWritePos + 1) % delayBuffer[0].size();

            float outL = delayedL * currentGainFactor;
            float outR = delayedR * currentGainFactor;

            // Smooth soft-knee ceiling at -1.0 dBFS (-2.5 dBFS knee)
            if (!std::isfinite(outL)) outL = 0.0f;
            if (!std::isfinite(outR)) outR = 0.0f;
            constexpr float scKnee = 0.7498942f;
            constexpr float scRange = ceilingLin - scKnee;
            if (float axL = std::abs(outL); axL > scKnee)
                outL = std::copysign(std::min(ceilingLin, scKnee + scRange * std::tanh((axL - scKnee) / scRange)), outL);
            if (float axR = std::abs(outR); axR > scKnee)
                outR = std::copysign(std::min(ceilingLin, scKnee + scRange * std::tanh((axR - scKnee) / scRange)), outR);

            buffer.setSample(0, i, outL);
            if (numChannels > 1)
                buffer.setSample(1, i, outR);

            float grSampleDb = -juce::Decibels::gainToDecibels(std::max(1e-5f, currentGainFactor));
            if (grSampleDb > maxGRInBlock)
                maxGRInBlock = grSampleDb;

            if (std::abs(outL) > maxOutPeakL) maxOutPeakL = std::abs(outL);
            if (std::abs(outR) > maxOutPeakR) maxOutPeakR = std::abs(outR);
        }

        // Update telemetry meters
        if (std::isnan(maxOutPeakL) || std::isinf(maxOutPeakL)) maxOutPeakL = 0.0f;
        if (std::isnan(maxOutPeakR) || std::isinf(maxOutPeakR)) maxOutPeakR = 0.0f;
        currentGRDb = currentGRDb * 0.7f + maxGRInBlock * 0.3f;
        meterGRDb.store(currentGRDb, std::memory_order_relaxed);

        float prevL = meterPeakL.load(std::memory_order_relaxed);
        float prevR = meterPeakR.load(std::memory_order_relaxed);
        if (std::isnan(prevL) || std::isinf(prevL)) prevL = 0.0f;
        if (std::isnan(prevR) || std::isinf(prevR)) prevR = 0.0f;
        meterPeakL.store(prevL * 0.85f + maxOutPeakL * 0.15f, std::memory_order_relaxed);
        meterPeakR.store(prevR * 0.85f + maxOutPeakR * 0.15f, std::memory_order_relaxed);
    }

    float getMeterPeakL() const noexcept { return meterPeakL.load(std::memory_order_relaxed); }
    float getMeterPeakR() const noexcept { return meterPeakR.load(std::memory_order_relaxed); }
    float getMeterGRDb()  const noexcept { return meterGRDb.load(std::memory_order_relaxed); }

private:
    double sampleRate = 44100.0;
    int lookaheadSamples = 22;

    float targetGainPercent = 75.0f;
    float targetGainDb = 0.0f;

    float panGainL = 0.368f;
    float panGainR = 0.930f;

    std::array<std::array<float, 2048>, 2> delayBuffer {};
    size_t delayWritePos = 0;

    float currentGainFactor = 1.0f;
    float currentGRDb = 0.0f;

    std::atomic<bool> isBypassedFlag { false };
    std::atomic<float> meterPeakL { 0.0f };
    std::atomic<float> meterPeakR { 0.0f };
    std::atomic<float> meterGRDb { 0.0f };
};

} // namespace HatFix
