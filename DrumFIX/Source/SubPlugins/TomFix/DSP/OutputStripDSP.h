#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <array>

namespace TomFix
{

enum class TomPanMode : int
{
    StereoTrack = 0, // Все тома на одной стерео-дорожке (панорамирование выкл)
    RackTom1    = 1, // Rack Tom 1: 45% R (+0.45)
    RackTom2    = 2, // Rack Tom 2: 15% R (+0.15)
    FloorTom1   = 3, // Floor Tom 1: 25% L (-0.25)
    FloorTom2   = 4  // Floor Tom 2: 60% L (-0.60)
};

/**
 * OutputStripDSP: Final Master Output Strip for TomFIX
 *
 * Features:
 * - Output Volume fader: 0 to 100% (75% = 0.0 dB unity, 100% = +12.0 dB, 0% = -inf/mute).
 * - Tom Pan Selector:
 *   * Stereo Track (All toms on one track): Pan OFF (Pass-through)
 *   * Rack Tom 1: 45% R
 *   * Rack Tom 2: 15% R
 *   * Floor Tom 1: 25% L
 *   * Floor Tom 2: 60% L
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

    void setPanMode(TomPanMode mode) noexcept
    {
        currentPanMode.store(static_cast<int>(mode), std::memory_order_relaxed);
    }

    TomPanMode getPanMode() const noexcept
    {
        return static_cast<TomPanMode>(currentPanMode.load(std::memory_order_relaxed));
    }

    void setBypassed(bool b) noexcept { isBypassedFlag.store(b, std::memory_order_release); }
    bool isBypassed() const noexcept { return isBypassedFlag.load(std::memory_order_relaxed); }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        if (isBypassedFlag.load(std::memory_order_relaxed))
        {
            meterGRDb.store(0.0f, std::memory_order_relaxed);
            return;
        }

        // Smooth gain transition
        currentGainDb += (targetGainDb - currentGainDb) * 0.15f;
        const float linearGain = (currentGainDb <= -90.0f) ? 0.0f : juce::Decibels::decibelsToGain(currentGainDb);

        // Pan settings
        const TomPanMode panMode = getPanMode();
        float panVal = 0.0f;
        bool isPanActive = false;

        switch (panMode)
        {
            case TomPanMode::StereoTrack:
                isPanActive = false;
                break;
            case TomPanMode::RackTom1:
                isPanActive = true;
                panVal = 0.45f; // 45% R
                break;
            case TomPanMode::RackTom2:
                isPanActive = true;
                panVal = 0.15f; // 15% R
                break;
            case TomPanMode::FloorTom1:
                isPanActive = true;
                panVal = -0.25f; // 25% L
                break;
            case TomPanMode::FloorTom2:
                isPanActive = true;
                panVal = -0.60f; // 60% L
                break;
        }

        // Constant-power panning law
        float panGainL = 1.0f;
        float panGainR = 1.0f;
        if (isPanActive)
        {
            float theta = juce::MathConstants<float>::halfPi * 0.5f * (1.0f + panVal);
            panGainL = 1.41421356f * std::cos(theta);
            panGainR = 1.41421356f * std::sin(theta);
        }

        constexpr float ceilingLin = 0.89125f; // -1.0 dBFS
        const float attackCoeff = 1.0f - std::exp(-1.0f / (0.0002f * (float)sampleRate)); // 0.2 ms
        const float releaseCoeff = 1.0f - std::exp(-1.0f / (0.050f * (float)sampleRate)); // 50 ms

        float* const* chData = buffer.getArrayOfWritePointers();
        float blockPeakL = 0.0f;
        float blockPeakR = 0.0f;
        float blockMaxGR = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float rawL = chData[0][i];
            float rawR = (numChannels > 1 ? chData[1][i] : rawL);

            float inL = 0.0f;
            float inR = 0.0f;

            if (!isPanActive)
            {
                // Mode 0: Stereo Track (Pass-through)
                inL = rawL * linearGain;
                inR = rawR * linearGain;
            }
            else
            {
                // Dedicated Tom Mode: Pan the tom to its exact stereo position
                float monoSum = 0.5f * (rawL + rawR);
                inL = monoSum * panGainL * linearGain;
                inR = monoSum * panGainR * linearGain;
            }

            delayBuffer[0][delayWritePos] = inL;
            delayBuffer[1][delayWritePos] = inR;

            int readPos = (delayWritePos + (int)MaxLookahead - lookaheadSamples) % (int)MaxLookahead;
            float delayedL = delayBuffer[0][readPos];
            float delayedR = delayBuffer[1][readPos];

            delayWritePos = (delayWritePos + 1) % (int)MaxLookahead;

            // Lookahead detector peak
            float detPeak = std::max(std::abs(inL), std::abs(inR));
            float targetGain = 1.0f;
            if (detPeak > ceilingLin)
                targetGain = ceilingLin / detPeak;

            if (targetGain < currentGainFactor)
                currentGainFactor += (targetGain - currentGainFactor) * attackCoeff;
            else
                currentGainFactor += (targetGain - currentGainFactor) * releaseCoeff;

            currentGainFactor = std::clamp(currentGainFactor, 0.001f, 1.0f);

            float outL = delayedL * currentGainFactor;
            float outR = delayedR * currentGainFactor;

            // Smooth soft-knee ceiling safety (-2.5 dBFS knee to -1.0 dBFS)
            if (!std::isfinite(outL)) outL = 0.0f;
            if (!std::isfinite(outR)) outR = 0.0f;
            constexpr float scKnee = 0.7498942f;
            constexpr float scRange = ceilingLin - scKnee;
            if (float axL = std::abs(outL); axL > scKnee)
                outL = std::copysign(std::min(ceilingLin, scKnee + scRange * std::tanh((axL - scKnee) / scRange)), outL);
            if (float axR = std::abs(outR); axR > scKnee)
                outR = std::copysign(std::min(ceilingLin, scKnee + scRange * std::tanh((axR - scKnee) / scRange)), outR);

            chData[0][i] = outL;
            if (numChannels > 1) chData[1][i] = outR;

            blockPeakL = std::max(blockPeakL, std::abs(outL));
            blockPeakR = std::max(blockPeakR, std::abs(outR));

            float sampleGR = -20.0f * std::log10(currentGainFactor);
            blockMaxGR = std::max(blockMaxGR, sampleGR);
        }

        // Telemetry
        if (std::isnan(blockPeakL) || std::isinf(blockPeakL)) blockPeakL = 0.0f;
        if (std::isnan(blockPeakR) || std::isinf(blockPeakR)) blockPeakR = 0.0f;
        currentGRDb = currentGRDb * 0.85f + blockMaxGR * 0.15f;
        meterGRDb.store(currentGRDb, std::memory_order_relaxed);
        meterPeakL.store(blockPeakL, std::memory_order_relaxed);
        meterPeakR.store(blockPeakR, std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept { return meterGRDb.load(std::memory_order_relaxed); }
    float getPeakL() const noexcept           { return meterPeakL.load(std::memory_order_relaxed); }
    float getPeakR() const noexcept           { return meterPeakR.load(std::memory_order_relaxed); }
    bool isSafetyActive() const noexcept       { return getGainReductionDb() > 0.05f; }

private:
    static constexpr size_t MaxLookahead = 512;
    std::array<std::array<float, MaxLookahead>, 2> delayBuffer {};
    int delayWritePos = 0;
    int lookaheadSamples = 22; // ~0.5 ms

    double sampleRate = 44100.0;
    float targetGainPercent = 75.0f;
    float targetGainDb = 0.0f;
    float currentGainDb = 0.0f;

    std::atomic<int> currentPanMode { 0 };

    float currentGainFactor = 1.0f;
    float currentGRDb = 0.0f;

    std::atomic<float> meterPeakL { 0.0f };
    std::atomic<float> meterPeakR { 0.0f };
    std::atomic<float> meterGRDb  { 0.0f };
    std::atomic<bool> isBypassedFlag { false };
};

} // namespace TomFix
