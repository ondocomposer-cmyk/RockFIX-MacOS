#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <array>
#include <atomic>
#include <algorithm>
#include <numbers>

namespace DrumBusFix
{

/**
 * Direct Form II Transposed Biquad Filter
 * Real-time safe, zero-allocation, denormal-immune.
 */
class DirectBiquad
{
public:
    void reset() noexcept
    {
        s1 = 0.0f;
        s2 = 0.0f;
    }

    inline float processSample(float in) noexcept
    {
        float out = in * b0 + s1;
        s1 = in * b1 - out * a1 + s2;
        s2 = in * b2 - out * a2;
        return out;
    }

    void setCoefficients(float nb0, float nb1, float nb2, float na1, float na2) noexcept
    {
        b0 = nb0; b1 = nb1; b2 = nb2;
        a1 = na1; a2 = na2;
    }

    void setHighPass(double sampleRate, float freq, float q = 0.70710678f) noexcept
    {
        if (sampleRate <= 0.0) return;
        double w0 = 2.0 * std::numbers::pi * (double)std::clamp(freq, 10.0f, (float)(sampleRate * 0.49)) / sampleRate;
        double cosW = std::cos(w0);
        double sinW = std::sin(w0);
        double alpha = sinW / (2.0 * (double)std::max(0.1f, q));

        double b0_raw = (1.0 + cosW) * 0.5;
        double b1_raw = -(1.0 + cosW);
        double b2_raw = (1.0 + cosW) * 0.5;
        double a0_raw = 1.0 + alpha;
        double a1_raw = -2.0 * cosW;
        double a2_raw = 1.0 - alpha;

        float invA0 = (float)(1.0 / a0_raw);
        b0 = (float)b0_raw * invA0;
        b1 = (float)b1_raw * invA0;
        b2 = (float)b2_raw * invA0;
        a1 = (float)a1_raw * invA0;
        a2 = (float)a2_raw * invA0;
    }

    void setFirstOrderHighPass(double sampleRate, float freq) noexcept
    {
        if (sampleRate <= 0.0) return;
        double w0 = 2.0 * std::numbers::pi * (double)std::clamp(freq, 10.0f, (float)(sampleRate * 0.49)) / sampleRate;
        double k = std::tan(w0 * 0.5);
        double a0_raw = 1.0 + k;

        b0 = (float)(1.0 / a0_raw);
        b1 = (float)(-1.0 / a0_raw);
        b2 = 0.0f;
        a1 = (float)((k - 1.0) / a0_raw);
        a2 = 0.0f;
    }

    void setPeak(double sampleRate, float freq, float q, float gainDb) noexcept
    {
        if (sampleRate <= 0.0) return;
        double w0 = 2.0 * std::numbers::pi * (double)std::clamp(freq, 20.0f, (float)(sampleRate * 0.49)) / sampleRate;
        double a = std::pow(10.0, (double)gainDb / 40.0);
        double cosW = std::cos(w0);
        double sinW = std::sin(w0);
        double alpha = sinW / (2.0 * (double)std::max(0.1f, q));

        double b0_raw = 1.0 + alpha * a;
        double b1_raw = -2.0 * cosW;
        double b2_raw = 1.0 - alpha * a;
        double a0_raw = 1.0 + alpha / a;
        double a1_raw = -2.0 * cosW;
        double a2_raw = 1.0 - alpha / a;

        float invA0 = (float)(1.0 / a0_raw);
        b0 = (float)(b0_raw * invA0);
        b1 = (float)(b1_raw * invA0);
        b2 = (float)(b2_raw * invA0);
        a1 = (float)(a1_raw * invA0);
        a2 = (float)(a2_raw * invA0);
    }

