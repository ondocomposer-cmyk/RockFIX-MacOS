#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <atomic>
#include <algorithm>
#include <numbers>
#include "InterPluginDrumBus.h"

namespace RoomFix
{

/**
 * Lock-free ring buffer for streaming stereo audio waveforms and spectrum
 * to the UI visualizer components.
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
 * High-performance direct-form biquad with zero heap allocations.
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

    void setPeak(double sampleRate, float freq, float q, float gainDb) noexcept
    {
        if (sampleRate <= 0.0) return;
        double w0 = 2.0 * std::numbers::pi * (double)std::clamp(freq, 20.0f, (float)(sampleRate * 0.49)) / sampleRate;
        double cosW = std::cos(w0);
        double sinW = std::sin(w0);
        double A = std::pow(10.0, (double)gainDb / 40.0);
        double alpha = sinW / (2.0 * (double)std::max(0.1f, q));

        double b0_raw = 1.0 + alpha * A;
        double b1_raw = -2.0 * cosW;
        double b2_raw = 1.0 - alpha * A;
        double a0_raw = 1.0 + alpha / A;
        double a1_raw = -2.0 * cosW;
        double a2_raw = 1.0 - alpha / A;

        float invA0 = (float)(1.0 / a0_raw);
        b0 = (float)b0_raw * invA0;
        b1 = (float)b1_raw * invA0;
        b2 = (float)b2_raw * invA0;
        a1 = (float)a1_raw * invA0;
        a2 = (float)a2_raw * invA0;
    }

    void setHighPass(double sampleRate, float freq, float q = 1.0f) noexcept
    {
        if (sampleRate <= 0.0) return;
        double w0 = 2.0 * std::numbers::pi * (double)std::clamp(freq, 10.0f, (float)(sampleRate * 0.45)) / sampleRate;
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
        double w0 = 2.0 * std::numbers::pi * (double)std::clamp(freq, 10.0f, (float)(sampleRate * 0.45)) / sampleRate;
        double gamma = std::tan(w0 * 0.5);
        double a0_raw = 1.0 + gamma;
        b0 = (float)(1.0 / a0_raw);
        b1 = (float)(-1.0 / a0_raw);
        b2 = 0.0f;
        a1 = (float)((gamma - 1.0) / a0_raw);
        a2 = 0.0f;
    }

    void setLowPass(double sampleRate, float freq, float q = 0.70710678f) noexcept
    {
        if (sampleRate <= 0.0) return;
        double w0 = 2.0 * std::numbers::pi * (double)std::clamp(freq, 1000.0f, (float)(sampleRate * 0.49)) / sampleRate;
        double cosW = std::cos(w0);
        double sinW = std::sin(w0);
        double alpha = sinW / (2.0 * (double)std::max(0.1f, q));

        double b0_raw = (1.0 - cosW) * 0.5;
        double b1_raw = 1.0 - cosW;
        double b2_raw = (1.0 - cosW) * 0.5;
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
};

/**
 * 7-Band Studio EQ Filterbank with individual band fader control:
 * 1. HPF: Low Cut 20 - 180 Hz (18 dB/oct = cascaded 2nd order Q=1.0 + 1st order)
 * 2. Bell 1 (Kick Weight): 100 Hz, Q = 0.9, Gain -12 .. +12 dB
 * 3. Bell 2 (Mud Cut): 300 Hz, Q = 1.3, Gain -12 .. +12 dB
 * 4. Bell 3 (Box Dip): 700 Hz, Q = 2.0, Gain -12 .. +12 dB
 * 5. Bell 4 (Kit Core): 1.1 kHz, Q = 1.2, Gain -12 .. +12 dB
 * 6. Bell 5 (Crack / Energy): 5.0 kHz, Q = 1.5, Gain -12 .. +12 dB
 * 7. LPF: High Cut 6 - 18 kHz (12 dB/oct Butterworth Q = 0.7071)
 */
class StudioEQFilterbank
{
public:
    void prepare(double sampleRate) noexcept
    {
        sr = sampleRate;
        reset();
        for (size_t ch = 0; ch < 2; ++ch)
        {
            // Fixed studio room cutoffs: HPF 80 Hz (18 dB/oct), LPF 10.5 kHz (12 dB/oct)
            hpf2nd[ch].setHighPass(sr, 80.0f, 1.0f);
            hpf1st[ch].setFirstOrderHighPass(sr, 80.0f);
            lpf[ch].setLowPass(sr, 10500.0f, 0.70710678f);
        }
        // Initialize 5 interactive bands with 0.0 dB (all faders default to 0)
        setParameters(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    }

    void reset() noexcept
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            hpf2nd[ch].reset();
            hpf1st[ch].reset();
            bell1[ch].reset();
            bell2[ch].reset();
            bell3[ch].reset();
            bell4[ch].reset();
            bell5[ch].reset();
            lpf[ch].reset();
        }
    }

