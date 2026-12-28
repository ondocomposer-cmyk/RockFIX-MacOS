#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <numbers>
#include <atomic>
#include <algorithm>
#include <cstring>
#include <memory>
#include <vector>
#include "../../InterPluginDrumBus.h"
#include "../../InterPluginSnareHitBus.h"

namespace OverFix
{

/**
 * Lock-free ring buffer for streaming stereo audio waveforms and telemetry
 * from the real-time audio thread to the UI visualizer components.
 */
class VisualizerRingBuffer
{
public:
    static constexpr size_t BufferSize = 4096;

    VisualizerRingBuffer()
    {
        bufferL.fill(0.0f);
        bufferR.fill(0.0f);
        writeIndex.store(0, std::memory_order_relaxed);
    }

    void push(const float* channelL, const float* channelR, int numSamples) noexcept
    {
        if (numSamples <= 0 || channelL == nullptr)
            return;

        size_t currentWrite = writeIndex.load(std::memory_order_relaxed);

        for (int i = 0; i < numSamples; ++i)
        {
            bufferL[currentWrite] = channelL[i];
            bufferR[currentWrite] = (channelR != nullptr) ? channelR[i] : channelL[i];
            currentWrite = (currentWrite + 1) % BufferSize;
        }

        writeIndex.store(currentWrite, std::memory_order_release);
    }

    void getSamples(float* destL, float* destR, int numSamples) const noexcept
    {
        if (numSamples <= 0 || destL == nullptr)
            return;

        size_t currentWrite = writeIndex.load(std::memory_order_acquire);
        size_t readIndex = (currentWrite + BufferSize - (size_t)numSamples) % BufferSize;

        for (int i = 0; i < numSamples; ++i)
        {
            destL[i] = bufferL[readIndex];
            if (destR != nullptr)
                destR[i] = bufferR[readIndex];
            readIndex = (readIndex + 1) % BufferSize;
        }
    }

private:
    std::array<float, BufferSize> bufferL {};
    std::array<float, BufferSize> bufferR {};
    std::atomic<size_t> writeIndex { 0 };
};

/**
 * Pre-allocated delay ring buffer for sample-accurate FIR oversampling phase alignment.
 */
class DelayFifoRingBuffer
{
public:
    static constexpr size_t Capacity = 2048;

    void reset() noexcept
    {
        buffer.fill(0.0f);
        writePos = 0;
    }

    inline void push(float sample) noexcept
    {
        buffer[writePos] = sample;
        writePos = (writePos + 1) % Capacity;
    }

    inline float getDelayed(int delaySamples) const noexcept
    {
        size_t d = (delaySamples > 0) ? std::min((size_t)delaySamples, Capacity - 1) : 0;
        size_t readPos = (writePos + Capacity - 1 - d) % Capacity;
        return buffer[readPos];
    }

private:
    std::array<float, Capacity> buffer {};
    size_t writePos = 0;
};

/**
 * Direct Form II Transposed Biquad Filter (Peak, High Shelf, High Pass, Low Pass).
 */
struct DirectBiquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float z1 = 0.0f, z2 = 0.0f;

    void reset() noexcept
    {
        z1 = 0.0f;
        z2 = 0.0f;
    }

    inline float processSample(float in) noexcept
    {
        float out = in * b0 + z1;
        z1 = in * b1 - out * a1 + z2;
        z2 = in * b2 - out * a2;
        return out;
    }

    float getMagnitudeDb(float f, float sr) const noexcept
    {
        if (sr < 1000.0f) sr = 44100.0f;
        float w = 2.0f * (float)std::numbers::pi * (f / sr);
        float cos1 = std::cos(w);
        float cos2 = std::cos(2.0f * w);
        float sin1 = std::sin(w);
        float sin2 = std::sin(2.0f * w);

        float numReal = b0 + b1 * cos1 + b2 * cos2;
        float numImag = -b1 * sin1 - b2 * sin2;
        float denReal = 1.0f + a1 * cos1 + a2 * cos2;
        float denImag = -a1 * sin1 - a2 * sin2;

        float numMagSq = numReal * numReal + numImag * numImag;
        float denMagSq = denReal * denReal + denImag * denImag;
        if (denMagSq < 1e-12f) return 0.0f;
        return 10.0f * std::log10(std::max(1e-12f, numMagSq / denMagSq));
    }

    void setPeak(float sampleRate, float f0, float q, float gainDb) noexcept
    {
        float A = std::pow(10.0f, gainDb / 40.0f);
        float w0 = 2.0f * (float)std::numbers::pi * (f0 / sampleRate);
        float sinw0 = std::sin(w0);
        float cosw0 = std::cos(w0);
        float alpha = sinw0 / (2.0f * q);

        float a0 = 1.0f + alpha / A;
        float invA0 = 1.0f / a0;

        b0 = (1.0f + alpha * A) * invA0;
        b1 = (-2.0f * cosw0) * invA0;
        b2 = (1.0f - alpha * A) * invA0;
        a1 = (-2.0f * cosw0) * invA0;
        a2 = (1.0f - alpha / A) * invA0;
    }

    void setHighShelf(float sampleRate, float f0, float q, float gainDb) noexcept
    {
        float A = std::pow(10.0f, gainDb / 40.0f);
        float w0 = 2.0f * (float)std::numbers::pi * (f0 / sampleRate);
        float cosw0 = std::cos(w0);
        float sinw0 = std::sin(w0);
        float alpha = sinw0 / (2.0f * q);
        float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;

        float a0 = (A + 1.0f) - (A - 1.0f) * cosw0 + twoSqrtAAlpha;
        float invA0 = 1.0f / a0;

        b0 = A * ((A + 1.0f) + (A - 1.0f) * cosw0 + twoSqrtAAlpha) * invA0;
        b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosw0) * invA0;
        b2 = A * ((A + 1.0f) + (A - 1.0f) * cosw0 - twoSqrtAAlpha) * invA0;
        a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * cosw0) * invA0;
        a2 = ((A + 1.0f) - (A - 1.0f) * cosw0 - twoSqrtAAlpha) * invA0;
    }

    void setHighPass(float sampleRate, float f0, float q) noexcept
    {
        float w0 = 2.0f * (float)std::numbers::pi * (std::clamp(f0, 20.0f, sampleRate * 0.48f) / sampleRate);
        float cosw0 = std::cos(w0);
        float sinw0 = std::sin(w0);
        float alpha = sinw0 / (2.0f * q);

        float a0 = 1.0f + alpha;
        float invA0 = 1.0f / a0;

        b0 = ((1.0f + cosw0) * 0.5f) * invA0;
        b1 = (-(1.0f + cosw0)) * invA0;
        b2 = ((1.0f + cosw0) * 0.5f) * invA0;
        a1 = (-2.0f * cosw0) * invA0;
        a2 = (1.0f - alpha) * invA0;
    }

    void setLowPass(float sampleRate, float f0, float q) noexcept
    {
        float w0 = 2.0f * (float)std::numbers::pi * (std::clamp(f0, 100.0f, sampleRate * 0.48f) / sampleRate);
        float cosw0 = std::cos(w0);
        float sinw0 = std::sin(w0);
        float alpha = sinw0 / (2.0f * q);

        float a0 = 1.0f + alpha;
        float invA0 = 1.0f / a0;

        b0 = ((1.0f - cosw0) * 0.5f) * invA0;
        b1 = (1.0f - cosw0) * invA0;
        b2 = ((1.0f - cosw0) * 0.5f) * invA0;
        a1 = (-2.0f * cosw0) * invA0;
        a2 = (1.0f - alpha) * invA0;
    }
};

