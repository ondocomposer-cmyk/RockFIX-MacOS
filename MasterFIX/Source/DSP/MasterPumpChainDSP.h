#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <memory>

namespace MasterFixDSP
{

/**
 * MasterPumpChainDSP:
 * Genre-calibrated Mastering Chain inserted between MasterBusFoundationDSP and MasterOutputLimiterDSP.
 *
 * Chain:
 * 1. Program-Dependent Safety (Adaptive Gain Guard): 1.5s sliding RMS & fast peak + output_gain/GR audit.
 * 2. Adaptive Pre-Drive (interpolated cleanly over 50 ms on mode changes).
 * 3. SSL-Style Stereo Bus Glue Compressor (12 dB/oct SC HPF, Soft-Knee, Auto/Fixed Release, Auto-Makeup).
 * 4. 4x Oversampled Multi-Stage Clipper (bounded 512-sample chunks, zero heap allocations in processBlock).
 */
class MasterPumpChainDSP
{
public:
    static constexpr int kMaxSliceSize = 512;

    MasterPumpChainDSP()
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

        // 50 ms smooth transitions for clickless A/B mode comparison
        pumpMixSmoothed.reset(currentSampleRate, 0.050);
        preDriveDbSmoothed.reset(currentSampleRate, 0.050);
        threshDbSmoothed.reset(currentSampleRate, 0.050);
        ratioSmoothed.reset(currentSampleRate, 0.050);
        attackMsSmoothed.reset(currentSampleRate, 0.050);
        releaseMsSmoothed.reset(currentSampleRate, 0.050);
        kneeDbSmoothed.reset(currentSampleRate, 0.050);
        makeupFracSmoothed.reset(currentSampleRate, 0.050);
        scHpfHzSmoothed.reset(currentSampleRate, 0.050);
        autoRelWeightSmoothed.reset(currentSampleRate, 0.050);
        maxPushDbSmoothed.reset(currentSampleRate, 0.050);

        clipOnsetDbSmoothed.reset(currentSampleRate, 0.050);
        clipCeilingDbSmoothed.reset(currentSampleRate, 0.050);
        clipHardMixSmoothed.reset(currentSampleRate, 0.050);

        // 1.5 s slow sliding RMS window & fast peak guard coefficients
        slowRmsCoeff   = std::exp(-1.0f / static_cast<float>(1.500 * currentSampleRate));
        peakGuardRel   = std::exp(-1.0f / static_cast<float>(0.150 * currentSampleRate));
        avgGrAlpha     = std::exp(-1.0f / static_cast<float>(0.350 * currentSampleRate));
        autoRelSlowCoeff = std::exp(-1.0f / static_cast<float>(0.300 * currentSampleRate));

        lastScHpfHz = -1.0f;
        updateSidechainHpf(90.0f);
        reset();
    }

    void reset() noexcept
    {
        if (oversampling)
            oversampling->reset();
        stereoScratch.clear();

        scZ1L = scZ2L = scZ1R = scZ2R = 0.0;
        compEnvDb = 0.0f;
        autoRelSlowEnvDb = 0.0f;
        avgGrDb = 0.0f;
        slowInputRmsSq = 0.0f;
        fastInputPeak = 0.0f;
        glueGrDbTelemetry.store(0.0f, std::memory_order_relaxed);
    }