    void setCutoffs(float hpfHz, float lpfHz) noexcept
    {
        float h = std::clamp(hpfHz, 20.0f, 250.0f);
        float l = std::clamp(lpfHz, 2000.0f, 20000.0f);
        for (size_t ch = 0; ch < 2; ++ch)
        {
            hpf2nd[ch].setHighPass(sr, h, 1.0f);
            hpf1st[ch].setFirstOrderHighPass(sr, h);
            lpf[ch].setLowPass(sr, l, 0.70710678f);
        }
    }

    void setParameters(float b1Gain, float b2Gain, float b3Gain,
                       float b4Gain, float b5Gain) noexcept
    {
        for (size_t ch = 0; ch < 2; ++ch)
        {
            bell1[ch].setPeak(sr, 100.0f, 0.9f, b1Gain);
            bell2[ch].setPeak(sr, 300.0f, 1.3f, b2Gain);
            bell3[ch].setPeak(sr, 700.0f, 2.0f, b3Gain);
            bell4[ch].setPeak(sr, 1100.0f, 1.2f, b4Gain);
            bell5[ch].setPeak(sr, 5000.0f, 1.5f, b5Gain);
        }
    }

    inline float processSample(size_t ch, float x) noexcept
    {
        x = hpf2nd[ch].processSample(x);
        x = hpf1st[ch].processSample(x);
        x = bell1[ch].processSample(x);
        x = bell2[ch].processSample(x);
        x = bell3[ch].processSample(x);
        x = bell4[ch].processSample(x);
        x = bell5[ch].processSample(x);
        x = lpf[ch].processSample(x);
        return x;
    }

private:
    double sr = 44100.0;
    std::array<DirectBiquad, 2> hpf2nd;
    std::array<DirectBiquad, 2> hpf1st;
    std::array<DirectBiquad, 2> bell1;
    std::array<DirectBiquad, 2> bell2;
    std::array<DirectBiquad, 2> bell3;
    std::array<DirectBiquad, 2> bell4;
    std::array<DirectBiquad, 2> bell5;
    std::array<DirectBiquad, 2> lpf;
};

/**
 * Single Schroeder All-Pass Diffuser Stage
 */
struct AllPassDiffuser
{
    static constexpr size_t MaxApDelay = 1024;
    std::array<float, MaxApDelay> buffer {};
    size_t writeIdx = 0;
    int delaySamples = 64;
    float g = 0.50f;

    void reset() noexcept
    {
        buffer.fill(0.0f);
        writeIdx = 0;
    }

    void setDelay(int d, float coeff = 0.50f) noexcept
    {
        delaySamples = std::clamp(d, 1, (int)MaxApDelay - 1);
        g = coeff;
    }

    inline float process(float in) noexcept
    {
        int readIdx = (int)writeIdx - delaySamples;
        if (readIdx < 0) readIdx += (int)MaxApDelay;
        float bufSample = buffer[(size_t)readIdx];
        float out = -g * in + bufSample;
        buffer[writeIdx] = in + g * bufSample;
        writeIdx = (writeIdx + 1) % MaxApDelay;
        return out;
    }
};

/**
 * High-density studio early reflections diffuser matrix with All-Pass stages
 * and dynamic decay scaling (20-55 ms) + Stereo Spread (0-100%).
 */
class EarlyReflectionsEngine
{
public:
    static constexpr size_t MaxDelaySamples = 8192;

