#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <algorithm>
#include <array>
#include <atomic>

namespace KickFixer
{

/**
 * RealtimeBiquad: Ultra-fast 2nd-order IIR biquad filter for sidechain processing
 */
struct RealtimeBiquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float s1 = 0.0f, s2 = 0.0f;

    void reset() noexcept { s1 = 0.0f; s2 = 0.0f; }

    static RealtimeBiquad makeBandPass(double sr, double freq, double q) noexcept
    {
        RealtimeBiquad f;
        double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        double sinw0 = std::sin(w0);
        double cosw0 = std::cos(w0);
        double alpha = sinw0 / (2.0 * q);
        double a0 = 1.0 + alpha;
        f.b0 = (float)(alpha / a0);
        f.b1 = 0.0f;
        f.b2 = (float)(-alpha / a0);
        f.a1 = (float)(-2.0 * cosw0 / a0);
        f.a2 = (float)((1.0 - alpha) / a0);
        return f;
    }

    static RealtimeBiquad makeHighPass(double sr, double freq, double q = 0.7071) noexcept
    {
        RealtimeBiquad f;
        double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        double sinw0 = std::sin(w0);
        double cosw0 = std::cos(w0);
        double alpha = sinw0 / (2.0 * q);
        double a0 = 1.0 + alpha;
        f.b0 = (float)(((1.0 + cosw0) / 2.0) / a0);
        f.b1 = (float)(-(1.0 + cosw0) / a0);
        f.b2 = (float)(((1.0 + cosw0) / 2.0) / a0);
        f.a1 = (float)(-2.0 * cosw0 / a0);
        f.a2 = (float)((1.0 - alpha) / a0);
        return f;
    }

    inline float process(float in) noexcept
    {
        float out = b0 * in + s1;
        s1 = b1 * in - a1 * out + s2;
        s2 = b2 * in - a2 * out;
        return out;
    }
};

/**
 * AutoLevelerDSP: Pure Real-Time Per-Hit Kick Leveler with 1.5 ms Lookahead Buffer
 *
 * Signal Flow:
 * 1. Fixed Lookahead Ring Buffer: exactly 1.5 ms delay (reported via setLatencySamples).
 * 2. Selective Sidechain Detection:
 *    - Sub-Band: 4th-order (24 dB/oct) Band-Pass filter (45–80 Hz, Q = 1.8).
 *    - Bleed-Band: High-Pass filter (2.5 kHz) covering 1.5–6.0 kHz snare crack & cymbal spill.
 * 3. Bleed-Rejection Logic:
 *    - Event is accepted as a kick only if: peakSub > -42.0 dBFS AND peakSub / (peakBleed + 1e-6) > 1.35.
 * 4. Half-Wave Low-End Peak Extractor:
 *    - Measures fundamental half-wave peak in 20–25 ms window after onset.
 * 5. Per-Hit Gain Modulation:
 *    - Target: -6 dBFS. deltaGainDb = clamp((targetDb - peakHitDb) * depth, -4 dB, +12 dB).
 *    - Pre-Attack: 1.5 ms (matches lookahead).
 *    - Hold: 45 ms.
 *    - Release: 80 ms to 0.0 dB.
 *    - Pauses: strictly 0.0 dB (no noise or spill boost).
 * 6. Safety Output Ceiling: strictly -1.0 dBFS (0.89125 linear clamp).
 */
class AutoLevelerDSP
{
public:
    AutoLevelerDSP() = default;