    void setParameters(int modeIndex, float userOutputGainDb, float currentLimiterGrDb) noexcept
    {
        const int mode = std::clamp(modeIndex, 0, 3);
        targetMode = mode;

        float targetMix        = 0.0f;
        float basePreDriveDb   = 0.0f;
        float targetThreshDb   = -12.0f;
        float targetRatio      = 2.0f;
        float targetAttackMs   = 30.0f;
        float targetReleaseMs  = 100.0f;
        float targetKneeDb     = 3.0f;
        float targetMakeupFrac = 0.65f;
        float targetScHpfHz    = 90.0f;
        float targetAutoRel    = 0.0f;

        float targetClipOnsetDb   = -4.5f;
        float targetClipCeilingDb = -2.0f;
        float targetClipHardMix   = 0.0f; // 0 = smooth tanh, 0.5 = hybrid, 1.0 = firm hard peak clip
        float baseMaxPushDb       = 0.0f; // Post-clipper Maximizer push into Output Lookahead Limiter

        switch (mode)
        {
            case 0: // OFF (Bypassed)
                targetMix        = 0.0f;
                basePreDriveDb   = 0.0f;
                targetThreshDb   = 0.0f;
                targetRatio      = 1.0f;
                targetAttackMs   = 30.0f;
                targetReleaseMs  = 100.0f;
                targetKneeDb     = 3.0f;
                targetMakeupFrac = 0.0f;
                targetScHpfHz    = 90.0f;
                targetAutoRel    = 0.0f;
                targetClipOnsetDb   = -2.0f;
                targetClipCeilingDb = -1.5f;
                targetClipHardMix   = 0.0f;
                baseMaxPushDb       = 0.0f;
                break;

            case 1: // NATURAL / ROCK (~ -11.0 LUFS)
                targetMix        = 1.0f;
                basePreDriveDb   = 2.0f;
                targetThreshDb   = -12.0f;
                targetRatio      = 2.0f;
                targetAttackMs   = 30.0f;
                targetReleaseMs  = 100.0f; // Auto release blends 100 ms <-> 300 ms
                targetKneeDb     = 3.0f;
                targetMakeupFrac = 0.65f;
                targetScHpfHz    = 90.0f;
                targetAutoRel    = 1.0f;
                targetClipOnsetDb   = -4.0f; // Soft tube/tanh rounding above -4.0 dBFS
                targetClipCeilingDb = -1.6f;
                targetClipHardMix   = 0.0f;
                baseMaxPushDb       = 0.8f;
                break;

            case 2: // MODERN / PUNCH (~ -9.0 .. -8.5 LUFS)
                targetMix        = 1.0f;
                basePreDriveDb   = 4.0f;
                targetThreshDb   = -12.5f;
                targetRatio      = 3.0f;
                targetAttackMs   = 20.0f;
                targetReleaseMs  = 80.0f;
                targetKneeDb     = 2.0f;
                targetMakeupFrac = 0.70f;
                targetScHpfHz    = 110.0f;
                targetAutoRel    = 0.0f;
                targetClipOnsetDb   = -3.8f; // Hybrid clipper shaving sharp drum needles to -2.2 dBFS
                targetClipCeilingDb = -2.2f;
                targetClipHardMix   = 0.55f;
                baseMaxPushDb       = 2.2f;
                break;

            case 3: // HEAVY / METAL (~ -7.5 .. -7.0 LUFS)
                targetMix        = 1.0f;
                basePreDriveDb   = 6.0f;
                targetThreshDb   = -11.5f;
                targetRatio      = 4.0f;
                targetAttackMs   = 10.0f;
                targetReleaseMs  = 50.0f;
                targetKneeDb     = 1.5f;
                targetMakeupFrac = 0.75f;
                targetScHpfHz    = 130.0f;
                targetAutoRel    = 0.0f;
                targetClipOnsetDb   = -2.8f; // Commercial tight peak shaving at -2.4 dBFS in 4x
                targetClipCeilingDb = -2.4f;
                targetClipHardMix   = 1.0f;
                baseMaxPushDb       = 2.9f;
                break;
        }

        // Program-Dependent Safety (Adaptive Gain Guard):
        // Calibrated per mode so hot rock mixes (up to -11 LUFS / -12 dB RMS at input) still allow
        // transient shaving in MODERN/HEAVY while guarding against severe over-compression or extreme output_gain.
        float guardedPreDriveDb = basePreDriveDb;
        float guardedMaxPushDb  = baseMaxPushDb;
        if (mode > 0)
        {
            const float inputPeakDb = 20.0f * std::log10(std::max(1e-5f, fastInputPeak));
            const float inputRmsDb  = 10.0f * std::log10(std::max(1e-9f, slowInputRmsSq));
            const float totalGrDb   = glueGrDbTelemetry.load(std::memory_order_relaxed) + std::max(0.0f, currentLimiterGrDb);

            const float outGuardThresh  = (mode == 3) ? 3.0f : (mode == 2 ? 2.5f : 2.0f);
            const float rmsGuardThresh  = (mode == 3) ? -8.5f : (mode == 2 ? -9.5f : -11.5f);
            const float peakGuardThresh = (mode == 3) ? 0.0f : (mode == 2 ? -1.0f : -2.5f);
            const float grGuardThresh   = (mode == 3) ? 9.0f : (mode == 2 ? 7.5f : 5.5f);

            float reductionDb = 0.0f;
            if (userOutputGainDb > outGuardThresh)
                reductionDb += (userOutputGainDb - outGuardThresh);
            if (inputPeakDb > peakGuardThresh)
                reductionDb += (inputPeakDb - peakGuardThresh) * 0.5f;
            if (inputRmsDb > rmsGuardThresh)
                reductionDb += (inputRmsDb - rmsGuardThresh) * 0.75f;
            if (totalGrDb > grGuardThresh)
                reductionDb += (totalGrDb - grGuardThresh) * 1.25f;

            const float preUsed = std::min(basePreDriveDb, reductionDb * 0.7f);
            guardedPreDriveDb = std::max(0.0f, basePreDriveDb - preUsed);
            const float remainingRed = std::max(0.0f, reductionDb - preUsed);
            guardedMaxPushDb = std::max(0.0f, baseMaxPushDb - remainingRed);
        }

        pumpMixSmoothed.setTargetValue(targetMix);
        preDriveDbSmoothed.setTargetValue(guardedPreDriveDb);
        maxPushDbSmoothed.setTargetValue(guardedMaxPushDb);
        threshDbSmoothed.setTargetValue(targetThreshDb);
        ratioSmoothed.setTargetValue(targetRatio);
        attackMsSmoothed.setTargetValue(targetAttackMs);
        releaseMsSmoothed.setTargetValue(targetReleaseMs);
        kneeDbSmoothed.setTargetValue(targetKneeDb);
        makeupFracSmoothed.setTargetValue(targetMakeupFrac);
        scHpfHzSmoothed.setTargetValue(targetScHpfHz);
        autoRelWeightSmoothed.setTargetValue(targetAutoRel);

        clipOnsetDbSmoothed.setTargetValue(targetClipOnsetDb);
        clipCeilingDbSmoothed.setTargetValue(targetClipCeilingDb);
        clipHardMixSmoothed.setTargetValue(targetClipHardMix);
    }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        if (numSamples <= 0 || numChannels <= 0 || oversampling == nullptr)
            return;

