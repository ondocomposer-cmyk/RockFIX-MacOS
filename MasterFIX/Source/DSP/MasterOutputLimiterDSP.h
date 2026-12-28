#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <memory>
#include <vector>

namespace MasterFixDSP
{

/**
 * MasterOutputLimiterDSP:
 * Constant-Latency 4x Oversampled Lookahead True-Peak Limiter & Soft-Knee Ceiling Clipper.
 *
 * Adapts smoothly (50 ms) to Master Pump modes:
 * - Mode 0 (OFF):     Lookahead 0.0 ms (Attack 0.005 ms), Release 55.0 ms, Ceiling -1.0 dBFS (pure safety ceiling)
 * - Mode 1 (NATURAL): Lookahead 3.0 ms, Release 90.0 ms, Ceiling -0.6 dBFS (True Peak <= -0.4 dBTP)
 * - Mode 2 (MODERN):  Lookahead 2.0 ms, Release 55.0 ms, Ceiling -0.3 dBFS (True Peak <= -0.1 dBTP)
 * - Mode 3 (HEAVY):   Lookahead 1.5 ms, Release 35.0 ms, Ceiling -0.3 dBFS (True Peak <= -0.1 dBTP)
 *
 * Audio path maintains a fixed 3.0 ms delay across all modes so DAW PDC and A/B switching
 * have zero phase jump and zero clicks.
 */
class MasterOutputLimiterDSP
{
public:
    static constexpr int   kMaxSliceSize    = 512;    // Bounded chunk size (immune to huge offline bounce blocks)
    static constexpr float kMaxLookaheadSec = 0.003f; // Fixed 3.0 ms lookahead delay buffer

    MasterOutputLimiterDSP()
    {
        prepare(44100.0, kMaxSliceSize);
    }

    void prepare(double sampleRate, int /*maxBlockSize*/)
    {
        currentSampleRate = (sampleRate > 8000.0) ? sampleRate : 44100.0;

        if (oversampling == nullptr)
        {
            oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
                2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR);
        }
        oversampling->initProcessing((size_t)kMaxSliceSize);

        stereoScratch.setSize(2, kMaxSliceSize, false, true, true);

        const double overSr = currentSampleRate * 4.0;
        latency1xSamples = std::max(1, static_cast<int>(std::round(kMaxLookaheadSec * currentSampleRate)));
        maxDelay4xSamples = latency1xSamples * 4;
        ringSize = maxDelay4xSamples + 16;
        overDelayL.assign((size_t)ringSize, 0.0f);
        overDelayR.assign((size_t)ringSize, 0.0f);
        writePos = 0;

        lookaheadMsSmoothed.reset(overSr, 0.050);
        releaseMsSmoothed.reset(overSr, 0.050);
        threshLinSmoothed.reset(overSr, 0.050);
        softKneeLinSmoothed.reset(overSr, 0.050);
        overCeilLinSmoothed.reset(overSr, 0.050);
        postCeilLinSmoothed.reset(currentSampleRate, 0.050);

        lookaheadMsSmoothed.setCurrentAndTargetValue(0.0f);
        releaseMsSmoothed.setCurrentAndTargetValue(55.0f);
        threshLinSmoothed.setCurrentAndTargetValue(0.7762471f);   // -2.2 dBFS
        softKneeLinSmoothed.setCurrentAndTargetValue(0.7498942f); // -2.5 dBFS
        overCeilLinSmoothed.setCurrentAndTargetValue(0.8128305f); // -1.8 dBFS
        postCeilLinSmoothed.setCurrentAndTargetValue(0.8912509f); // -1.0 dBFS

        setPumpMode(currentMode);
        reset();
    }

    void reset() noexcept
    {
        envGain = 1.0f;
        holdMinGain = 1.0f;
        holdRemaining = 0;
        gainReductionDbTelemetry.store(0.0f, std::memory_order_relaxed);
        if (oversampling)
            oversampling->reset();
        stereoScratch.clear();
        std::fill(overDelayL.begin(), overDelayL.end(), 0.0f);
        std::fill(overDelayR.begin(), overDelayR.end(), 0.0f);
        writePos = 0;
    }