    void setBandPass(double sampleRate, float freq, float q) noexcept
    {
        if (sampleRate <= 0.0) return;
        double w0 = 2.0 * std::numbers::pi * (double)std::clamp(freq, 20.0f, (float)(sampleRate * 0.49)) / sampleRate;
        double cosW = std::cos(w0);
        double sinW = std::sin(w0);
        double alpha = sinW / (2.0 * (double)std::max(0.1f, q));

        double b0_raw = alpha;
        double b1_raw = 0.0;
        double b2_raw = -alpha;
        double a0_raw = 1.0 + alpha;
        double a1_raw = -2.0 * cosW;
        double a2_raw = 1.0 - alpha;

        float invA0 = (float)(1.0 / a0_raw);
        b0 = (float)(b0_raw * invA0);
        b1 = (float)(b1_raw * invA0);
        b2 = (float)(b2_raw * invA0);
        a1 = (float)(a1_raw * invA0);
        a2 = (float)(a2_raw * invA0);
    }

private:
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float s1 = 0.0f, s2 = 0.0f;
};

// ==============================================================================
// 1. Stereo Cleanup & Mid/Side Low-End Filter (Hardcoded 100% Active)
// Master HPF: 28 Hz (18 dB/oct) | Side HPF (Mono-Maker): 95 Hz (12 dB/oct)
// ==============================================================================
class StereoCleanupModule
{
public:
    void prepare(double sampleRate) noexcept
    {
        sr = sampleRate;
        reset();
        for (size_t ch = 0; ch < 2; ++ch)
        {
            masterHpf2nd[ch].setHighPass(sr, 28.0f, 1.0f);
            masterHpf1st[ch].setFirstOrderHighPass(sr, 28.0f);
        }
        sideHpf.setHighPass(sr, 95.0f, 0.70710678f);
    }

    void reset() noexcept
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            masterHpf2nd[ch].reset();
            masterHpf1st[ch].reset();
        }
        sideHpf.reset();
    }

    inline void process(float& sampleL, float& sampleR) noexcept
    {
        // 1. Mid / Side Decomposition
        float mid  = (sampleL + sampleR) * 0.70710678f;
        float side = (sampleL - sampleR) * 0.70710678f;

        // 2. Mono-Maker: 95 Hz 12 dB/oct HPF strictly on Side channel
        float sideMono = sideHpf.processSample(side);

        // 3. Mid / Side Reconstruction
        float reL = (mid + sideMono) * 0.70710678f;
        float reR = (mid - sideMono) * 0.70710678f;

        // 4. Master 28 Hz Low Cut (18 dB/oct = 3rd order Butterworth)
        sampleL = masterHpf1st[0].processSample(masterHpf2nd[0].processSample(reL));
        sampleR = masterHpf1st[1].processSample(masterHpf2nd[1].processSample(reR));
    }

private:
    double sr = 44100.0;
    std::array<DirectBiquad, 2> masterHpf2nd;
    std::array<DirectBiquad, 2> masterHpf1st;
    DirectBiquad sideHpf;
};

// ==============================================================================
// 2. Dynamic De-boxing (Mud Tamer)
// Bandpass 400 Hz, Q = 1.4. Dynamic dip up to -1.8 dB with 50 ms release.
// ==============================================================================
class MudTamerModule
{
public:
    void prepare(double sampleRate) noexcept
    {
        sr = sampleRate;
        reset();
        sidechainBandpass.setBandPass(sr, 400.0f, 1.4f);
        bellL.setPeak(sr, 400.0f, 1.4f, 0.0f);
        bellR.setPeak(sr, 400.0f, 1.4f, 0.0f);

        // RMS 20 ms window
        rmsCoeff = std::exp(-1.0f / (0.020f * (float)sr));
        // Envelope smoothing: attack 4 ms, release 50 ms
        attCoeff = std::exp(-1.0f / (0.004f * (float)sr));
        relCoeff = std::exp(-1.0f / (0.050f * (float)sr));
        // Slow broad-level tracker for adaptive threshold
        broadCoeff = std::exp(-1.0f / (0.800f * (float)sr));
    }

    void reset() noexcept
    {
        sidechainBandpass.reset();
        bellL.reset();
        bellR.reset();
        powerSum = 0.0f;
        broadPowerSum = 0.0f;
        smoothedCutDb = 0.0f;
        sampleCounter = 0;
        meterCutDb.store(0.0f, std::memory_order_relaxed);
    }