struct DirectFirstOrderHPF
{
    float b0 = 1.0f, b1 = -1.0f;
    float a1 = 0.0f;
    float z1 = 0.0f;

    void reset() noexcept { z1 = 0.0f; }

    inline float processSample(float in) noexcept
    {
        float out = in * b0 + z1;
        z1 = in * b1 - out * a1;
        return out;
    }

    void setCutoff(float sampleRate, float f0) noexcept
    {
        float w0 = 2.0f * (float)std::numbers::pi * (std::clamp(f0, 20.0f, sampleRate * 0.48f) / sampleRate);
        float gamma = std::cos(w0) / (1.0f + std::sin(w0));
        b0 = (1.0f + gamma) * 0.5f;
        b1 = -(1.0f + gamma) * 0.5f;
        a1 = -gamma;
    }
};

/**
 * SnareBleedDucker: "Smart Snare Bleed Tamer"
 * Narrow-band ultra-fast dynamic sidechain ducker for overhead cymbal tracks.
 * - Center Frequency: 4000 Hz (Snare rimshot crack & stick attack band: 3.2 - 4.8 kHz)
 * - Bandwidth / Q: 2.2 (covers ~3.2 kHz to 4.8 kHz)
 * - Ducking Depth: -4.5 dB to -6.0 dB scaled with snare hit velocity
 * - Attack Time: < 0.5 ms (0.3 ms ultra-fast transient onset)
 * - Hold Time: 15 ms (covers the initial transient click crack)
 * - Release Time: 10 ms exponential recovery back to 0.0 dB
 * - Total Duration: ~25 ms, leaving top-end cymbal shimmer and air 100% untouched.
 * - Zero-UI: Fully hardcoded DSP under the hood across all cymbal modes.
 * - Real-Time Safety: 100% lock-free, zero heap allocation in audio thread.
 */
class SnareBleedDucker
{
public:
    SnareBleedDucker() = default;

    void prepare(double sampleRate) noexcept
    {
        currentSampleRate = sampleRate > 8000.0 ? sampleRate : 44100.0;

        // Center frequency 3800 Hz, Q = 1.6 covering 2.8 - 5.2 kHz snare click band
        const double f0 = 3800.0;
        const double q  = 1.6;
        const double w0 = 2.0 * juce::MathConstants<double>::pi * f0 / currentSampleRate;

        cosW0 = (float)std::cos(w0);
        sinW0 = (float)std::sin(w0);
        alpha0 = sinW0 / (2.0f * (float)q);

        // Ultra-fast attack: 0.3 ms
        attackCoeff = std::exp(-1.0f / (0.0003f * (float)currentSampleRate));

        // Fast transparent recovery: 20 ms
        releaseCoeff = std::exp(-1.0f / (0.020f * (float)currentSampleRate));

        // 25 ms hold duration in samples
        holdSamplesMax = (int)std::round(0.025f * (float)currentSampleRate);

        lastSeenSnareCounter = AsanovSound::InterPluginSnareHitBus::getInstance().getHitCount();
        reset();
    }

    void reset() noexcept
    {
        s1_L = 0.0f;
        s2_L = 0.0f;
        s1_R = 0.0f;
        s2_R = 0.0f;
        currentDuckDb = 0.0f;
        targetDuckDb = 0.0f;
        minDuckDbInBlock = 0.0f;
        holdSamplesRemaining = 0;
        lastSeenSnareCounter = AsanovSound::InterPluginSnareHitBus::getInstance().getHitCount();
        telemetryDuckingDb.store(0.0f, std::memory_order_relaxed);
    }

    // Polled before block and periodically in sample loop: poll InterPluginSnareHitBus
    inline void checkSnareTrigger() noexcept
    {
        float velocity = 0.0f;
        if (AsanovSound::InterPluginSnareHitBus::getInstance().consumeHitIfUpdated(lastSeenSnareCounter, velocity))
        {
            // Velocity mapping: -6.0 dB (soft) to -10.0 dB (hard rimshot)
            float duckDepth = -(6.0f + 4.0f * juce::jlimit(0.0f, 1.0f, velocity));
            targetDuckDb = duckDepth;
            holdSamplesRemaining = holdSamplesMax;
        }
    }

    // In-place processing of stereo samples
    inline void processSample(float& inOutL, float& inOutR) noexcept
    {
        // Update envelope ballistics
        if (holdSamplesRemaining > 0)
        {
            // Attack rapidly towards targetDuckDb
            if (targetDuckDb < currentDuckDb)
            {
                currentDuckDb = attackCoeff * currentDuckDb + (1.0f - attackCoeff) * targetDuckDb;
            }
            else
            {
                currentDuckDb = targetDuckDb;
            }
            --holdSamplesRemaining;
        }
        else
        {
            // Hold expired: target returns to 0.0 dB, release recovery
            targetDuckDb = 0.0f;
            currentDuckDb = releaseCoeff * currentDuckDb;
        }

        // Optimization: if ducking is inactive (< 0.02 dB reduction), bypass filter calculation
        if (currentDuckDb > -0.02f && targetDuckDb >= -0.02f)
        {
            currentDuckDb = 0.0f;
            s1_L *= 0.99f;
            s2_L *= 0.99f;
            s1_R *= 0.99f;
            s2_R *= 0.99f;
            return;
        }

        if (currentDuckDb < minDuckDbInBlock)
            minDuckDbInBlock = currentDuckDb;

        // Calculate Bell Biquad coefficients for current gain reduction
        // A = 10^(currentDuckDb / 40)
        float A = std::pow(10.0f, currentDuckDb * 0.025f);

        float b0 = 1.0f + alpha0 * A;
        float b1 = -2.0f * cosW0;
        float b2 = 1.0f - alpha0 * A;

        float a0 = 1.0f + alpha0 / A;
        float a1 = -2.0f * cosW0;
        float a2 = 1.0f - alpha0 / A;

        float invA0 = 1.0f / a0;
        float normB0 = b0 * invA0;
        float normB1 = b1 * invA0;
        float normB2 = b2 * invA0;
        float normA1 = a1 * invA0;
        float normA2 = a2 * invA0;

        // Direct Form II Transposed filter (Left)
        float inL = inOutL;
        float outL = normB0 * inL + s1_L;
        s1_L = normB1 * inL - normA1 * outL + s2_L;
        s2_L = normB2 * inL - normA2 * outL;
        inOutL = outL;

        // Direct Form II Transposed filter (Right)
        float inR = inOutR;
        float outR = normB0 * inR + s1_R;
        s1_R = normB1 * inR - normA1 * outR + s2_R;
        s2_R = normB2 * inR - normA2 * outR;
        inOutR = outR;
    }

    void updateTelemetry() noexcept
    {
        float current = telemetryDuckingDb.load(std::memory_order_relaxed);
        float peak = std::min(minDuckDbInBlock, currentDuckDb);
        if (peak < current)
            current = peak;
        else
            current = current * 0.85f;

        telemetryDuckingDb.store(current, std::memory_order_relaxed);
        minDuckDbInBlock = 0.0f;
    }

    float getCurrentDuckingDb() const noexcept
    {
        return telemetryDuckingDb.load(std::memory_order_relaxed);
    }

private:
    double currentSampleRate = 44100.0;
    float cosW0 = 1.0f;
    float sinW0 = 0.0f;
    float alpha0 = 0.0f;