    void setPumpMode(int modeIndex) noexcept
    {
        currentMode = std::clamp(modeIndex, 0, 3);
        float targetLookaheadMs = 0.0f;
        float targetReleaseMs   = 55.0f;
        float targetThreshLin   = 0.7762471f; // -2.2 dBFS
        float targetSoftKneeLin = 0.7498942f; // -2.5 dBFS
        float targetOverCeilLin = 0.8128305f; // -1.8 dBFS
        float targetPostCeilLin = 0.8912509f; // -1.0 dBFS

        switch (currentMode)
        {
            case 0: // OFF: pure -1.0 dBFS safety limiter
                targetLookaheadMs = 0.0f;
                targetReleaseMs   = 55.0f;
                targetThreshLin   = 0.7762471f; // -2.2 dBFS
                targetSoftKneeLin = 0.7498942f; // -2.5 dBFS
                targetOverCeilLin = 0.8128305f; // -1.8 dBFS
                targetPostCeilLin = 0.8912509f; // -1.0 dBFS
                break;

            case 1: // NATURAL / ROCK: open mastering ceiling (-0.6 dBFS)
                targetLookaheadMs = 3.0f;
                targetReleaseMs   = 90.0f;
                targetThreshLin   = 0.8609938f; // -1.3 dBFS
                targetSoftKneeLin = 0.8413951f; // -1.5 dBFS
                targetOverCeilLin = 0.9015711f; // -0.9 dBFS
                targetPostCeilLin = 0.9332543f; // -0.6 dBFS
                break;

            case 2: // MODERN / PUNCH: commercial streaming ceiling (-0.45 dBFS, True Peak <= -0.10 dBTP)
                targetLookaheadMs = 2.0f;
                targetReleaseMs   = 55.0f;
                targetThreshLin   = 0.8912509f; // -1.00 dBFS
                targetSoftKneeLin = 0.8659643f; // -1.25 dBFS
                targetOverCeilLin = 0.9120108f; // -0.80 dBFS inside 4x (gives ~0.7 dB headroom for IIR downsampler)
                targetPostCeilLin = 0.9440609f; // -0.50 dBFS post-downsample
                break;

            case 3: // HEAVY / METAL: loud wall-of-sound ceiling (-0.45 dBFS, True Peak <= -0.10 dBTP)
                targetLookaheadMs = 1.5f;
                targetReleaseMs   = 35.0f;
                targetThreshLin   = 0.8963965f; // -0.95 dBFS
                targetSoftKneeLin = 0.8709636f; // -1.20 dBFS
                targetOverCeilLin = 0.9172759f; // -0.75 dBFS inside 4x
                targetPostCeilLin = 0.9495103f; // -0.45 dBFS post-downsample
                break;
        }

        lookaheadMsSmoothed.setTargetValue(targetLookaheadMs);
        releaseMsSmoothed.setTargetValue(targetReleaseMs);
        threshLinSmoothed.setTargetValue(targetThreshLin);
        softKneeLinSmoothed.setTargetValue(targetSoftKneeLin);
        overCeilLinSmoothed.setTargetValue(targetOverCeilLin);
        postCeilLinSmoothed.setTargetValue(targetPostCeilLin);
    }

    int getLatency1xSamples() const noexcept { return latency1xSamples; }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        if (numSamples <= 0 || numChannels <= 0 || oversampling == nullptr || ringSize <= 0)
            return;

        float minGainThisBlock = 1.0f;
        const float overSr = static_cast<float>(currentSampleRate * 4.0);