    void prepare(double sr, int /*samplesPerBlock*/)
    {
        sampleRate = sr > 0.0 ? sr : 44100.0;

        // Strictly 1.5 ms lookahead
        lookaheadSamples = (int)std::max(1, (int)std::round(0.0015 * sampleRate));

        // Sub-band: 4th-order band-pass (cascaded two 2nd-order sections at 60 Hz, Q = 1.8)
        subFilter1 = RealtimeBiquad::makeBandPass(sampleRate, 60.0, 1.8);
        subFilter2 = RealtimeBiquad::makeBandPass(sampleRate, 60.0, 1.8);

        // Bleed-band: 2nd-order High-Pass filter at 2500 Hz (covers 1.5 - 6.0 kHz bleed zone)
        bleedFilter = RealtimeBiquad::makeHighPass(sampleRate, 2500.0, 0.7071);

        // Filter coefficients for energy smoothing (attack 1.0 ms, release 15 ms)
        energyAttackCoeff = 1.0f - std::exp(-1.0f / (0.0010f * (float)sampleRate));
        energyReleaseCoeff = 1.0f - std::exp(-1.0f / (0.0150f * (float)sampleRate));

        // Half-wave measurement window: 22 ms
        measurementWindowSamples = (int)std::max(1, (int)std::round(0.022 * sampleRate));

        // Retrigger lockout: 70 ms
        lockoutSamples = (int)std::max(1, (int)std::round(0.070 * sampleRate));

        // Envelope stages in samples:
        preAttackSamples = lookaheadSamples; // 1.5 ms
        holdSamples = (int)std::max(1, (int)std::round(0.045 * sampleRate)); // 45 ms
        releaseSamples = (int)std::max(1, (int)std::round(0.080 * sampleRate)); // 80 ms

        reset();
    }

    void reset()
    {
        for (auto& chBuf : ringBuffer)
            chBuf.fill(0.0f);

        ringWritePos = 0;
        subFilter1.reset();
        subFilter2.reset();
        bleedFilter.reset();

        subEnergy = 0.0f;
        bleedEnergy = 0.0f;

        inMeasurement = false;
        measurementTimer = 0;
        hitMaxSubPeak = 0.0f;
        lockoutTimer = 0;

        envelopeState = EnvState::Idle;
        envelopeTimer = 0;
        currentGainDb = 0.0f;
        targetGainDb = 0.0f;
        envStartGainDb = 0.0f;

        currentGainDeltaMeter.store(0.0f, std::memory_order_relaxed);
        outputPeakMeter.store(0.0f, std::memory_order_relaxed);
        hitTriggeredFlag.store(false, std::memory_order_relaxed);
    }

    int getLatencySamples() const noexcept { return lookaheadSamples; }

    void setEvenAmount(float percent) noexcept
    {
        evenAmount.store(std::clamp(percent, 0.0f, 100.0f), std::memory_order_relaxed);
    }

    float getEvenAmount() const noexcept
    {
        return evenAmount.load(std::memory_order_relaxed);
    }

    void setBypassed(bool b) noexcept
    {
        isBypassedFlag.store(b, std::memory_order_release);
    }

    bool isBypassed() const noexcept
    {
        return isBypassedFlag.load(std::memory_order_relaxed);
    }

    float getCurrentGainDeltaDb() const noexcept
    {
        return currentGainDeltaMeter.load(std::memory_order_relaxed);
    }

    float getOutputPeak() const noexcept
    {
        return outputPeakMeter.load(std::memory_order_relaxed);
    }

    bool wasHitTriggered() noexcept
    {
        return hitTriggeredFlag.exchange(false, std::memory_order_relaxed);
    }

    float getLastDetectedPeakDb() const noexcept
    {
        return lastDetectedPeakDb.load(std::memory_order_relaxed);
    }