        // Fast bypass when completely settled in OFF mode (still update input RMS/peak safety trackers)
        const bool completelyOff = (!pumpMixSmoothed.isSmoothing() && pumpMixSmoothed.getCurrentValue() <= 0.0001f);
        if (completelyOff)
        {
            const float* in0 = buffer.getReadPointer(0);
            const float* in1 = (numChannels > 1) ? buffer.getReadPointer(1) : in0;
            for (int i = 0; i < numSamples; ++i)
            {
                const float l = sanitizeFloat(in0[i]);
                const float r = sanitizeFloat(in1[i]);
                const float monoSq = 0.5f * (l * l + r * r);
                slowInputRmsSq = slowRmsCoeff * slowInputRmsSq + (1.0f - slowRmsCoeff) * monoSq;
                const float pk = std::max(std::abs(l), std::abs(r));
                fastInputPeak = (pk > fastInputPeak) ? pk : (peakGuardRel * fastInputPeak + (1.0f - peakGuardRel) * pk);
            }
            skipAllSmoothers(numSamples);
            compEnvDb = 0.0f;
            autoRelSlowEnvDb = 0.0f;
            avgGrDb = 0.0f;
            glueGrDbTelemetry.store(0.0f, std::memory_order_relaxed);
            return;
        }

        float maxGrThisBlock = 0.0f;
        const float srFloat = static_cast<float>(currentSampleRate);