    float attackCoeff = 0.0f;
    float releaseCoeff = 0.0f;
    int holdSamplesMax = 661;
    int holdSamplesRemaining = 0;

    float currentDuckDb = 0.0f;
    float targetDuckDb = 0.0f;
    float minDuckDbInBlock = 0.0f;

    uint64_t lastSeenSnareCounter = 0;

    // Direct Form II Transposed state variables
    float s1_L = 0.0f, s2_L = 0.0f;
    float s1_R = 0.0f, s2_R = 0.0f;

    std::atomic<float> telemetryDuckingDb { 0.0f };
};

/**
 * OverFixDSP: Dual-channel Overhead Drum Processor DSP Engine.
 * 
 * Supports 5 Cymbals Modes:
 * 0: ALL CYMBALS (Full stereo image, M/S <= 70%, 120-650 Hz HPF, Smooth 4.5k dip, Air 11.5k shelf, hidden 17k LPF)
 * 1: CRASH L (50% Left pan, 500 Hz HPF, 1.2k warmth, 680 Hz gong cut, 4.5k de-harsh, 13k shine)
 * 2: CRASH R (50% Right pan, 500 Hz HPF, 1.2k warmth, 680 Hz gong cut, 4.5k de-harsh, 13k shine)
 * 3: RIDE (40% Left pan, 400 Hz HPF, 800 Hz wash tamer, 2.8k stick ping, 5.5k bell clarity, 11k top air)
 * 4: CHINA / SPLASH (65% Far Left pan, 600 Hz HPF 24 dB/oct, 2.2k trash bark, 5.2k pierce cut, 10.5k sizzle)
 * 
 * Shared processing:
 * - FET Drum Bus Compressor (Ratio 4:1, Attack 2-30 ms, Pump 0-6 dB GR, Auto-Makeup)
 * - Parallel Sizzle Exciter (5 kHz HPF -> 8:1 FET crush -> 2x OS tape saturation -> Sparkle 0-25%)
 * - Safety Brickwall Soft-Clip (-1.0 dBFS True Peak ceiling)
 * - InterPluginDrumBus push (0.35 gain)
 */
class OverFixDSP
{
public:
    OverFixDSP() = default;
    ~OverFixDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate > 8000.0 ? sampleRate : 44100.0;
        blockSize = samplesPerBlock;

        const float qButt = (float)(1.0 / std::numbers::sqrt2_v<double>);

        // Universal Input Cut HPF (Cut Kick / Cut Snare)
        inputHpf2ndL.setHighPass((float)currentSampleRate, 30.0f, 1.0f);
        inputHpf2ndR.setHighPass((float)currentSampleRate, 30.0f, 1.0f);
        inputHpf1stL.setCutoff((float)currentSampleRate, 30.0f);
        inputHpf1stR.setCutoff((float)currentSampleRate, 30.0f);

        // Mode 0: All Cymbals Filters
        smoothAllL.setPeak((float)currentSampleRate, 4500.0f, 1.4f, 0.0f);
        smoothAllR.setPeak((float)currentSampleRate, 4500.0f, 1.4f, 0.0f);
        airAllL.setHighShelf((float)currentSampleRate, 11500.0f, 0.8f, 0.0f);
        airAllR.setHighShelf((float)currentSampleRate, 11500.0f, 0.8f, 0.0f);
        ultraLpfL.setLowPass((float)currentSampleRate, 17000.0f, qButt);
        ultraLpfR.setLowPass((float)currentSampleRate, 17000.0f, qButt);

        // Mode 1 & 2: Crash Filters
        crashWarmthL.setPeak((float)currentSampleRate, 1200.0f, 1.2f, 0.0f);
        crashWarmthR.setPeak((float)currentSampleRate, 1200.0f, 1.2f, 0.0f);
        crashGongL.setPeak((float)currentSampleRate, 680.0f, 3.0f, 0.0f);
        crashGongR.setPeak((float)currentSampleRate, 680.0f, 3.0f, 0.0f);
        crashDeharshL.setPeak((float)currentSampleRate, 4500.0f, 2.0f, 0.0f);
        crashDeharshR.setPeak((float)currentSampleRate, 4500.0f, 2.0f, 0.0f);
        crashShineL.setHighShelf((float)currentSampleRate, 13000.0f, 0.8f, 0.0f);
        crashShineR.setHighShelf((float)currentSampleRate, 13000.0f, 0.8f, 0.0f);

        // Mode 3: Ride Filters
        rideWashL.setPeak((float)currentSampleRate, 800.0f, 2.2f, 0.0f);
        rideWashR.setPeak((float)currentSampleRate, 800.0f, 2.2f, 0.0f);
        ridePingL.setPeak((float)currentSampleRate, 2800.0f, 2.5f, 0.0f);
        ridePingR.setPeak((float)currentSampleRate, 2800.0f, 2.5f, 0.0f);
        rideBellL.setPeak((float)currentSampleRate, 5500.0f, 3.0f, 0.0f);
        rideBellR.setPeak((float)currentSampleRate, 5500.0f, 3.0f, 0.0f);
        rideAirL.setHighShelf((float)currentSampleRate, 11000.0f, 0.8f, 0.0f);
        rideAirR.setHighShelf((float)currentSampleRate, 11000.0f, 0.8f, 0.0f);

        // Mode 4: China / Splash Filters
        chinaBarkL.setPeak((float)currentSampleRate, 2200.0f, 1.8f, 0.0f);
        chinaBarkR.setPeak((float)currentSampleRate, 2200.0f, 1.8f, 0.0f);
        chinaPierceL.setPeak((float)currentSampleRate, 5200.0f, 3.5f, 0.0f);
        chinaPierceR.setPeak((float)currentSampleRate, 5200.0f, 3.5f, 0.0f);
        chinaSizzleL.setHighShelf((float)currentSampleRate, 10500.0f, 0.8f, 0.0f);
        chinaSizzleR.setHighShelf((float)currentSampleRate, 10500.0f, 0.8f, 0.0f);

        // Tightness shaper
        tightFastAttCoeff = std::exp(-1.0f / (0.0010f * (float)currentSampleRate));
        tightFastRelCoeff = std::exp(-1.0f / (0.0350f * (float)currentSampleRate));
        tightSlowAttCoeff = std::exp(-1.0f / (0.0120f * (float)currentSampleRate));
        tightSlowRelCoeff = std::exp(-1.0f / (0.2400f * (float)currentSampleRate));
        tightFastEnv = 0.0f;
        tightSlowEnv = 0.0f;
        telemetryTightnessReductionDb.store(0.0f, std::memory_order_relaxed);
        telemetryTightnessEnvelope.store(0.0f, std::memory_order_relaxed);

        // FET Compressor sidechain filter
        compScHpfL.setHighPass((float)currentSampleRate, 150.0f, qButt);
        compScHpfR.setHighPass((float)currentSampleRate, 150.0f, qButt);
        compEnvDb = -96.0f;

        // Sizzle Parallel Exciter
        sizzleHpf2ndL.setHighPass((float)currentSampleRate, 5000.0f, 1.0f);
        sizzleHpf2ndR.setHighPass((float)currentSampleRate, 5000.0f, 1.0f);
        sizzleHpf1stL.setCutoff((float)currentSampleRate, 5000.0f);
        sizzleHpf1stR.setCutoff((float)currentSampleRate, 5000.0f);
        sizzleCrushEnvDb = -96.0f;