    void prepare(double sampleRate) noexcept
    {
        sr = sampleRate > 8000.0 ? sampleRate : 44100.0;
        bufferL.fill(0.0f);
        bufferR.fill(0.0f);
        writePos = 0;
        dampStateL = 0.0f;
        dampStateR = 0.0f;

        // Incommensurate delay times for 4 All-Pass stages
        const float apDelaysL[4] = { 1.6f, 3.1f, 5.2f, 7.7f };
        const float apDelaysR[4] = { 1.9f, 3.4f, 5.5f, 8.2f };

        for (size_t i = 0; i < 4; ++i)
        {
            apL[i].reset();
            apR[i].reset();
            apL[i].setDelay(std::clamp((int)(apDelaysL[i] * 0.001f * (float)sr), 1, (int)AllPassDiffuser::MaxApDelay - 1), 0.50f);
            apR[i].setDelay(std::clamp((int)(apDelaysR[i] * 0.001f * (float)sr), 1, (int)AllPassDiffuser::MaxApDelay - 1), 0.50f);
        }

        updateTaps();

        float dt = 1.0f / (float)sr;
        float rc = 1.0f / (2.0f * (float)std::numbers::pi * 11000.0f); // 11 kHz high-frequency absorption
        lpCoeff = dt / (rc + dt);
    }

    void reset() noexcept
    {
        bufferL.fill(0.0f);
        bufferR.fill(0.0f);
        writePos = 0;
        dampStateL = 0.0f;
        dampStateR = 0.0f;

        for (size_t i = 0; i < 4; ++i)
        {
            apL[i].reset();
            apR[i].reset();
        }
    }

    void setRoomSize(float sizeMs) noexcept
    {
        float clamped = std::clamp(sizeMs, 20.0f, 55.0f);
        if (std::abs(clamped - currentRoomSizeMs) > 0.05f)
        {
            currentRoomSizeMs = clamped;
            updateTaps();
        }
    }

    void setStereoSpread(float spreadPercent) noexcept
    {
        currentStereoSpread = std::clamp(spreadPercent * 0.01f, 0.0f, 1.0f);
    }

    void process(float inL, float inR, float& outL, float& outR) noexcept
    {
        bufferL[writePos] = inL;
        bufferR[writePos] = inR;

        float sumL = 0.0f;
        float sumR = 0.0f;

        for (size_t i = 0; i < 8; ++i)
        {
            int readIdx = (int)writePos - tapDelays[i];
            if (readIdx < 0)
                readIdx += (int)MaxDelaySamples;

            float sL = bufferL[(size_t)readIdx] * tapWeights[i];
            float sR = bufferR[(size_t)readIdx] * tapWeights[i];

            if ((i % 2) == 0)
            {
                sumL += sL * 0.70f + sR * 0.30f;
                sumR += sR * 0.70f + sL * 0.30f;
            }
            else
            {
                sumL += sL * 0.35f - sR * 0.65f;
                sumR += sR * 0.35f - sL * 0.65f;
            }
        }

        // Diffusion through All-Pass series
        float diffL = sumL;
        float diffR = sumR;
        for (size_t i = 0; i < 4; ++i)
        {
            diffL = apL[i].process(diffL);
            diffR = apR[i].process(diffR);
        }

        // High frequency acoustic wall absorption
        dampStateL += lpCoeff * (diffL - dampStateL);
        dampStateR += lpCoeff * (diffR - dampStateR);

        float rawL = dampStateL * 0.85f;
        float rawR = dampStateR * 0.85f;

        // Stereo Spread via Mid/Side matrix (0.0 = Mono, 1.0 = Full Stereo)
        float mid  = 0.5f * (rawL + rawR);
        float side = 0.5f * (rawL - rawR);

        outL = mid + side * currentStereoSpread;
        outR = mid - side * currentStereoSpread;

        writePos = (writePos + 1) % MaxDelaySamples;
    }

private:
    void updateTaps() noexcept
    {
        // 8 multi-tap reflection times relative to Room Size (20 ms - 55 ms)
        constexpr float baseTapRatios[8] = { 0.14f, 0.28f, 0.42f, 0.56f, 0.70f, 0.81f, 0.92f, 1.00f };
        constexpr float tapGains[8]     = { 0.90f, 0.78f, 0.68f, 0.58f, 0.48f, 0.38f, 0.30f, 0.22f };

        for (size_t i = 0; i < 8; ++i)
        {
            float tapTimeMs = baseTapRatios[i] * currentRoomSizeMs;
            tapDelays[i] = std::clamp((int)(tapTimeMs * 0.001f * (float)sr), 1, (int)MaxDelaySamples - 1);
            tapWeights[i] = tapGains[i];
        }
    }