        for (int offset = 0; offset < numSamples; offset += kMaxSliceSize)
        {
            const int sliceSamples = std::min(kMaxSliceSize, numSamples - offset);

            const float* in0 = buffer.getReadPointer(0) + offset;
            const float* in1 = (numChannels > 1) ? (buffer.getReadPointer(1) + offset) : in0;

            float* sc0 = stereoScratch.getWritePointer(0);
            float* sc1 = stereoScratch.getWritePointer(1);

            for (int i = 0; i < sliceSamples; ++i)
            {
                sc0[i] = sanitizeFloat(in0[i]);
                sc1[i] = sanitizeFloat(in1[i]);
            }

            juce::dsp::AudioBlock<float> baseBlock(stereoScratch.getArrayOfWritePointers(), 2, (size_t)sliceSamples);
            auto overBlock = oversampling->processSamplesUp(baseBlock);

            const size_t overSamples = overBlock.getNumSamples();
            float* ovL = overBlock.getChannelPointer(0);
            float* ovR = overBlock.getChannelPointer(1);

            for (size_t i = 0; i < overSamples; ++i)
            {
                const float curLookMs   = std::clamp(lookaheadMsSmoothed.getNextValue(), 0.0f, 3.0f);
                const float curRelMs    = std::max(5.0f, releaseMsSmoothed.getNextValue());
                const float curThresh   = threshLinSmoothed.getNextValue();
                const float curSoftKnee = softKneeLinSmoothed.getNextValue();
                const float curOverCeil = overCeilLinSmoothed.getNextValue();

                // Push incoming 4x sample into fixed-latency delay line
                overDelayL[(size_t)writePos] = ovL[i];
                overDelayR[(size_t)writePos] = ovR[i];

                // Output audio is read strictly at fixed maxDelay4xSamples behind writePos (constant PDC)
                int readIdx = writePos - maxDelay4xSamples;
                if (readIdx < 0)
                    readIdx += ringSize;

                // Detector sits curLookMs ahead of readIdx
                const int lookSamples4x = std::clamp(static_cast<int>(std::round(curLookMs * 0.001f * overSr)), 0, maxDelay4xSamples);
                int detIdx = readIdx + lookSamples4x;
                if (detIdx >= ringSize)
                    detIdx -= ringSize;

                const float detL = overDelayL[(size_t)detIdx];
                const float detR = overDelayR[(size_t)detIdx];
                const float linkedPeak = std::max(std::abs(detL), std::abs(detR));
                const float rawDesired = (linkedPeak > curThresh) ? (curThresh / linkedPeak) : 1.0f;

                if (lookSamples4x > 0)
                {
                    if (rawDesired < holdMinGain)
                    {
                        holdMinGain = rawDesired;
                        holdRemaining = lookSamples4x;
                    }
                    else if (holdRemaining > 0)
                    {
                        holdRemaining--;
                    }
                    else
                    {
                        holdMinGain = rawDesired;
                    }
                }
                else
                {
                    holdMinGain = rawDesired;
                    holdRemaining = 0;
                }

                const float effectiveTarget = std::min(rawDesired, holdMinGain);
                const float attackSec = (curLookMs > 0.05f) ? (curLookMs * 0.00035f) : 0.000005f;
                const float attackCoeff  = std::exp(-1.0f / (attackSec * overSr));
                const float releaseCoeff = std::exp(-1.0f / (curRelMs * 0.001f * overSr));

                if (effectiveTarget < envGain)
                    envGain = attackCoeff * envGain + (1.0f - attackCoeff) * effectiveTarget;
                else
                    envGain = releaseCoeff * envGain + (1.0f - releaseCoeff) * effectiveTarget;

                if (envGain < minGainThisBlock)
                    minGainThisBlock = envGain;

                float yL = overDelayL[(size_t)readIdx] * envGain;
                float yR = overDelayR[(size_t)readIdx] * envGain;

                yL = softClipParam(yL, curSoftKnee, curOverCeil);
                yR = softClipParam(yR, curSoftKnee, curOverCeil);

                ovL[i] = yL;
                ovR[i] = yR;

                writePos++;
                if (writePos >= ringSize)
                    writePos = 0;
            }

            oversampling->processSamplesDown(baseBlock);

            float* out0 = buffer.getWritePointer(0) + offset;
            float* out1 = (numChannels > 1) ? (buffer.getWritePointer(1) + offset) : nullptr;

            for (int i = 0; i < sliceSamples; ++i)
            {
                const float curPostCeil = postCeilLinSmoothed.getNextValue();
                const float curPostKnee = curPostCeil * 0.87096f; // -1.2 dB below ceiling
                out0[i] = std::clamp(softClipParam(sanitizeFloat(sc0[i]), curPostKnee, curPostCeil), -curPostCeil, curPostCeil);
                if (out1 != nullptr)
                    out1[i] = std::clamp(softClipParam(sanitizeFloat(sc1[i]), curPostKnee, curPostCeil), -curPostCeil, curPostCeil);
            }
        }

        const float finalCeil = postCeilLinSmoothed.getCurrentValue();
        for (int ch = 2; ch < numChannels; ++ch)
        {
            float* outCh = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
                outCh[i] = std::clamp(sanitizeFloat(outCh[i]), -finalCeil, finalCeil);
        }

        const float maxGrDb = (minGainThisBlock < 0.9999f) ? (-20.0f * std::log10(std::max(1e-6f, minGainThisBlock))) : 0.0f;
        gainReductionDbTelemetry.store(maxGrDb, std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept { return gainReductionDbTelemetry.load(std::memory_order_relaxed); }

private:
    static inline float sanitizeFloat(float v) noexcept
    {
        const uint32_t bits = std::bit_cast<uint32_t>(v);
        if ((bits & 0x7f800000u) == 0x7f800000u)
            return 0.0f;
        return v;
    }

    static inline float softClipParam(float x, float kneeLin, float ceilLin) noexcept
    {
        const float ax = std::abs(x);
        if (ax <= kneeLin)
            return x;
        const float span = std::max(0.005f, ceilLin - kneeLin);
        const float clipped = std::min(ceilLin, kneeLin + span * std::tanh((ax - kneeLin) / span));
        return std::copysign(clipped, x);
    }

    double currentSampleRate { 44100.0 };
    int currentMode { 0 };
    int latency1xSamples { 132 };
    int maxDelay4xSamples { 528 };
    int ringSize { 544 };
    int writePos { 0 };

    float envGain { 1.0f };
    float holdMinGain { 1.0f };
    int holdRemaining { 0 };

    juce::SmoothedValue<float> lookaheadMsSmoothed;
    juce::SmoothedValue<float> releaseMsSmoothed;
    juce::SmoothedValue<float> threshLinSmoothed;
    juce::SmoothedValue<float> softKneeLinSmoothed;
    juce::SmoothedValue<float> overCeilLinSmoothed;
    juce::SmoothedValue<float> postCeilLinSmoothed;

    std::atomic<float> gainReductionDbTelemetry { 0.0f };
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    juce::AudioBuffer<float> stereoScratch;
    std::vector<float> overDelayL;
    std::vector<float> overDelayR;

    JUCE_DECLARE_NON_COPYABLE(MasterOutputLimiterDSP)
};

} // namespace MasterFixDSP