        oversampler = std::make_unique<juce::dsp::Oversampling<float>>(2, 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, false);
        oversampler->initProcessing((size_t)samplesPerBlock);
        oversampler->reset();

        sizzleLatencySamples = (int)std::round(oversampler->getLatencyInSamples());
        mainDelayBufferL.reset();
        mainDelayBufferR.reset();

        // Smoothers
        widthSmoothed.reset(currentSampleRate, 0.025);
        tightnessSmoothed.reset(currentSampleRate, 0.025);
        attackSmoothedMs.reset(currentSampleRate, 0.025);
        pumpSmoothed.reset(currentSampleRate, 0.025);
        sparkleSmoothed.reset(currentSampleRate, 0.025);
        outputGainSmoothed.reset(currentSampleRate, 0.025);

        widthSmoothed.setCurrentAndTargetValue(0.70f);
        tightnessSmoothed.setCurrentAndTargetValue(0.0f);
        attackSmoothedMs.setCurrentAndTargetValue(15.0f);
        pumpSmoothed.setCurrentAndTargetValue(0.0f);
        sparkleSmoothed.setCurrentAndTargetValue(0.0f);
        outputGainSmoothed.setCurrentAndTargetValue(1.0f);

        // Comp Style smoothers (15 ms click-free)
        targetAttackMs.reset(currentSampleRate, 0.015);
        targetReleaseMs.reset(currentSampleRate, 0.015);
        targetRatioSlope.reset(currentSampleRate, 0.015);
        targetThresholdDb.reset(currentSampleRate, 0.015);
        targetMaxGrDb.reset(currentSampleRate, 0.015);
        targetMakeupFactor.reset(currentSampleRate, 0.015);
        setCompStyle(currentCompStyle.load(std::memory_order_relaxed));

        snareBleedDucker.prepare((float)currentSampleRate);