    double sr = 44100.0;
    float currentRoomSizeMs = 35.0f;
    float currentStereoSpread = 1.0f; // 100% stereo

    std::array<float, MaxDelaySamples> bufferL {};
    std::array<float, MaxDelaySamples> bufferR {};
    size_t writePos = 0;

    std::array<int, 8> tapDelays {};
    std::array<float, 8> tapWeights {};

    std::array<AllPassDiffuser, 4> apL {};
    std::array<AllPassDiffuser, 4> apR {};

    float lpCoeff = 0.5f;
    float dampStateL = 0.0f;
    float dampStateR = 0.0f;
};

/**
 * FET Drum Room Compressor Engine:
 * Mode 0 ("Heavy Smash"): 16:1 ratio, 1.0 ms attack, 60 ms release, 7-15+ dB reduction.
 * Mode 1 ("Calm Glue"): 4:1 ratio, 15.0 ms attack, 180 ms release, 3-6 dB reduction.
 * Crush / Drive control with integrated Auto-Makeup Gain.
 */
class FETCompressorEngine
{
public:
    void prepare(double sampleRate) noexcept
    {
        sr = sampleRate;
        envelopeL = 0.0f;
        envelopeR = 0.0f;
        gainReductionL = 1.0f;
        gainReductionR = 1.0f;
        meterGrDb.store(0.0f, std::memory_order_relaxed);

        targetAttackMs.reset(sampleRate, 0.015);
        targetReleaseMs.reset(sampleRate, 0.015);
        targetRatio.reset(sampleRate, 0.015);
        targetDriveDb.reset(sampleRate, 0.015);
        targetThresholdDb.reset(sampleRate, 0.015);
        targetMakeupFactor.reset(sampleRate, 0.015);
        targetSatDrive.reset(sampleRate, 0.015);
        setStyle(currentStyle.load(std::memory_order_relaxed));
    }

    void reset() noexcept
    {
        envelopeL = 0.0f;
        envelopeR = 0.0f;
        gainReductionL = 1.0f;
        gainReductionR = 1.0f;
        meterGrDb.store(0.0f, std::memory_order_relaxed);
    }

    void setStyle(int styleIdx) noexcept
    {
        styleIdx = std::clamp(styleIdx, 0, 2);
        currentStyle.store(styleIdx, std::memory_order_relaxed);

        switch (styleIdx)
        {
            case 0: // NATURAL (Ratio 2:1, Att 20ms, Rel 200ms, GR ~2 dB)
                targetAttackMs.setTargetValue(20.0f);
                targetReleaseMs.setTargetValue(200.0f);
                targetRatio.setTargetValue(2.0f);
                targetDriveDb.setTargetValue(3.0f);
                targetThresholdDb.setTargetValue(-16.0f);
                targetMakeupFactor.setTargetValue(0.50f);
                targetSatDrive.setTargetValue(0.0f);
                break;
            case 1: // CALM GLUE (Ratio 4:1, Att 15ms, Rel 140ms, GR ~4-5 dB)
                targetAttackMs.setTargetValue(15.0f);
                targetReleaseMs.setTargetValue(140.0f);
                targetRatio.setTargetValue(4.0f);
                targetDriveDb.setTargetValue(8.0f);
                targetThresholdDb.setTargetValue(-20.0f);
                targetMakeupFactor.setTargetValue(0.65f);
                targetSatDrive.setTargetValue(2.0f);
                break;
            case 2: // HEAVY SMASH (Ratio 16:1, Att 1ms, Rel 50ms, GR ~8-12 dB)
                targetAttackMs.setTargetValue(1.0f);
                targetReleaseMs.setTargetValue(50.0f);
                targetRatio.setTargetValue(16.0f);
                targetDriveDb.setTargetValue(16.0f);
                targetThresholdDb.setTargetValue(-26.0f);
                targetMakeupFactor.setTargetValue(0.80f);
                targetSatDrive.setTargetValue(6.0f);
                break;
        }
    }