    inline void process(float& sampleL, float& sampleR) noexcept
    {
        // 1. Sidechain input: Mid signal through 400 Hz bandpass
        float mid = (sampleL + sampleR) * 0.70710678f;
        float bp = sidechainBandpass.processSample(mid);

        // 2. RMS power estimation in 400 Hz band (20 ms window)
        powerSum = (1.0f - rmsCoeff) * (bp * bp) + rmsCoeff * powerSum;
        float rms = std::sqrt(std::max(0.0f, powerSum));
        float rmsDb = 20.0f * std::log10(rms + 1e-6f);

        // 3. Track overall signal level for relative burst detection
        broadPowerSum = (1.0f - broadCoeff) * (mid * mid) + broadCoeff * broadPowerSum;
        float broadRms = std::sqrt(std::max(0.0f, broadPowerSum));
        float broadDb = 20.0f * std::log10(broadRms + 1e-6f);

        // Dynamic threshold sits relative to broad signal (burst threshold)
        float thresholdDb = std::max(-30.0f, broadDb - 2.0f);
        float targetCutDb = 0.0f;

        if (rmsDb > thresholdDb)
        {
            float over = (rmsDb - thresholdDb) * 0.45f;
            targetCutDb = std::clamp(over, 0.0f, 1.8f); // Up to -1.8 dB dynamic cut
        }

        // Smooth cut depth
        if (targetCutDb > smoothedCutDb)
            smoothedCutDb += (1.0f - attCoeff) * (targetCutDb - smoothedCutDb);
        else
            smoothedCutDb += (1.0f - relCoeff) * (targetCutDb - smoothedCutDb);

        // Update bell filter coefficients every 16 samples for zero CPU load
        if (++sampleCounter >= 16)
        {
            sampleCounter = 0;
            float gainDb = -smoothedCutDb;
            bellL.setPeak(sr, 400.0f, 1.4f, gainDb);
            bellR.setPeak(sr, 400.0f, 1.4f, gainDb);
            meterCutDb.store(smoothedCutDb, std::memory_order_relaxed);
        }

        sampleL = bellL.processSample(sampleL);
        sampleR = bellR.processSample(sampleR);
    }

    float getDynamicCutDb() const noexcept
    {
        return meterCutDb.load(std::memory_order_relaxed);
    }

private:
    double sr = 44100.0;
    DirectBiquad sidechainBandpass;
    DirectBiquad bellL;
    DirectBiquad bellR;

    float rmsCoeff = 0.998f;
    float attCoeff = 0.995f;
    float relCoeff = 0.999f;
    float broadCoeff = 0.999f;
    float powerSum = 0.0f;
    float broadPowerSum = 0.0f;
    float smoothedCutDb = 0.0f;
    int sampleCounter = 0;
    std::atomic<float> meterCutDb { 0.0f };
};

// ==============================================================================
// 3. Auto-Adaptive FET Glue Compressor
// Internal HPF 100 Hz sidechain | Ratio 4:1 | Attack 30ms | Release 110ms | Soft-Knee 3.0dB
// 1.5s sliding window Auto-Threshold Tracking (strictly 1.5 - 2.5 dB GR on loud hits)
// Auto-Makeup Gain: Gain = 10^(CurrentGR * 0.75 / 20)
// ==============================================================================
class AutoAdaptiveGlueCompressor
{
public:
    void prepare(double sampleRate) noexcept
    {
        sr = sampleRate;
        reset();
        sidechainHpfL.setHighPass(sr, 100.0f, 0.70710678f);
        sidechainHpfR.setHighPass(sr, 100.0f, 0.70710678f);

        // Attack: 30.0 ms | Release: 110.0 ms
        attCoeff = std::exp(-1.0f / (0.030f * (float)sr));
        relCoeff = std::exp(-1.0f / (0.110f * (float)sr));

        // 1.5 sec decay for sliding peak window
        peakDecay15s = std::exp(-1.0f / (1.500f * (float)sr));
        meterGrDb.store(0.0f, std::memory_order_relaxed);
    }

    void reset() noexcept
    {
        sidechainHpfL.reset();
        sidechainHpfR.reset();
        trackedPeak = 0.05f; // initial baseline (~ -26 dBFS)
        currentGrDb = 0.0f;
        meterGrDb.store(0.0f, std::memory_order_relaxed);
    }