        for (int offset = 0; offset < numSamples; offset += kMaxSliceSize)
        {
            const int sliceSamples = std::min(kMaxSliceSize, numSamples - offset);

            float* buf0 = buffer.getWritePointer(0) + offset;
            float* buf1 = (numChannels > 1) ? (buffer.getWritePointer(1) + offset) : nullptr;
            float* sc0  = stereoScratch.getWritePointer(0);
            float* sc1  = stereoScratch.getWritePointer(1);

            float sliceOnsetDbSum = 0.0f;
            float sliceCeilDbSum  = 0.0f;
            float sliceHardSum    = 0.0f;
            float sliceMixSum     = 0.0f;
            float slicePushDbSum  = 0.0f;

            // Stages 1-3: Adaptive Gain Guard Tracking + Pre-Drive + SSL-Style Stereo Bus Glue
            for (int i = 0; i < sliceSamples; ++i)
            {
                const float dryL = sanitizeFloat(buf0[i]);
                const float dryR = (buf1 != nullptr) ? sanitizeFloat(buf1[i]) : dryL;

                // Slow 1.5 s input RMS & fast peak tracker (for Adaptive Gain Guard)
                const float monoSq = 0.5f * (dryL * dryL + dryR * dryR);
                slowInputRmsSq = slowRmsCoeff * slowInputRmsSq + (1.0f - slowRmsCoeff) * monoSq;
                const float inPk = std::max(std::abs(dryL), std::abs(dryR));
                fastInputPeak = (inPk > fastInputPeak) ? inPk : (peakGuardRel * fastInputPeak + (1.0f - peakGuardRel) * inPk);

                const float mixAmt     = pumpMixSmoothed.getNextValue();
                const float preDriveDb = preDriveDbSmoothed.getNextValue();
                const float threshDb   = threshDbSmoothed.getNextValue();
                const float ratio      = std::max(1.0f, ratioSmoothed.getNextValue());
                const float atkMs      = std::max(0.5f, attackMsSmoothed.getNextValue());
                const float relMs      = std::max(5.0f, releaseMsSmoothed.getNextValue());
                const float kneeDb     = std::max(0.1f, kneeDbSmoothed.getNextValue());
                const float makeupFrac = makeupFracSmoothed.getNextValue();
                const float hpfHz      = scHpfHzSmoothed.getNextValue();
                const float autoRelW   = autoRelWeightSmoothed.getNextValue();

                sliceOnsetDbSum += clipOnsetDbSmoothed.getNextValue();
                sliceCeilDbSum  += clipCeilingDbSmoothed.getNextValue();
                sliceHardSum    += clipHardMixSmoothed.getNextValue();
                sliceMixSum     += mixAmt;
                slicePushDbSum  += maxPushDbSmoothed.getNextValue();

                if (std::abs(hpfHz - lastScHpfHz) > 0.5f)
                    updateSidechainHpf(hpfHz);

                const float preLin = std::pow(10.0f, preDriveDb * 0.05f);
                const float drvL = dryL * preLin;
                const float drvR = dryR * preLin;

                // Sidechain 12 dB/oct HPF (independent L/R linked detection)
                const float hpL = processScHpfL(drvL);
                const float hpR = processScHpfR(drvR);
                const float scPeak = std::max(std::abs(hpL), std::abs(hpR));
                const float scLevelDb = 20.0f * std::log10(std::max(1e-6f, scPeak));

                // Soft-knee gain computer (target GR in positive dB)
                float rawGrDb = 0.0f;
                const float slope = 1.0f - (1.0f / ratio);
                const float diff  = scLevelDb - threshDb;
                const float halfKnee = 0.5f * kneeDb;

                if (diff <= -halfKnee)
                {
                    rawGrDb = 0.0f;
                }
                else if (diff < halfKnee)
                {
                    const float over = diff + halfKnee;
                    rawGrDb = slope * (over * over) / (2.0f * kneeDb);
                }
                else
                {
                    rawGrDb = slope * diff;
                }

                // Attack & Release (with SSL dual-stage Auto-Release option for Natural mode)
                const float atkCoeff = std::exp(-1.0f / (atkMs * 0.001f * srFloat));
                const float relCoeff = std::exp(-1.0f / (relMs * 0.001f * srFloat));

                if (rawGrDb > compEnvDb)
                {
                    compEnvDb = atkCoeff * compEnvDb + (1.0f - atkCoeff) * rawGrDb;
                }
                else
                {
                    const float fastRelDb = relCoeff * compEnvDb + (1.0f - relCoeff) * rawGrDb;
                    compEnvDb = (autoRelW > 0.01f)
                        ? (fastRelDb + autoRelW * std::max(0.0f, autoRelSlowEnvDb - fastRelDb) * 0.65f)
                        : fastRelDb;
                }

                if (rawGrDb > autoRelSlowEnvDb)
                    autoRelSlowEnvDb = atkCoeff * autoRelSlowEnvDb + (1.0f - atkCoeff) * rawGrDb;
                else
                    autoRelSlowEnvDb = autoRelSlowCoeff * autoRelSlowEnvDb + (1.0f - autoRelSlowCoeff) * rawGrDb;

                if (compEnvDb > maxGrThisBlock)
                    maxGrThisBlock = compEnvDb;

                // Track program average GR for Auto-Makeup so transient snap is preserved while loudness stabilizes
                avgGrDb = avgGrAlpha * avgGrDb + (1.0f - avgGrAlpha) * compEnvDb;
                const float makeupDb = avgGrDb * makeupFrac;
                const float compGainLin = std::pow(10.0f, (-compEnvDb + makeupDb) * 0.05f);

                sc0[i] = drvL * compGainLin;
                sc1[i] = drvR * compGainLin;
            }

            // Stage 4: 4x Oversampled Multi-Stage Clipper
            const float invSlice = 1.0f / static_cast<float>(sliceSamples);
            const float avgOnsetDb = sliceOnsetDbSum * invSlice;
            const float avgCeilDb  = sliceCeilDbSum  * invSlice;
            const float avgHardMix = sliceHardSum    * invSlice;
            const float avgMix     = sliceMixSum     * invSlice;

            const float onsetLin = std::pow(10.0f, avgOnsetDb * 0.05f);
            const float ceilLin  = std::max(onsetLin + 0.01f, std::pow(10.0f, avgCeilDb * 0.05f));
            const float clipSpan = ceilLin - onsetLin;

            juce::dsp::AudioBlock<float> baseBlock(stereoScratch.getArrayOfWritePointers(), 2, (size_t)sliceSamples);
            auto overBlock = oversampling->processSamplesUp(baseBlock);
            const size_t overSamples = overBlock.getNumSamples();
            float* ovL = overBlock.getChannelPointer(0);
            float* ovR = overBlock.getChannelPointer(1);

            for (size_t i = 0; i < overSamples; ++i)
            {
                ovL[i] = shapeClipperSample(ovL[i], onsetLin, ceilLin, clipSpan, avgHardMix);
                ovR[i] = shapeClipperSample(ovR[i], onsetLin, ceilLin, clipSpan, avgHardMix);
            }

            oversampling->processSamplesDown(baseBlock);

            // Blend smoothly with dry signal when transitioning from/to OFF (pumpMixSmoothed)
            const float avgPushLin = std::pow(10.0f, (slicePushDbSum * invSlice) * 0.05f);
            for (int i = 0; i < sliceSamples; ++i)
            {
                const float wetL = sanitizeFloat(sc0[i]) * avgPushLin;
                const float wetR = sanitizeFloat(sc1[i]) * avgPushLin;
                const float dL   = sanitizeFloat(buf0[i]);
                buf0[i] = dL + avgMix * (wetL - dL);

                if (buf1 != nullptr)
                {
                    const float dR = sanitizeFloat(buf1[i]);
                    buf1[i] = dR + avgMix * (wetR - dR);
                }
            }
        }