    int getStyle() const noexcept { return currentStyle.load(std::memory_order_relaxed); }

    void process(float& sampleL, float& sampleR) noexcept
    {
        float attMs = targetAttackMs.getNextValue();
        float relMs = targetReleaseMs.getNextValue();
        float ratio = targetRatio.getNextValue();
        float driveDb = targetDriveDb.getNextValue();
        float threshDb = targetThresholdDb.getNextValue();
        float makeupFactor = targetMakeupFactor.getNextValue();
        float satDrive = targetSatDrive.getNextValue();

        float attCoeff = std::exp(-1.0f / ((attMs * 0.001f) * (float)sr));
        float relCoeff = std::exp(-1.0f / ((relMs * 0.001f) * (float)sr));

        float driveLin = std::pow(10.0f, driveDb / 20.0f);
        float drivenL = sampleL * driveLin;
        float drivenR = sampleR * driveLin;

        float peak = std::max(std::abs(drivenL), std::abs(drivenR));
        if (peak > envelopeL)
            envelopeL = attCoeff * envelopeL + (1.0f - attCoeff) * peak;
        else
            envelopeL = relCoeff * envelopeL + (1.0f - relCoeff) * peak;

        float envDb = (envelopeL > 1e-6f) ? (20.0f * std::log10(envelopeL)) : -120.0f;
        float grDb = 0.0f;
        if (envDb > threshDb)
        {
            float overDb = envDb - threshDb;
            constexpr float knee = 4.0f;
            if (overDb < knee)
            {
                float factor = (overDb / knee);
                overDb = 0.5f * overDb * factor;
            }
            grDb = overDb * (1.0f - (1.0f / ratio));
        }

        float targetGain = std::pow(10.0f, -grDb / 20.0f);
        gainReductionL = gainReductionL * 0.9f + targetGain * 0.1f;

        float makeupDb = driveDb * 0.70f + (grDb * makeupFactor);
        float makeupLin = std::pow(10.0f, (makeupDb - driveDb) / 20.0f);

        float outL = drivenL * gainReductionL * makeupLin;
        float outR = drivenR * gainReductionL * makeupLin;

        if (satDrive > 0.01f)
        {
            float satLin = std::pow(10.0f, satDrive / 20.0f);
            outL = std::tanh(outL * satLin) / satLin;
            outR = std::tanh(outR * satLin) / satLin;
        }

        sampleL = outL;
        sampleR = outR;

        meterGrDb.store(-grDb, std::memory_order_relaxed);
    }

    void process(float& sampleL, float& sampleR, int /*mode*/, float /*crushNorm*/) noexcept
    {
        process(sampleL, sampleR);
    }

    float getGainReductionDb() const noexcept
    {
        return meterGrDb.load(std::memory_order_relaxed);
    }

private:
    double sr = 44100.0;
    float envelopeL = 0.0f;
    float envelopeR = 0.0f;
    float gainReductionL = 1.0f;
    float gainReductionR = 1.0f;
    std::atomic<float> meterGrDb { 0.0f };

    std::atomic<int> currentStyle { 1 };
    juce::SmoothedValue<float> targetAttackMs;
    juce::SmoothedValue<float> targetReleaseMs;
    juce::SmoothedValue<float> targetRatio;
    juce::SmoothedValue<float> targetDriveDb;
    juce::SmoothedValue<float> targetThresholdDb;
    juce::SmoothedValue<float> targetMakeupFactor;
    juce::SmoothedValue<float> targetSatDrive;
};

/**
 * Complete Zero-Allocation RoomFIX DSP Processor:
 * [In (Stereo Room)] -> [7-Band EQ Filterbank] -> [FET Comp] -> [Level + Swell] -> [Clamp -1.0 dBFS] -> [Out]
 */