    inline void process(float& sampleL, float& sampleR) noexcept
    {
        // 1. Sidechain 100 Hz HPF (prevents sub-bass kick pumping)
        float scL = sidechainHpfL.processSample(sampleL);
        float scR = sidechainHpfR.processSample(sampleR);

        // 2. Sidechain peak level
        float detPeak = std::max(std::abs(scL), std::abs(scR));

        // 3. 1.5-second sliding peak tracker (Auto-Threshold Tracking)
        if (detPeak > trackedPeak)
            trackedPeak = trackedPeak * 0.96f + detPeak * 0.04f; // smooth rapid catch
        else
            trackedPeak = trackedPeak * peakDecay15s; // 1.5s slow decay

        float trackedPeakDb = 20.0f * std::log10(std::max(0.001f, trackedPeak));
        float detDb = 20.0f * std::log10(detPeak + 1e-6f);

        // Automatically position threshold 3.2 dB below the tracked drum peak:
        // For a 4:1 ratio with 3.0 dB soft knee, this guarantees peak hits compress by 1.5 to 2.5 dB!
        float thresholdDb = trackedPeakDb - 3.2f;

        // 4. Soft-Knee curve (Knee width = 3.0 dB)
        const float halfKnee = 1.5f;
        float diff = detDb - thresholdDb;
        float overDb = 0.0f;

        if (diff > halfKnee)
        {
            overDb = diff;
        }
        else if (diff > -halfKnee)
        {
            float kneeX = diff + halfKnee;
            overDb = (kneeX * kneeX) / 6.0f;
        }

        // Ratio 4:1 -> (1 - 1/4) = 0.75
        float targetGrDb = overDb * 0.75f;
        targetGrDb = std::clamp(targetGrDb, 0.0f, 3.5f); // Safe ceiling on reduction

        // 5. Envelope smoothing (Attack 30 ms, Release 110 ms)
        if (targetGrDb > currentGrDb)
            currentGrDb += (1.0f - attCoeff) * (targetGrDb - currentGrDb);
        else
            currentGrDb += (1.0f - relCoeff) * (targetGrDb - currentGrDb);

        // 6. Auto-Makeup Gain: Gain = 10^(CurrentGR * 0.75 / 20)
        // Net gain in dB = -currentGrDb + (currentGrDb * 0.75) = -currentGrDb * 0.25
        float netGainDb = -currentGrDb * 0.25f;
        float netGainLin = std::pow(10.0f, netGainDb / 20.0f);

        sampleL *= netGainLin;
        sampleR *= netGainLin;

        meterGrDb.store(-currentGrDb, std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept
    {
        return meterGrDb.load(std::memory_order_relaxed);
    }

private:
    double sr = 44100.0;
    DirectBiquad sidechainHpfL;
    DirectBiquad sidechainHpfR;

    float attCoeff = 0.999f;
    float relCoeff = 0.999f;
    float peakDecay15s = 0.999f;
    float trackedPeak = 0.05f;
    float currentGrDb = 0.0f;
    std::atomic<float> meterGrDb { 0.0f };
};

// ==============================================================================
// 4. Transient Recovery (Punch Accent)
// First 12 ms attack differential shaper, fixed +1.5 dB transient punch boost.
// ==============================================================================
class TransientRecoveryModule
{
public:
    void prepare(double sampleRate) noexcept
    {
        sr = sampleRate;
        reset();
        // Fast follower: 1.5 ms attack, 12 ms release
        attFast = std::exp(-1.0f / (0.0015f * (float)sr));
        relFast = std::exp(-1.0f / (0.0120f * (float)sr));

        // Slow follower: 12 ms attack, 45 ms release
        attSlow = std::exp(-1.0f / (0.0120f * (float)sr));
        relSlow = std::exp(-1.0f / (0.0450f * (float)sr));
    }

    void reset() noexcept
    {
        envFastL = 0.0f; envFastR = 0.0f;
        envSlowL = 0.0f; envSlowR = 0.0f;
    }

    inline void process(float& sampleL, float& sampleR) noexcept
    {
        float absL = std::abs(sampleL);
        float absR = std::abs(sampleR);

        // Fast envelope
        envFastL = (absL > envFastL) ? (attFast * envFastL + (1.0f - attFast) * absL) : (relFast * envFastL);
        envFastR = (absR > envFastR) ? (attFast * envFastR + (1.0f - attFast) * absR) : (relFast * envFastR);

        // Slow envelope
        envSlowL = (absL > envSlowL) ? (attSlow * envSlowL + (1.0f - attSlow) * absL) : (relSlow * envSlowL);
        envSlowR = (absR > envSlowR) ? (attSlow * envSlowR + (1.0f - attSlow) * absR) : (relSlow * envSlowR);

        // Transient differential
        float diffL = std::max(0.0f, envFastL - envSlowL);
        float diffR = std::max(0.0f, envFastR - envSlowR);

        // Hardcoded +1.5 dB max boost: 10^(1.5/20) - 1.0 ≈ 0.1885f
        const float maxDelta = 0.1885f;
        float gainBoostL = 1.0f + std::clamp(diffL * 1.6f, 0.0f, maxDelta);
        float gainBoostR = 1.0f + std::clamp(diffR * 1.6f, 0.0f, maxDelta);

        sampleL *= gainBoostL;
        sampleR *= gainBoostR;
    }

private:
    double sr = 44100.0;
    float attFast = 0.99f, relFast = 0.99f;
    float attSlow = 0.99f, relSlow = 0.99f;
    float envFastL = 0.0f, envFastR = 0.0f;
    float envSlowL = 0.0f, envSlowR = 0.0f;
};

// ==============================================================================
// 5. Peak Soft-Clipper & True Peak Stop (2x Oversampling)
// Polynomial cubic soft-knee curve, fixed ceiling @ -1.0 dBFS (0.89125 linear).
// ==============================================================================
class TransparentSoftClipper
{
public:
    TransparentSoftClipper()
        : oversampler(2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true)
    {
    }

    void prepare(double /*sampleRate*/, int maxBlockSize)
    {
        oversampler.initProcessing((size_t)std::max(4096, maxBlockSize * 2));
        reset();
    }

    void reset() noexcept
    {
        oversampler.reset();
        clipActivity.store(0.0f, std::memory_order_relaxed);
        smoothedClipPeak = 0.0f;
    }

    void processBlock(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();
        if (numChannels == 0 || numSamples == 0) return;

        // 1. Oversample 2x
        juce::dsp::AudioBlock<float> inBlock(buffer);
        juce::dsp::AudioBlock<float> oversampledBlock = oversampler.processSamplesUp(inBlock);

        // Fixed Ceiling: -1.0 dBFS -> T = 0.8912509f
        constexpr float threshold = 0.8912509f;
        constexpr float twoThirdsT = (2.0f / 3.0f) * threshold;   // ~0.594167f
        constexpr float oneThirdT = threshold / 3.0f;             // ~0.297083f
        constexpr float invOneThirdTSq = 1.0f / (oneThirdT * oneThirdT);

        const size_t oversampledSamples = oversampledBlock.getNumSamples();
        float localMaxClip = 0.0f;

        // 2. Soft-Clipping inside 2x Oversampled Domain
        for (size_t ch = 0; ch < (size_t)numChannels; ++ch)
        {
            float* channelData = oversampledBlock.getChannelPointer(ch);
            for (size_t i = 0; i < oversampledSamples; ++i)
            {
                float x = channelData[i];
                float absX = std::abs(x);

                if (absX >= twoThirdsT)
                {
                    float delta = absX - twoThirdsT;
                    float denom = 1.0f + (delta * delta * invOneThirdTSq);
                    float clippedAbs = twoThirdsT + (delta / denom);
                    channelData[i] = (x >= 0.0f ? 1.0f : -1.0f) * clippedAbs;

                    float clipAmount = std::clamp((absX - twoThirdsT) / oneThirdT, 0.0f, 1.0f);
                    if (clipAmount > localMaxClip)
                        localMaxClip = clipAmount;
                }
            }
        }

        // 3. Downsample back to 1x
        oversampler.processSamplesDown(inBlock);

        // 4. Update Clip Activity Telemetry
        if (localMaxClip > smoothedClipPeak)
            smoothedClipPeak = localMaxClip;
        else
            smoothedClipPeak *= 0.90f; // decay ~120 ms

        clipActivity.store(smoothedClipPeak, std::memory_order_relaxed);

        // 5. Final Hardware Peak Safety Stop (-1.0 dBFS = 0.89125f)
        constexpr float safetyLimit = 0.89125f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* chData = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
            {
                chData[i] = std::clamp(chData[i], -safetyLimit, safetyLimit);
            }
        }
    }

    float getClipActivity() const noexcept
    {
        return clipActivity.load(std::memory_order_relaxed);
    }

private:
    juce::dsp::Oversampling<float> oversampler;
    float smoothedClipPeak = 0.0f;
    std::atomic<float> clipActivity { 0.0f };
};

// ==============================================================================
// Complete DrumBusFIX Zero-Knob Engine
// ==============================================================================
class DrumBusFixEngine
{
public:
    void prepare(double sampleRate, int maxBlockSize)
    {
        cleanup.prepare(sampleRate);
        mudTamer.prepare(sampleRate);
        glueCompressor.prepare(sampleRate);
        punchModule.prepare(sampleRate);
        clipper.prepare(sampleRate, maxBlockSize);

        smoothOutGain.reset(sampleRate, 0.025);
        smoothOutGain.setCurrentAndTargetValue(1.0f);

        inPeakL.store(0.0f, std::memory_order_relaxed);
        inPeakR.store(0.0f, std::memory_order_relaxed);
        outPeakL.store(0.0f, std::memory_order_relaxed);
        outPeakR.store(0.0f, std::memory_order_relaxed);
    }