    float getLastCalculatedGainDb() const noexcept
    {
        return lastCalculatedGainDb.load(std::memory_order_relaxed);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        if (isBypassedFlag.load(std::memory_order_relaxed))
        {
            // When bypassed, delay through ring buffer to maintain host latency alignment
            for (int i = 0; i < numSamples; ++i)
            {
                size_t readPos = (ringWritePos + BufferSize - (size_t)lookaheadSamples) % BufferSize;
                for (int ch = 0; ch < numChannels; ++ch)
                {
                    float inS = buffer.getSample(ch, i);
                    float outS = ringBuffer[(size_t)ch % 2][readPos];
                    ringBuffer[(size_t)ch % 2][ringWritePos] = inS;
                    buffer.setSample(ch, i, outS);
                }
                ringWritePos = (ringWritePos + 1) % BufferSize;
            }
            currentGainDeltaMeter.store(0.0f, std::memory_order_relaxed);
            outputPeakMeter.store(0.0f, std::memory_order_relaxed);
            return;
        }

        const float depth = evenAmount.load(std::memory_order_relaxed) * 0.01f;
        const float thresholdLinear = 0.00794328f; // -42.0 dBFS
        const float bleedRatioMin = 1.35f;
        const float ceilingLinear = 0.8912509f; // -1.0 dBFS strictly

        float blockMaxOutput = 0.0f;
        float lastGainDelta = currentGainDb;

        for (int i = 0; i < numSamples; ++i)
        {
            float sL = buffer.getSample(0, i);
            float sR = numChannels > 1 ? buffer.getSample(1, i) : sL;
            float monoIn = 0.5f * (sL + sR);

            // 1. Sidechain Band-Pass Filtering
            float subFiltered = subFilter2.process(subFilter1.process(monoIn));
            float bleedFiltered = bleedFilter.process(monoIn);

            float subAbs = std::abs(subFiltered);
            float bleedAbs = std::abs(bleedFiltered);

            // Envelope tracking
            subEnergy += (subAbs > subEnergy ? energyAttackCoeff : energyReleaseCoeff) * (subAbs - subEnergy);
            bleedEnergy += (bleedAbs > bleedEnergy ? energyAttackCoeff : energyReleaseCoeff) * (bleedAbs - bleedEnergy);

            // 2. Lockout Countdown
            if (lockoutTimer > 0)
                --lockoutTimer;

            // 3. Bleed Rejection & Hit Onset Detection
            bool isKickCandidate = (subEnergy > thresholdLinear) &&
                                   ((subEnergy / (bleedEnergy + 1e-6f)) > bleedRatioMin);

            if (isKickCandidate && lockoutTimer == 0 && !inMeasurement)
            {
                inMeasurement = true;
                measurementTimer = measurementWindowSamples;
                hitMaxSubPeak = subAbs;
                lockoutTimer = lockoutSamples;
            }

            // 4. Half-Wave Low-End Peak Extractor
            if (inMeasurement)
            {
                if (subAbs > hitMaxSubPeak)
                    hitMaxSubPeak = subAbs;

                if (--measurementTimer <= 0)
                {
                    inMeasurement = false;

                    // Convert half-wave peak to dBFS
                    float hitDb = juce::Decibels::gainToDecibels(hitMaxSubPeak, -80.0f);
                    lastDetectedPeakDb.store(hitDb, std::memory_order_relaxed);

                    // Target: -6.0 dBFS
                    // deltaGainDb = (targetDb - hitDb) * depth
                    float rawDelta = (-6.0f - hitDb) * depth;
                    targetGainDb = std::clamp(rawDelta, -4.0f, 12.0f);
                    lastCalculatedGainDb.store(targetGainDb, std::memory_order_relaxed);

                    // Trigger gain envelope: start Pre-Attack
                    envelopeState = EnvState::PreAttack;
                    envelopeTimer = preAttackSamples;
                    envStartGainDb = currentGainDb;

                    hitTriggeredFlag.store(true, std::memory_order_relaxed);
                }
            }

            // 5. Per-Hit Gain Envelope Generator
            switch (envelopeState)
            {
                case EnvState::Idle:
                {
                    // In pauses between hits, strictly 0.0 dB
                    currentGainDb = 0.0f;
                    break;
                }
                case EnvState::PreAttack:
                {
                    // Ramp smoothly from envStartGainDb to targetGainDb over 1.5 ms
                    if (preAttackSamples > 0)
                    {
                        float progress = 1.0f - ((float)envelopeTimer / (float)preAttackSamples);
                        currentGainDb = envStartGainDb + progress * (targetGainDb - envStartGainDb);
                    }
                    else
                    {
                        currentGainDb = targetGainDb;
                    }

                    if (--envelopeTimer <= 0)
                    {
                        envelopeState = EnvState::Hold;
                        envelopeTimer = holdSamples;
                        currentGainDb = targetGainDb;
                    }
                    break;
                }
                case EnvState::Hold:
                {
                    // Hold targetGainDb for 45 ms
                    currentGainDb = targetGainDb;
                    if (--envelopeTimer <= 0)
                    {
                        envelopeState = EnvState::Release;
                        envelopeTimer = releaseSamples;
                        envStartGainDb = targetGainDb;
                    }
                    break;
                }
                case EnvState::Release:
                {
                    // Smoothly decay back to 0.0 dB over 80 ms
                    if (releaseSamples > 0)
                    {
                        float progress = 1.0f - ((float)envelopeTimer / (float)releaseSamples);
                        float sProgress = 0.5f * (1.0f - std::cos(juce::MathConstants<float>::pi * progress));
                        currentGainDb = envStartGainDb * (1.0f - sProgress);
                    }
                    else
                    {
                        currentGainDb = 0.0f;
                    }

                    if (--envelopeTimer <= 0)
                    {
                        envelopeState = EnvState::Idle;
                        currentGainDb = 0.0f;
                    }
                    break;
                }
            }

            lastGainDelta = currentGainDb;
            float gainLinear = juce::Decibels::decibelsToGain(currentGainDb);

            // 6. Lookahead Ring Buffer Delay + Gain Application
            size_t readPos = (ringWritePos + BufferSize - (size_t)lookaheadSamples) % BufferSize;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float inSample = buffer.getSample(ch, i);
                float delayedSample = ringBuffer[(size_t)ch % 2][readPos];
                ringBuffer[(size_t)ch % 2][ringWritePos] = inSample;

                // VCA Modulation
                float leveledSample = delayedSample * gainLinear;

                // Safety Output Clamp at -1.0 dBFS
                float clampedSample = std::clamp(leveledSample, -ceilingLinear, ceilingLinear);

                buffer.setSample(ch, i, clampedSample);
                blockMaxOutput = std::max(blockMaxOutput, std::abs(clampedSample));
            }

            ringWritePos = (ringWritePos + 1) % BufferSize;
        }