class RoomFixDSP
{
public:
    void prepare(double sampleRate, int maxBlockSize) noexcept
    {
        sr = sampleRate;
        blockSize = maxBlockSize;

        erEngine.prepare(sampleRate);
        eqBank.prepare(sampleRate);
        compEngine.prepare(sampleRate);

        smoothOutputGain.reset(sampleRate, 0.020);
        smoothSwellGain.reset(sampleRate, 0.020);

        outPeakL.store(0.0f, std::memory_order_relaxed);
        outPeakR.store(0.0f, std::memory_order_relaxed);
    }

    void reset() noexcept
    {
        erEngine.reset();
        eqBank.reset();
        compEngine.reset();
    }

    void processBlock(juce::AudioBuffer<float>& buffer,
                      int sourceMode,       // 0 = REAL MIC, 1 = GENERATE ROOM
                      float roomSizeMs,     // 20.0 .. 55.0 ms
                      float stereoSpread,   // 0.0 .. 100.0 %
                      int64_t samplePosition,
                      int compMode,         // 0 = HEAVY SMASH, 1 = CALM GLUE, 2 = OFF
                      float crushNorm,      // 0.0 ... 1.0
                      float levelDb,        // -60.0 ... +6.0 dB
                      bool chorusSwell,     // unused
                      bool isBypassed,
                      float eqB1, float eqB2, float eqB3,
                      float eqB4, float eqB5,
                      float hpfHz = 80.0f, float lpfHz = 10500.0f) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        if (numSamples <= 0)
            return;

        float* channelL = buffer.getWritePointer(0);
        float* channelR = (buffer.getNumChannels() > 1) ? buffer.getWritePointer(1) : channelL;

        // 1. Source Processing: REAL MIC (0) vs GENERATE ROOM (1)
        if (sourceMode == 1)
        {
            // Mode 1: GENERATE ROOM
            // Clear host track audio
            buffer.clear();

            // Pull summed drum bus audio from lock-free InterPluginDrumBus with 512-sample acoustic delay
            AsanovSound::InterPluginDrumBus::getInstance().pullDrumAudioBlock(
                channelL, channelR, numSamples, samplePosition, 512);

            // Telemetry for Start visualizer (incoming dry drum bus)
            visualizerErIn.push(channelL, channelR, numSamples);

            erEngine.setRoomSize(roomSizeMs);
            erEngine.setStereoSpread(stereoSpread);

            // Synthesize stereo early reflections through All-Pass diffusion matrix
            for (int i = 0; i < numSamples; ++i)
            {
                float rL = 0.0f, rR = 0.0f;
                erEngine.process(channelL[i], channelR[i], rL, rR);
                channelL[i] = rL;
                channelR[i] = rR;
            }

            // Telemetry for Start visualizer (generated diffuse room audio)
            visualizerErOut.push(channelL, channelR, numSamples);
        }
        else
        {
            // Mode 0: REAL MIC (Direct DAW track audio)
            AsanovSound::InterPluginDrumBus::getInstance().setRoomGeneratorListening(false);
            visualizerErIn.push(channelL, channelR, numSamples);
            visualizerErOut.push(channelL, channelR, numSamples);
        }

        // Push input to visualizer for EQ / Master
        visualizerIn.push(channelL, channelR, numSamples);

        if (isBypassed)
        {
            visualizerOut.push(channelL, channelR, numSamples);
            return;
        }

        // Update 7 interactive EQ bands
        eqBank.setCutoffs(hpfHz, lpfHz);
        eqBank.setParameters(eqB1, eqB2, eqB3, eqB4, eqB5);

        // Smooth output gain targets
        float targetLinGain = (levelDb <= -59.0f) ? 0.0f : std::pow(10.0f, levelDb / 20.0f);
        smoothOutputGain.setTargetValue(targetLinGain);

        float swellLin = chorusSwell ? std::pow(10.0f, 3.0f / 20.0f) : 1.0f; // +3 dB
        smoothSwellGain.setTargetValue(swellLin);

        float blockPeakL = 0.0f;
        float blockPeakR = 0.0f;