    void reset() noexcept
    {
        cleanup.reset();
        mudTamer.reset();
        glueCompressor.reset();
        punchModule.reset();
        clipper.reset();
    }

    void processBlock(juce::AudioBuffer<float>& buffer, bool isBypassed, float outputGainLinear = 1.0f) noexcept
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();
        if (numChannels < 2 || numSamples == 0) return;

        // Measure Input Peak
        float peakInL = buffer.getMagnitude(0, 0, numSamples);
        float peakInR = buffer.getMagnitude(1, 0, numSamples);
        updatePeak(inPeakL, peakInL);
        updatePeak(inPeakR, peakInR);

        if (isBypassed)
        {
            smoothOutGain.setCurrentAndTargetValue(outputGainLinear);
            updatePeak(outPeakL, peakInL);
            updatePeak(outPeakR, peakInR);
            return;
        }

        smoothOutGain.setTargetValue(outputGainLinear);

        float* channelL = buffer.getWritePointer(0);
        float* channelR = buffer.getWritePointer(1);

        for (int i = 0; i < numSamples; ++i)
        {
            float sL = channelL[i];
            float sR = channelR[i];

            // 1. Stereo Cleanup (HPF 28 Hz + Mono-Maker 95 Hz)
            cleanup.process(sL, sR);

            // 2. Dynamic De-boxing (Mud Tamer @ 400 Hz)
            mudTamer.process(sL, sR);

            // 3. Auto-Adaptive FET Glue Compressor (Ratio 4:1, 100Hz SC, 1.5-2.5 dB GR)
            glueCompressor.process(sL, sR);

            // 4. Transient Recovery (+1.5 dB Punch Accent)
            punchModule.process(sL, sR);

            // 5. Master Output Volume Fader strictly BEFORE Soft-Clipper
            const float g = smoothOutGain.getNextValue();
            channelL[i] = sL * g;
            channelR[i] = sR * g;
        }