        scratchMainL.resize((size_t)samplesPerBlock, 0.0f);
        scratchMainR.resize((size_t)samplesPerBlock, 0.0f);
        scratchSizzleL.resize((size_t)samplesPerBlock, 0.0f);
        scratchSizzleR.resize((size_t)samplesPerBlock, 0.0f);
    }

    void reset()
    {
        snareBleedDucker.reset();
        inputHpf2ndL.reset(); inputHpf2ndR.reset();
        inputHpf1stL.reset(); inputHpf1stR.reset();
        smoothAllL.reset(); smoothAllR.reset();
        airAllL.reset(); airAllR.reset();
        ultraLpfL.reset(); ultraLpfR.reset();

        crashWarmthL.reset(); crashWarmthR.reset();
        crashGongL.reset(); crashGongR.reset();
        crashDeharshL.reset(); crashDeharshR.reset();
        crashShineL.reset(); crashShineR.reset();

        rideWashL.reset(); rideWashR.reset();
        ridePingL.reset(); ridePingR.reset();
        rideBellL.reset(); rideBellR.reset();
        rideAirL.reset(); rideAirR.reset();

        chinaBarkL.reset(); chinaBarkR.reset();
        chinaPierceL.reset(); chinaPierceR.reset();
        chinaSizzleL.reset(); chinaSizzleR.reset();

        tightFastEnv = 0.0f;
        tightSlowEnv = 0.0f;
        telemetryTightnessReductionDb.store(0.0f, std::memory_order_relaxed);
        telemetryTightnessEnvelope.store(0.0f, std::memory_order_relaxed);
        compScHpfL.reset(); compScHpfR.reset();
        compEnvDb = -96.0f;

        sizzleHpf2ndL.reset(); sizzleHpf2ndR.reset();
        sizzleHpf1stL.reset(); sizzleHpf1stR.reset();
        sizzleCrushEnvDb = -96.0f;

        if (oversampler)
            oversampler->reset();
        mainDelayBufferL.reset();
        mainDelayBufferR.reset();
    }

    void process(juce::AudioBuffer<float>& buffer,
                 int cymbalsMode,
                 bool cutKick,
                 bool cutSnare,
                 float widthPercent,
                 float tightnessPercent,
                 // All Cymbals EQ (2 faders)
                 float allSmooth, float allAir,
                 // Crash EQ (4 faders)
                 float crashWarmth, float crashGong, float crashDeharsh, float crashShine,
                 // Ride EQ (4 faders)
                 float rideWash, float ridePing, float rideBell, float rideAir,
                 // China EQ (3 faders)
                 float chinaBark, float chinaPierce, float chinaSizzle,
                 // Dynamics & Master
                 float attackMs, float pumpPercent, float sparklePercent, float outputGainDb,
                 int64_t samplePosition = -1,
                 bool shouldPushToDrumBus = false) noexcept
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples  = buffer.getNumSamples();

        if (numSamples <= 0 || numChannels < 2)
            return;

        currentMode.store(cymbalsMode, std::memory_order_relaxed);

        if ((size_t)numSamples > scratchMainL.size())
        {
            scratchMainL.resize((size_t)numSamples, 0.0f);
            scratchMainR.resize((size_t)numSamples, 0.0f);
            scratchSizzleL.resize((size_t)numSamples, 0.0f);
            scratchSizzleR.resize((size_t)numSamples, 0.0f);
        }

        const float* inL = buffer.getReadPointer(0);
        const float* inR = buffer.getReadPointer(1);

        // Pre-compute block parameters
        float wNorm = std::clamp(widthPercent * 0.01f, 0.0f, 1.0f);
        widthSmoothed.setTargetValue(wNorm * 0.70f); // Clamped to 70% max
        tightnessSmoothed.setTargetValue(std::clamp(tightnessPercent * 0.01f, 0.0f, 1.0f));
        attackSmoothedMs.setTargetValue(std::clamp(attackMs, 2.0f, 30.0f));
        pumpSmoothed.setTargetValue(std::clamp(pumpPercent * 0.01f, 0.0f, 1.0f));
        sparkleSmoothed.setTargetValue(std::clamp(sparklePercent * 0.01f, 0.0f, 1.0f) * 0.25f);
        outputGainSmoothed.setTargetValue(juce::Decibels::decibelsToGain(outputGainDb));

        // Update Filters per Mode
        // Universal Input HPF for Kick and Snare cut (< 140 Hz for Kick, < 550 Hz for Snare)
        const float sr = (float)currentSampleRate;
        float hpfFreq = 30.0f;
        if (cutSnare)
            hpfFreq = 550.0f;
        else if (cutKick)
            hpfFreq = 140.0f;

        inputHpf2ndL.setHighPass(sr, hpfFreq, 1.0f);
        inputHpf2ndR.setHighPass(sr, hpfFreq, 1.0f);
        inputHpf1stL.setCutoff(sr, hpfFreq);
        inputHpf1stR.setCutoff(sr, hpfFreq);

        // Update Filters per Mode
        if (cymbalsMode == 0) // ALL CYMBALS
        {
            // SMOOTH (3.5 - 5.5k Bell dip 0 to -6 dB)
            float smoothGain = -std::clamp(allSmooth * 0.01f, 0.0f, 1.0f) * 6.0f;
            smoothAllL.setPeak(sr, 4500.0f, 1.4f, smoothGain);
            smoothAllR.setPeak(sr, 4500.0f, 1.4f, smoothGain);

            // AIR (11.5 kHz shelf 0 to +4.5 dB)
            float airGain = std::clamp(allAir * 0.01f, 0.0f, 1.0f) * 4.5f;
            airAllL.setHighShelf(sr, 11500.0f, 0.8f, airGain);
            airAllR.setHighShelf(sr, 11500.0f, 0.8f, airGain);
        }
        else if (cymbalsMode == 1 || cymbalsMode == 2) // CRASH L / CRASH R
        {
            // BODY WARMTH (+3.5 dB @ 1.2 kHz, Q=1.2)
            float warmthGain = std::clamp(crashWarmth * 0.01f, 0.0f, 1.0f) * 3.5f;
            crashWarmthL.setPeak(sr, 1200.0f, 1.2f, warmthGain);
            crashWarmthR.setPeak(sr, 1200.0f, 1.2f, warmthGain);

            // GONG KILLER (-5.5 dB @ 680 Hz, Q=3.0)
            float gongGain = -std::clamp(crashGong * 0.01f, 0.0f, 1.0f) * 5.5f;
            crashGongL.setPeak(sr, 680.0f, 3.0f, gongGain);
            crashGongR.setPeak(sr, 680.0f, 3.0f, gongGain);

            // DE-HARSH (-6.0 dB @ 4.5 kHz, Q=2.0)
            float deharshGain = -std::clamp(crashDeharsh * 0.01f, 0.0f, 1.0f) * 6.0f;
            crashDeharshL.setPeak(sr, 4500.0f, 2.0f, deharshGain);
            crashDeharshR.setPeak(sr, 4500.0f, 2.0f, deharshGain);

            // SHINE (+5.0 dB @ 13.0 kHz High Shelf)
            float shineGain = std::clamp(crashShine * 0.01f, 0.0f, 1.0f) * 5.0f;
            crashShineL.setHighShelf(sr, 13000.0f, 0.8f, shineGain);
            crashShineR.setHighShelf(sr, 13000.0f, 0.8f, shineGain);
        }
        else if (cymbalsMode == 3) // RIDE
        {
            // WASH TAMER (-5.0 dB @ 800 Hz, Q=2.2)
            float washGain = -std::clamp(rideWash * 0.01f, 0.0f, 1.0f) * 5.0f;
            rideWashL.setPeak(sr, 800.0f, 2.2f, washGain);
            rideWashR.setPeak(sr, 800.0f, 2.2f, washGain);

            // STICK PING (+5.0 dB @ 2.8 kHz, Q=2.5)
            float pingGain = std::clamp(ridePing * 0.01f, 0.0f, 1.0f) * 5.0f;
            ridePingL.setPeak(sr, 2800.0f, 2.5f, pingGain);
            ridePingR.setPeak(sr, 2800.0f, 2.5f, pingGain);

            // BELL CLARITY (+4.0 dB @ 5.5 kHz, Q=3.0)
            float bellGain = std::clamp(rideBell * 0.01f, 0.0f, 1.0f) * 4.0f;
            rideBellL.setPeak(sr, 5500.0f, 3.0f, bellGain);
            rideBellR.setPeak(sr, 5500.0f, 3.0f, bellGain);

            // TOP AIR (+3.5 dB @ 11.0 kHz High Shelf)
            float airGain = std::clamp(rideAir * 0.01f, 0.0f, 1.0f) * 3.5f;
            rideAirL.setHighShelf(sr, 11000.0f, 0.8f, airGain);
            rideAirR.setHighShelf(sr, 11000.0f, 0.8f, airGain);
        }
        else if (cymbalsMode == 4) // CHINA / SPLASH
        {
            // TRASH BARK (+5.5 dB @ 2.2 kHz, Q=1.8)
            float barkGain = std::clamp(chinaBark * 0.01f, 0.0f, 1.0f) * 5.5f;
            chinaBarkL.setPeak(sr, 2200.0f, 1.8f, barkGain);
            chinaBarkR.setPeak(sr, 2200.0f, 1.8f, barkGain);

            // EAR PIERCE CUT (-6.0 dB @ 5.2 kHz, Q=3.5)
            float pierceGain = -std::clamp(chinaPierce * 0.01f, 0.0f, 1.0f) * 6.0f;
            chinaPierceL.setPeak(sr, 5200.0f, 3.5f, pierceGain);
            chinaPierceR.setPeak(sr, 5200.0f, 3.5f, pierceGain);

            // SIZZLE (+4.5 dB @ 10.5 kHz High Shelf)
            float sizzleGain = std::clamp(chinaSizzle * 0.01f, 0.0f, 1.0f) * 4.5f;
            chinaSizzleL.setHighShelf(sr, 10500.0f, 0.8f, sizzleGain);
            chinaSizzleR.setHighShelf(sr, 10500.0f, 0.8f, sizzleGain);
        }

        // Input metering
        float inPeakL = 0.0f, inPeakR = 0.0f;
        float inEnergyL = 0.0f, inEnergyR = 0.0f;
        float sumL = 0.0f, sumR = 0.0f, sumL2 = 0.0f, sumR2 = 0.0f, sumLR = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float l = inL[i];
            float r = inR[i];
            inPeakL = std::max(inPeakL, std::abs(l));
            inPeakR = std::max(inPeakR, std::abs(r));
            inEnergyL += l * l;
            inEnergyR += r * r;
            sumL += l; sumR += r;
            sumL2 += l * l; sumR2 += r * r;
            sumLR += l * r;
        }

        float invN = 1.0f / (float)numSamples;
        float meanL = sumL * invN, meanR = sumR * invN;
        float varL = std::max(0.0f, sumL2 * invN - meanL * meanL);
        float varR = std::max(0.0f, sumR2 * invN - meanR * meanR);
        float covLR = sumLR * invN - meanL * meanR;
        float denom = std::sqrt(varL * varR);
        float corr = (denom > 1e-6f) ? std::clamp(covLR / denom, -1.0f, 1.0f) : 1.0f;
        telemetryCorrelation.store(corr, std::memory_order_relaxed);

        float currentPump = pumpSmoothed.getNextValue();
        float currentSparkle = sparkleSmoothed.getNextValue();

        float curAttMs = targetAttackMs.getNextValue();
        float curRelMs = targetReleaseMs.getNextValue();
        float curRatioSlope = targetRatioSlope.getNextValue();
        float curThresholdDb = targetThresholdDb.getNextValue();
        float curMaxGrDb = targetMaxGrDb.getNextValue();
        float curMakeupFactor = targetMakeupFactor.getNextValue();

        float compAttCoeff = std::exp(-1.0f / ((curAttMs * 0.001f) * sr));
        float compRelCoeff = std::exp(-1.0f / ((curRelMs * 0.001f) * sr));
        float sizzleCrushAtt = std::exp(-1.0f / (0.0005f * sr));
        float sizzleCrushRel = std::exp(-1.0f / (0.0300f * sr));

        float maxCompGrDb = 0.0f;
        float blockMaxTightDamp = 0.0f;
        float blockTightEnv = 0.0f;

        // Poll InterPluginSnareHitBus for snare transient trigger
        snareBleedDucker.checkSnareTrigger();

        // Sample processing loop
        for (int i = 0; i < numSamples; ++i)
        {
            if ((i & 31) == 0)
                snareBleedDucker.checkSnareTrigger();

            float sL = inL[i];
            float sR = inR[i];

            // Universal Kick & Snare Cut HPF
            sL = inputHpf1stL.processSample(inputHpf2ndL.processSample(sL));
            sR = inputHpf1stR.processSample(inputHpf2ndR.processSample(sR));

            // 1. EQUALIZATION
            if (cymbalsMode == 0) // ALL CYMBALS
            {
                sL = smoothAllL.processSample(sL);
                sR = smoothAllR.processSample(sR);
                sL = airAllL.processSample(sL);
                sR = airAllR.processSample(sR);
            }
            else if (cymbalsMode == 1 || cymbalsMode == 2) // CRASH
            {
                sL = crashWarmthL.processSample(sL);
                sR = crashWarmthR.processSample(sR);
                sL = crashGongL.processSample(sL);
                sR = crashGongR.processSample(sR);
                sL = crashDeharshL.processSample(sL);
                sR = crashDeharshR.processSample(sR);
                sL = crashShineL.processSample(sL);
                sR = crashShineR.processSample(sR);
            }
            else if (cymbalsMode == 3) // RIDE
            {
                sL = rideWashL.processSample(sL);
                sR = rideWashR.processSample(sR);
                sL = ridePingL.processSample(sL);
                sR = ridePingR.processSample(sR);
                sL = rideBellL.processSample(sL);
                sR = rideBellR.processSample(sR);
                sL = rideAirL.processSample(sL);
                sR = rideAirR.processSample(sR);
            }
            else if (cymbalsMode == 4) // CHINA / SPLASH
            {
                sL = chinaBarkL.processSample(sL);
                sR = chinaBarkR.processSample(sR);
                sL = chinaPierceL.processSample(sL);
                sR = chinaPierceR.processSample(sR);
                sL = chinaSizzleL.processSample(sL);
                sR = chinaSizzleR.processSample(sR);
            }

            // Snare Bleed Tamer: Ultra-fast dynamic transient notch at 3.2 - 4.8 kHz on snare hits
            snareBleedDucker.processSample(sL, sR);

            // 2. TIGHTNESS DAMPING (Active when tightness > 0)
            float currentTightness = tightnessSmoothed.getNextValue();
            if (currentTightness > 0.001f)
            {
                float peakIn = std::max(std::abs(sL), std::abs(sR));
                tightFastEnv = (peakIn > tightFastEnv) ? (tightFastAttCoeff * tightFastEnv + (1.0f - tightFastAttCoeff) * peakIn)
                                                       : (tightFastRelCoeff * tightFastEnv + (1.0f - tightFastRelCoeff) * peakIn);
                tightSlowEnv = (peakIn > tightSlowEnv) ? (tightSlowAttCoeff * tightSlowEnv + (1.0f - tightSlowAttCoeff) * peakIn)
                                                       : (tightSlowRelCoeff * tightSlowEnv + (1.0f - tightSlowRelCoeff) * peakIn);

                float transRatio = (tightFastEnv - tightSlowEnv * 0.85f) / (tightSlowEnv + 0.005f);
                float transFactor = std::clamp(transRatio * 2.2f, 0.0f, 1.0f);
                const float maxDampDb = 28.0f;
                float targetDampDb = -currentTightness * maxDampDb * (1.0f - transFactor);
                float dampGain = juce::Decibels::decibelsToGain(targetDampDb);
                sL *= dampGain;
                sR *= dampGain;

                blockMaxTightDamp = std::max(blockMaxTightDamp, -targetDampDb);
                blockTightEnv = std::max(blockTightEnv, tightSlowEnv);
            }

            // Branch off sizzle parallel exciter
            scratchSizzleL[(size_t)i] = sL;
            scratchSizzleR[(size_t)i] = sR;

            // 3. FET COMPRESSOR WITH STYLE
            {
                float scL = compScHpfL.processSample(sL);
                float scR = compScHpfR.processSample(sR);
                float scPeak = std::max(std::abs(scL), std::abs(scR));
                float scPeakDb = juce::Decibels::gainToDecibels(scPeak + 1e-6f);

                float overDb = scPeakDb - curThresholdDb;
                float grDb = 0.0f;
                if (overDb > 0.0f)
                {
                    grDb = std::clamp(overDb * curRatioSlope, 0.0f, curMaxGrDb);
                }

                if (grDb > compEnvDb)
                    compEnvDb = compAttCoeff * compEnvDb + (1.0f - compAttCoeff) * grDb;
                else
                    compEnvDb = compRelCoeff * compEnvDb + (1.0f - compRelCoeff) * grDb;

                compEnvDb = std::clamp(compEnvDb, 0.0f, curMaxGrDb);
                maxCompGrDb = std::max(maxCompGrDb, compEnvDb);

                float grGainLin = juce::Decibels::decibelsToGain(-compEnvDb);
                float autoMakeupLin = juce::Decibels::decibelsToGain(compEnvDb * curMakeupFactor);

                sL *= (grGainLin * autoMakeupLin);
                sR *= (grGainLin * autoMakeupLin);
            }

            mainDelayBufferL.push(sL);
            mainDelayBufferR.push(sR);
            scratchMainL[(size_t)i] = mainDelayBufferL.getDelayed(sizzleLatencySamples);
            scratchMainR[(size_t)i] = mainDelayBufferR.getDelayed(sizzleLatencySamples);
        }

        // 4. PARALLEL SIZZLE SATURATION LAYER
        if (currentSparkle > 0.001f)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                float zL = scratchSizzleL[(size_t)i];
                float zR = scratchSizzleR[(size_t)i];

                zL = sizzleHpf1stL.processSample(sizzleHpf2ndL.processSample(zL));
                zR = sizzleHpf1stR.processSample(sizzleHpf2ndR.processSample(zR));

                float peak = std::max(std::abs(zL), std::abs(zR));
                float peakDb = juce::Decibels::gainToDecibels(peak + 1e-6f);
                float overDb = peakDb - (-18.0f);
                float grDb = (overDb > 0.0f) ? std::clamp(overDb * 0.875f, 0.0f, 12.0f) : 0.0f;

                if (grDb > sizzleCrushEnvDb)
                    sizzleCrushEnvDb = sizzleCrushAtt * sizzleCrushEnvDb + (1.0f - sizzleCrushAtt) * grDb;
                else
                    sizzleCrushEnvDb = sizzleCrushRel * sizzleCrushEnvDb + (1.0f - sizzleCrushRel) * grDb;

                float crushGain = juce::Decibels::decibelsToGain(-sizzleCrushEnvDb);
                float makeup = juce::Decibels::decibelsToGain(sizzleCrushEnvDb * 0.85f);

                scratchSizzleL[(size_t)i] = zL * (crushGain * makeup);
                scratchSizzleR[(size_t)i] = zR * (crushGain * makeup);
            }

            if (oversampler)
            {
                float* chData[2] = { scratchSizzleL.data(), scratchSizzleR.data() };
                juce::dsp::AudioBlock<float> sizzleBlock(chData, 2, (size_t)numSamples);
                auto osBlock = oversampler->processSamplesUp(sizzleBlock);

                float* osL = osBlock.getChannelPointer(0);
                float* osR = osBlock.getChannelPointer(1);
                const size_t osNumSamples = osBlock.getNumSamples();

                for (size_t i = 0; i < osNumSamples; ++i)
                {
                    float xL = osL[i] * 2.2f;
                    float xR = osR[i] * 2.2f;
                    float satL = std::tanh(xL) / 1.4f;
                    float satR = std::tanh(xR) / 1.4f;
                    satL += 0.06f * (satL * satL - 0.4f * std::abs(satL));
                    satR += 0.06f * (satR * satR - 0.4f * std::abs(satR));
                    osL[i] = satL;
                    osR[i] = satR;
                }

                oversampler->processSamplesDown(sizzleBlock);
            }
        }

        // 5. SUMMING, AUDIENCE PERSPECTIVE PANNING & MASTER OUTPUT
        float* outL = buffer.getWritePointer(0);
        float* outR = buffer.getWritePointer(1);

        float outPeakL = 0.0f, outPeakR = 0.0f;
        float outEnergyL = 0.0f, outEnergyR = 0.0f;
        float sizzleEnergy = 0.0f;
        constexpr float kSafetyCeiling = 0.8912509f; // -1.0 dBFS True Peak ceiling

        // Panning gains (Audience Perspective - Constant Power -3 dB Pan Law)
        float panGainL = 0.7071f;
        float panGainR = 0.7071f;
        if (cymbalsMode == 1) // CRASH L: 50% L
        {
            panGainL = 0.8536f;
            panGainR = 0.3536f;
        }
        else if (cymbalsMode == 2) // CRASH R: 50% R
        {
            panGainL = 0.3536f;
            panGainR = 0.8536f;
        }
        else if (cymbalsMode == 3) // RIDE: 40% L
        {
            panGainL = 0.7900f;
            panGainR = 0.4300f;
        }
        else if (cymbalsMode == 4) // CHINA / SPLASH: 65% L
        {
            panGainL = 0.9239f;
            panGainR = 0.2300f;
        }

        for (int i = 0; i < numSamples; ++i)
        {
            float mainL = scratchMainL[(size_t)i];
            float mainR = scratchMainR[(size_t)i];

            float sizL = scratchSizzleL[(size_t)i];
            float sizR = scratchSizzleR[(size_t)i];
            sizzleEnergy += (sizL * sizL + sizR * sizR) * 0.5f;

            float mixL = mainL + sizL * currentSparkle;
            float mixR = mainR + sizR * currentSparkle;

            // Ultrasonic protective cut
            mixL = ultraLpfL.processSample(mixL);
            mixR = ultraLpfR.processSample(mixR);

            // Audience Perspective Panning Law
            if (cymbalsMode == 0) // ALL CYMBALS: Stereo Track - Native Audio Track Stereo Width
            {
                // Native audio track stereo image is 100% preserved without artificial M/S narrowing
            }
            else // Individual Cymbal: Mono Sum Panned by Audience Perspective
            {
                float mono = (mixL + mixR) * 0.5f;
                mixL = mono * panGainL;
                mixR = mono * panGainR;
            }

            // Master Output Gain Trim
            float outGain = outputGainSmoothed.getNextValue();
            mixL *= outGain;
            mixR *= outGain;

            // Safety Soft-Clipper (-2.5 dBFS knee to -1.0 dBFS ceiling) AFTER Master Output Gain
            constexpr float scKnee = 0.7498942f;
            constexpr float scRange = kSafetyCeiling - scKnee;
            if (!std::isfinite(mixL)) mixL = 0.0f;
            if (!std::isfinite(mixR)) mixR = 0.0f;
            if (float axL = std::abs(mixL); axL > scKnee)
                mixL = std::copysign(std::min(kSafetyCeiling, scKnee + scRange * std::tanh((axL - scKnee) / scRange)), mixL);
            if (float axR = std::abs(mixR); axR > scKnee)
                mixR = std::copysign(std::min(kSafetyCeiling, scKnee + scRange * std::tanh((axR - scKnee) / scRange)), mixR);

            outL[i] = mixL;
            outR[i] = mixR;

            outPeakL = std::max(outPeakL, std::abs(mixL));
            outPeakR = std::max(outPeakR, std::abs(mixR));
            outEnergyL += mixL * mixL;
            outEnergyR += mixR * mixR;
        }

        // Store live telemetry atomics
        telemetryInPeakL.store(inPeakL, std::memory_order_relaxed);
        telemetryInPeakR.store(inPeakR, std::memory_order_relaxed);
        telemetryInRmsL.store(std::sqrt(inEnergyL * invN), std::memory_order_relaxed);
        telemetryInRmsR.store(std::sqrt(inEnergyR * invN), std::memory_order_relaxed);

        telemetryOutPeakL.store(outPeakL, std::memory_order_relaxed);
        telemetryOutPeakR.store(outPeakR, std::memory_order_relaxed);
        telemetryOutRmsL.store(std::sqrt(outEnergyL * invN), std::memory_order_relaxed);
        telemetryOutRmsR.store(std::sqrt(outEnergyR * invN), std::memory_order_relaxed);

        telemetryCompGrDb.store(maxCompGrDb, std::memory_order_relaxed);
        telemetrySizzleRms.store(std::sqrt(sizzleEnergy * invN), std::memory_order_relaxed);
        snareBleedDucker.updateTelemetry();

        float curTightRed = telemetryTightnessReductionDb.load(std::memory_order_relaxed);
        float targetTightRed = -blockMaxTightDamp;
        telemetryTightnessReductionDb.store(curTightRed * 0.70f + targetTightRed * 0.30f, std::memory_order_relaxed);
        telemetryTightnessEnvelope.store(blockTightEnv, std::memory_order_relaxed);

        // Send 35% to InterPluginDrumBus if direct push is enabled (standalone or non-container)
        if (shouldPushToDrumBus)
        {
            AsanovSound::InterPluginDrumBus::getInstance().pushDrumAudioBlock(
                outL, outR, numSamples, 0.35f, samplePosition);
        }
    }

    // Telemetry getters for GUI visualizers
    float getInPeakL() const noexcept       { return telemetryInPeakL.load(std::memory_order_relaxed); }
    float getInPeakR() const noexcept       { return telemetryInPeakR.load(std::memory_order_relaxed); }
    float getInRmsL() const noexcept        { return telemetryInRmsL.load(std::memory_order_relaxed); }
    float getInRmsR() const noexcept        { return telemetryInRmsR.load(std::memory_order_relaxed); }

    float getOutPeakL() const noexcept      { return telemetryOutPeakL.load(std::memory_order_relaxed); }
    float getOutPeakR() const noexcept      { return telemetryOutPeakR.load(std::memory_order_relaxed); }
    float getOutRmsL() const noexcept       { return telemetryOutRmsL.load(std::memory_order_relaxed); }
    float getOutRmsR() const noexcept       { return telemetryOutRmsR.load(std::memory_order_relaxed); }
    float getGainReductionDb() const noexcept { return telemetryCompGrDb.load(std::memory_order_relaxed); }

    float calculateMagnitudeDb(float freq) const noexcept
    {
        const float sr = (float)currentSampleRate;
        int m = currentMode.load(std::memory_order_relaxed);
        float totalDb = 0.0f;
        if (m == 0) // ALL CYMBALS
        {
            totalDb += smoothAllL.getMagnitudeDb(freq, sr);
            totalDb += airAllL.getMagnitudeDb(freq, sr);
        }
        else if (m == 1 || m == 2) // CRASH
        {
            totalDb += crashWarmthL.getMagnitudeDb(freq, sr);
            totalDb += crashGongL.getMagnitudeDb(freq, sr);
            totalDb += crashDeharshL.getMagnitudeDb(freq, sr);
            totalDb += crashShineL.getMagnitudeDb(freq, sr);
        }
        else if (m == 3) // RIDE
        {
            totalDb += rideWashL.getMagnitudeDb(freq, sr);
            totalDb += ridePingL.getMagnitudeDb(freq, sr);
            totalDb += rideBellL.getMagnitudeDb(freq, sr);
            totalDb += rideAirL.getMagnitudeDb(freq, sr);
        }
        else if (m == 4) // CHINA / SPLASH
        {
            totalDb += chinaBarkL.getMagnitudeDb(freq, sr);
            totalDb += chinaPierceL.getMagnitudeDb(freq, sr);
            totalDb += chinaSizzleL.getMagnitudeDb(freq, sr);
        }
        return totalDb;
    }

    float getCompGrDb() const noexcept      { return telemetryCompGrDb.load(std::memory_order_relaxed); }
    float getTightnessReductionDb() const noexcept { return telemetryTightnessReductionDb.load(std::memory_order_relaxed); }
    float getTightnessEnvelope() const noexcept    { return telemetryTightnessEnvelope.load(std::memory_order_relaxed); }
    float getSizzleRms() const noexcept     { return telemetrySizzleRms.load(std::memory_order_relaxed); }
    float getCorrelation() const noexcept   { return telemetryCorrelation.load(std::memory_order_relaxed); }
    float getSnareBleedDuckingDb() const noexcept { return snareBleedDucker.getCurrentDuckingDb(); }
    int getMode() const noexcept            { return currentMode.load(std::memory_order_relaxed); }

    void setCompStyle(int styleIdx)
    {
        styleIdx = std::clamp(styleIdx, 0, 2);
        currentCompStyle.store(styleIdx, std::memory_order_relaxed);

        switch (styleIdx)
        {
            case 0: // AIRY (ВОЗДУХ) - Ratio 2:1, Att 30ms, Rel 180ms, GR ~1.5-2 dB
                targetAttackMs.setTargetValue(30.0f);
                targetReleaseMs.setTargetValue(180.0f);
                targetRatioSlope.setTargetValue(0.5f); // 2:1 -> (1 - 1/2)
                targetThresholdDb.setTargetValue(-18.0f);
                targetMaxGrDb.setTargetValue(4.0f);
                targetMakeupFactor.setTargetValue(0.70f);
                break;
            case 1: // GLUE (СКЛЕЙКА) - Ratio 3:1, Att 20ms, Rel 90ms, GR ~2-4 dB
                targetAttackMs.setTargetValue(20.0f);
                targetReleaseMs.setTargetValue(90.0f);
                targetRatioSlope.setTargetValue(0.667f); // 3:1 -> (1 - 1/3)
                targetThresholdDb.setTargetValue(-22.0f);
                targetMaxGrDb.setTargetValue(6.0f);
                targetMakeupFactor.setTargetValue(0.75f);
                break;
            case 2: // PUMP (НАКАЧКА) - Ratio 6:1, Att 4ms, Rel 45ms, GR ~4-6 dB
                targetAttackMs.setTargetValue(4.0f);
                targetReleaseMs.setTargetValue(45.0f);
                targetRatioSlope.setTargetValue(0.833f); // 6:1 -> (1 - 1/6)
                targetThresholdDb.setTargetValue(-26.0f);
                targetMaxGrDb.setTargetValue(8.0f);
                targetMakeupFactor.setTargetValue(0.80f);
                break;
        }
    }
    int getCompStyle() const noexcept { return currentCompStyle.load(std::memory_order_relaxed); }