        // Realtime zero-allocation processing loop
        for (int i = 0; i < numSamples; ++i)
        {
            float sL = channelL[i];
            float sR = channelR[i];

            // 1. 7-Band Studio EQ Filterbank
            sL = eqBank.processSample(0, sL);
            sR = eqBank.processSample(1, sR);

            // 2. FET Compressor Engine (Heavy Smash vs Calm Glue)
            compEngine.process(sL, sR, compMode, crushNorm);

            // 3. Output Gain + Chorus Swell (+3 dB)
            float totalGain = smoothOutputGain.getNextValue() * smoothSwellGain.getNextValue();
            sL *= totalGain;
            sR *= totalGain;

            // 4. Hidden Protective Safety Soft/Hard Sample-Clipper (-1.0 dBFS ceiling = 0.89125f)
            constexpr float clampCeiling = 0.8912509f; // -1.0 dBFS
            auto softClip = [](float x, float ceiling) noexcept {
                const float kneeStart = ceiling * 0.85f;
                float absX = std::abs(x);
                if (absX <= kneeStart) return x;
                float sign = (x >= 0.0f) ? 1.0f : -1.0f;
                float delta = absX - kneeStart;
                float range = ceiling - kneeStart;
                float compressed = kneeStart + range * std::tanh(delta / range);
                return std::clamp(compressed, -ceiling, ceiling) * sign;
            };
            if (std::isnan(sL) || std::isinf(sL)) sL = 0.0f;
            if (std::isnan(sR) || std::isinf(sR)) sR = 0.0f;
            sL = softClip(sL, clampCeiling);
            sR = softClip(sR, clampCeiling);

            channelL[i] = sL;
            channelR[i] = sR;

            blockPeakL = std::max(blockPeakL, std::abs(sL));
            blockPeakR = std::max(blockPeakR, std::abs(sR));
        }

        // Update peak telemetry
        if (std::isnan(blockPeakL) || std::isinf(blockPeakL)) blockPeakL = 0.0f;
        if (std::isnan(blockPeakR) || std::isinf(blockPeakR)) blockPeakR = 0.0f;
        outPeakL.store(blockPeakL, std::memory_order_relaxed);
        outPeakR.store(blockPeakR, std::memory_order_relaxed);

        // Push output to visualizer
        visualizerOut.push(channelL, channelR, numSamples);
    }

    void setCompStyle(int styleIdx) noexcept
    {
        compEngine.setStyle(styleIdx);
    }

    int getCompStyle() const noexcept
    {
        return compEngine.getStyle();
    }

    float getGainReductionDb() const noexcept
    {
        return compEngine.getGainReductionDb();
    }

    float getOutPeakL() const noexcept { return outPeakL.load(std::memory_order_relaxed); }
    float getOutPeakR() const noexcept { return outPeakR.load(std::memory_order_relaxed); }

    bool isDrumBusActive() const noexcept
    {
        return AsanovSound::InterPluginDrumBus::getInstance().isBusActive();
    }

    float getDrumBusPeak() const noexcept
    {
        return AsanovSound::InterPluginDrumBus::getInstance().getLatestPeak();
    }

    const VisualizerRingBuffer& getVisualizerIn() const noexcept { return visualizerIn; }
    const VisualizerRingBuffer& getVisualizerOut() const noexcept { return visualizerOut; }

    void getLatestInputSamples(float* dest, int numSamples) const noexcept
    {
        visualizerIn.getSamples(dest, nullptr, numSamples);
    }

    void getLatestOutputSamples(float* destIn, float* destOut, int numSamples) const noexcept
    {
        visualizerIn.getSamples(destIn, nullptr, numSamples);
        visualizerOut.getSamples(destOut, nullptr, numSamples);
    }

    void getLatestErSamples(float* destIn, float* destOut, int numSamples) const noexcept
    {
        visualizerErIn.getSamples(destIn, nullptr, numSamples);
        visualizerErOut.getSamples(destOut, nullptr, numSamples);
    }

private:
    double sr = 44100.0;
    int blockSize = 512;

    EarlyReflectionsEngine erEngine;
    StudioEQFilterbank eqBank;
    FETCompressorEngine compEngine;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothOutputGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothSwellGain;

    std::atomic<float> outPeakL { 0.0f };
    std::atomic<float> outPeakR { 0.0f };

    VisualizerRingBuffer visualizerIn;
    VisualizerRingBuffer visualizerOut;
    VisualizerRingBuffer visualizerErIn;
    VisualizerRingBuffer visualizerErOut;
};

} // namespace RoomFix