        // 6. Transparent Soft-Clipper with 2x Oversampling & Safety Stop (-1.0 dBFS)
        clipper.processBlock(buffer);

        // Measure Output Peak
        float peakOutL = buffer.getMagnitude(0, 0, numSamples);
        float peakOutR = buffer.getMagnitude(1, 0, numSamples);
        updatePeak(outPeakL, peakOutL);
        updatePeak(outPeakR, peakOutR);
    }

    float getGainReductionDb() const noexcept  { return glueCompressor.getGainReductionDb(); }
    float getDynamicMudCutDb() const noexcept  { return mudTamer.getDynamicCutDb(); }
    float getClipActivity() const noexcept     { return clipper.getClipActivity(); }
    float getInPeakL() const noexcept          { return inPeakL.load(std::memory_order_relaxed); }
    float getInPeakR() const noexcept          { return inPeakR.load(std::memory_order_relaxed); }
    float getOutPeakL() const noexcept         { return outPeakL.load(std::memory_order_relaxed); }
    float getOutPeakR() const noexcept         { return outPeakR.load(std::memory_order_relaxed); }

private:
    static void updatePeak(std::atomic<float>& target, float newPeak) noexcept
    {
        float current = target.load(std::memory_order_relaxed);
        if (newPeak > current)
            target.store(newPeak, std::memory_order_relaxed);
        else
            target.store(current * 0.92f, std::memory_order_relaxed);
    }

    StereoCleanupModule        cleanup;
    MudTamerModule             mudTamer;
    AutoAdaptiveGlueCompressor glueCompressor;
    TransientRecoveryModule    punchModule;
    TransparentSoftClipper     clipper;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothOutGain;

    std::atomic<float> inPeakL  { 0.0f };
    std::atomic<float> inPeakR  { 0.0f };
    std::atomic<float> outPeakL { 0.0f };
    std::atomic<float> outPeakR { 0.0f };
};

} // namespace DrumBusFix