        currentGainDeltaMeter.store(lastGainDelta, std::memory_order_relaxed);
        outputPeakMeter.store(blockMaxOutput, std::memory_order_relaxed);
    }

private:
    static constexpr size_t BufferSize = 8192;
    std::array<std::array<float, BufferSize>, 2> ringBuffer {};
    size_t ringWritePos = 0;

    double sampleRate = 44100.0;
    int lookaheadSamples = 66;

    RealtimeBiquad subFilter1;
    RealtimeBiquad subFilter2;
    RealtimeBiquad bleedFilter;

    float subEnergy = 0.0f;
    float bleedEnergy = 0.0f;
    float energyAttackCoeff = 0.05f;
    float energyReleaseCoeff = 0.005f;

    bool inMeasurement = false;
    int measurementWindowSamples = 970;
    int measurementTimer = 0;
    float hitMaxSubPeak = 0.0f;
    int lockoutSamples = 3087;
    int lockoutTimer = 0;

    enum class EnvState { Idle, PreAttack, Hold, Release };
    EnvState envelopeState = EnvState::Idle;
    int envelopeTimer = 0;
    int preAttackSamples = 66;
    int holdSamples = 1985;
    int releaseSamples = 3528;

    float currentGainDb = 0.0f;
    float targetGainDb = 0.0f;
    float envStartGainDb = 0.0f;

    std::atomic<float> evenAmount { 100.0f }; // 0 to 100%
    std::atomic<bool> isBypassedFlag { false };

    std::atomic<float> currentGainDeltaMeter { 0.0f };
    std::atomic<float> outputPeakMeter { 0.0f };
    std::atomic<bool> hitTriggeredFlag { false };
    std::atomic<float> lastDetectedPeakDb { -20.0f };
    std::atomic<float> lastCalculatedGainDb { 0.0f };
};

} // namespace KickFixer