        glueGrDbTelemetry.store(maxGrThisBlock, std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept { return glueGrDbTelemetry.load(std::memory_order_relaxed); }

private:
    static inline float sanitizeFloat(float v) noexcept
    {
        const uint32_t bits = std::bit_cast<uint32_t>(v);
        if ((bits & 0x7f800000u) == 0x7f800000u)
            return 0.0f;
        return v;
    }

    static inline float shapeClipperSample(float x, float onsetLin, float ceilLin, float clipSpan, float hardMix) noexcept
    {
        const float ax = std::abs(x);
        if (ax <= onsetLin)
            return x;

        // Soft tube/tanh branch
        const float softOut = std::min(ceilLin + 0.05f, onsetLin + clipSpan * std::tanh((ax - onsetLin) / clipSpan));
        // Firm hard peak-shave branch inside 4x domain
        const float hardOut = std::min(ceilLin, ax);

        const float shaped = softOut + hardMix * (hardOut - softOut);
        return std::copysign(shaped, x);
    }

    void updateSidechainHpf(float cutoffHz) noexcept
    {
        lastScHpfHz = cutoffHz;
        const float sr = static_cast<float>(currentSampleRate);
        const float w0 = 2.0f * 3.14159265358979323846f * (std::clamp(cutoffHz, 20.0f, sr * 0.4f) / sr);
        const float cosW = std::cos(w0);
        const float sinW = std::sin(w0);
        const float alpha = sinW / (2.0f * 0.70710678f);
        const float a0 = 1.0f + alpha;

        scB0 = ((1.0f + cosW) * 0.5f) / a0;
        scB1 = (-(1.0f + cosW)) / a0;
        scB2 = ((1.0f + cosW) * 0.5f) / a0;
        scA1 = (-2.0f * cosW) / a0;
        scA2 = (1.0f - alpha) / a0;
    }

    inline float processScHpfL(float in) noexcept
    {
        const double x = static_cast<double>(in);
        const double y = scB0 * x + scZ1L;
        scZ1L = scB1 * x - scA1 * y + scZ2L;
        scZ2L = scB2 * x - scA2 * y;
        return static_cast<float>(y);
    }

    inline float processScHpfR(float in) noexcept
    {
        const double x = static_cast<double>(in);
        const double y = scB0 * x + scZ1R;
        scZ1R = scB1 * x - scA1 * y + scZ2R;
        scZ2R = scB2 * x - scA2 * y;
        return static_cast<float>(y);
    }

    void skipAllSmoothers(int n) noexcept
    {
        pumpMixSmoothed.skip(n);
        preDriveDbSmoothed.skip(n);
        threshDbSmoothed.skip(n);
        ratioSmoothed.skip(n);
        attackMsSmoothed.skip(n);
        releaseMsSmoothed.skip(n);
        kneeDbSmoothed.skip(n);
        makeupFracSmoothed.skip(n);
        scHpfHzSmoothed.skip(n);
        autoRelWeightSmoothed.skip(n);
        maxPushDbSmoothed.skip(n);
        clipOnsetDbSmoothed.skip(n);
        clipCeilingDbSmoothed.skip(n);
        clipHardMixSmoothed.skip(n);
    }

    double currentSampleRate { 44100.0 };
    int targetMode { 0 };

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    juce::AudioBuffer<float> stereoScratch;

    // 12 dB/oct Sidechain HPF state
    float lastScHpfHz { -1.0f };
    float scB0 { 1.0f }, scB1 { 0.0f }, scB2 { 0.0f }, scA1 { 0.0f }, scA2 { 0.0f };
    double scZ1L { 0.0 }, scZ2L { 0.0 }, scZ1R { 0.0 }, scZ2R { 0.0 };

    // Glue Compressor & Safety Guard states
    float compEnvDb { 0.0f };
    float autoRelSlowEnvDb { 0.0f };
    float avgGrDb { 0.0f };
    float slowInputRmsSq { 0.0f };
    float fastInputPeak { 0.0f };

    float slowRmsCoeff { 0.9999f };
    float peakGuardRel { 0.999f };
    float avgGrAlpha { 0.999f };
    float autoRelSlowCoeff { 0.9999f };

    juce::SmoothedValue<float> pumpMixSmoothed;
    juce::SmoothedValue<float> preDriveDbSmoothed;
    juce::SmoothedValue<float> threshDbSmoothed;
    juce::SmoothedValue<float> ratioSmoothed;
    juce::SmoothedValue<float> attackMsSmoothed;
    juce::SmoothedValue<float> releaseMsSmoothed;
    juce::SmoothedValue<float> kneeDbSmoothed;
    juce::SmoothedValue<float> makeupFracSmoothed;
    juce::SmoothedValue<float> scHpfHzSmoothed;
    juce::SmoothedValue<float> autoRelWeightSmoothed;
    juce::SmoothedValue<float> maxPushDbSmoothed;

    juce::SmoothedValue<float> clipOnsetDbSmoothed;
    juce::SmoothedValue<float> clipCeilingDbSmoothed;
    juce::SmoothedValue<float> clipHardMixSmoothed;

    std::atomic<float> glueGrDbTelemetry { 0.0f };

    JUCE_DECLARE_NON_COPYABLE(MasterPumpChainDSP)
};

} // namespace MasterFixDSP