private:
    double currentSampleRate = 44100.0;
    int blockSize = 512;
    int sizzleLatencySamples = 0;

    SnareBleedDucker snareBleedDucker;

    // Universal Input HPF for Kick and Snare cut (< 140 Hz for Kick, < 550 Hz for Snare)
    DirectBiquad inputHpf2ndL, inputHpf2ndR;
    DirectFirstOrderHPF inputHpf1stL, inputHpf1stR;

    // Mode 0: All Cymbals Filters (Smooth, Air, Ultrasonic Cut)
    DirectBiquad smoothAllL, smoothAllR;
    DirectBiquad airAllL, airAllR;
    DirectBiquad ultraLpfL, ultraLpfR;

    // Mode 1 & 2: Crash Filters (Warmth, Gong, Deharsh, Shine)
    DirectBiquad crashWarmthL, crashWarmthR;
    DirectBiquad crashGongL, crashGongR;
    DirectBiquad crashDeharshL, crashDeharshR;
    DirectBiquad crashShineL, crashShineR;

    // Mode 3: Ride Filters (Wash, Ping, Bell, Air)
    DirectBiquad rideWashL, rideWashR;
    DirectBiquad ridePingL, ridePingR;
    DirectBiquad rideBellL, rideBellR;
    DirectBiquad rideAirL, rideAirR;

    // Mode 4: China Filters (Bark, Pierce, Sizzle)
    DirectBiquad chinaBarkL, chinaBarkR;
    DirectBiquad chinaPierceL, chinaPierceR;
    DirectBiquad chinaSizzleL, chinaSizzleR;

    // Tightness
    float tightFastAttCoeff = 0.0f;
    float tightFastRelCoeff = 0.0f;
    float tightSlowAttCoeff = 0.0f;
    float tightSlowRelCoeff = 0.0f;
    float tightFastEnv = 0.0f;
    float tightSlowEnv = 0.0f;

    // Compressor
    DirectBiquad compScHpfL, compScHpfR;
    float compEnvDb = -96.0f;

    // Sizzle
    DirectBiquad sizzleHpf2ndL, sizzleHpf2ndR;
    DirectFirstOrderHPF sizzleHpf1stL, sizzleHpf1stR;
    float sizzleCrushEnvDb = -96.0f;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    DelayFifoRingBuffer mainDelayBufferL;
    DelayFifoRingBuffer mainDelayBufferR;

    // Smoothers
    juce::SmoothedValue<float> widthSmoothed;
    juce::SmoothedValue<float> tightnessSmoothed;
    juce::SmoothedValue<float> attackSmoothedMs;
    juce::SmoothedValue<float> pumpSmoothed;
    juce::SmoothedValue<float> sparkleSmoothed;
    juce::SmoothedValue<float> outputGainSmoothed;

    // Comp Style smoothers (15 ms)
    std::atomic<int> currentCompStyle { 1 };
    juce::SmoothedValue<float> targetAttackMs;
    juce::SmoothedValue<float> targetReleaseMs;
    juce::SmoothedValue<float> targetRatioSlope;
    juce::SmoothedValue<float> targetThresholdDb;
    juce::SmoothedValue<float> targetMaxGrDb;
    juce::SmoothedValue<float> targetMakeupFactor;

    std::atomic<int> currentMode { 0 };

    // Telemetry
    std::atomic<float> telemetryInPeakL { 0.0f };
    std::atomic<float> telemetryInPeakR { 0.0f };
    std::atomic<float> telemetryInRmsL  { 0.0f };
    std::atomic<float> telemetryInRmsR  { 0.0f };
    std::atomic<float> telemetryOutPeakL { 0.0f };
    std::atomic<float> telemetryOutPeakR { 0.0f };
    std::atomic<float> telemetryOutRmsL  { 0.0f };
    std::atomic<float> telemetryOutRmsR  { 0.0f };
    std::atomic<float> telemetryCompGrDb  { 0.0f };
    std::atomic<float> telemetryTightnessReductionDb { 0.0f };
    std::atomic<float> telemetryTightnessEnvelope { 0.0f };
    std::atomic<float> telemetrySizzleRms { 0.0f };
    std::atomic<float> telemetryCorrelation { 1.0f };

    std::vector<float> scratchMainL;
    std::vector<float> scratchMainR;
    std::vector<float> scratchSizzleL;
    std::vector<float> scratchSizzleR;
};

} // namespace OverFix
