#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <algorithm>
#include <atomic>

namespace AsanovSound
{

/**
 * VocalRiderZeroUiDSP:
 * Waves-Style Zero-UI Feed-Forward Vocal Rider placed at the very start of the VocalFIX chain.
 *
 * Specifications:
 * - Zero-UI, 0 samples latency (pure feed-forward sidechain detector, no lookahead delay)
 * - Vocal Speech Band Sidechain: 12 dB/oct Butterworth HPF 180.0 Hz + LPF 4500.0 Hz on mono sum
 * - SPEED = FAST:
 *     * RMS Integrator: 15.0 ms exponential window
 *     * Fader Attack (attenuating loud bursts down): 12.0 ms
 *     * Fader Release (lifting quiet syllables / return to 0 dB): 65.0 ms
 * - Speech Activity Gate: kGateThresholdDb = -40.0 dBFS with 4.0 dB transition (-42.0 .. -38.0 dBFS)
 *   -> smoothly returns gain correction toward 0.0 dB during pauses / breaths
 * - RANGE = 24 dB (strictly clamped to [-12.0 dB, +12.0 dB]), Ride Ratio = 0.85f
 * - Target Level: -18.0 dBFS (AGGRESSIVE / MELODIC), -20.0 dBFS (BACKING)
 * - Real-Time Safe: Zero heap allocations, zero locks
 */
class VocalRiderZeroUiDSP
{
public:
    struct BiquadFilter
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float s1 = 0.0f, s2 = 0.0f;

        void reset() noexcept { s1 = 0.0f; s2 = 0.0f; }

        inline float process(float x) noexcept
        {
            const float y = b0 * x + s1;
            s1 = b1 * x - a1 * y + s2;
            s2 = b2 * x - a2 * y;
            return y;
        }

        static BiquadFilter makeHPF(double fs, float f0) noexcept
        {
            BiquadFilter f;
            const double safeFs = (fs > 1000.0) ? fs : 44100.0;
            const double w0 = 2.0 * 3.14159265358979323846 * (double)f0 / safeFs;
            const double alpha = std::sin(w0) / (2.0 * 0.70710678);
            const double cosw0 = std::cos(w0);
            const double a0 = 1.0 + alpha;
            f.b0 = (float)(((1.0 + cosw0) * 0.5) / a0);
            f.b1 = (float)((-(1.0 + cosw0)) / a0);
            f.b2 = (float)(((1.0 + cosw0) * 0.5) / a0);
            f.a1 = (float)((-2.0 * cosw0) / a0);
            f.a2 = (float)((1.0 - alpha) / a0);
            return f;
        }

        static BiquadFilter makeLPF(double fs, float f0) noexcept
        {
            BiquadFilter f;
            const double safeFs = (fs > 1000.0) ? fs : 44100.0;
            const double w0 = 2.0 * 3.14159265358979323846 * (double)f0 / safeFs;
            const double alpha = std::sin(w0) / (2.0 * 0.70710678);
            const double cosw0 = std::cos(w0);
            const double a0 = 1.0 + alpha;
            f.b0 = (float)(((1.0 - cosw0) * 0.5) / a0);
            f.b1 = (float)((1.0 - cosw0) / a0);
            f.b2 = (float)(((1.0 - cosw0) * 0.5) / a0);
            f.a1 = (float)((-2.0 * cosw0) / a0);
            f.a2 = (float)((1.0 - alpha) / a0);
            return f;
        }
    };

    VocalRiderZeroUiDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/) noexcept
    {
        currentSampleRate = (sampleRate > 8000.0) ? sampleRate : 44100.0;

        scHpf = BiquadFilter::makeHPF(currentSampleRate, 180.0f);
        scLpf = BiquadFilter::makeLPF(currentSampleRate, 4500.0f);

        // RMS envelope integrator: 15.0 ms
        rmsAlpha = 1.0f - std::exp(-1.0f / (float)(0.015 * currentSampleRate));

        // FAST ballistics: Attack 12.0 ms (downward ride on peaks), Release 65.0 ms (upward / return to 0 dB)
        faderAttackCoeff  = 1.0f - std::exp(-1.0f / (float)(0.012 * currentSampleRate));
        faderReleaseCoeff = 1.0f - std::exp(-1.0f / (float)(0.065 * currentSampleRate));

        reset();
    }

    void reset() noexcept
    {
        scHpf.reset();
        scLpf.reset();
        meanSquare = 0.0f;
        smoothedGainDb = 0.0f;
        currentGainDbTelemetry.store(0.0f, std::memory_order_relaxed);
    }

    void setMode(int mode) noexcept
    {
        activeMode = std::clamp(mode, 0, 2);
    }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        juce::ScopedNoDenormals noDenormals;

        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        if (numSamples <= 0 || numChannels <= 0)
            return;

        // Target Level per mode: Lead (AGGRESSIVE / MELODIC) = -18.0 dBFS, BACKING = -20.0 dBFS
        const float targetLevelDb = (activeMode == 2) ? -20.0f : -18.0f;

        constexpr float kGateCenterDb = -40.0f;
        constexpr float kGateWidthDb  = 4.0f;
        constexpr float kGateLowDb    = kGateCenterDb - (kGateWidthDb * 0.5f); // -42.0 dBFS
        constexpr float kRideRatio    = 0.85f;

        float* ch0 = buffer.getWritePointer(0);
        float* ch1 = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        for (int i = 0; i < numSamples; ++i)
        {
            float s0 = ch0[i];
            if (!std::isfinite(s0)) s0 = 0.0f;

            float s1 = s0;
            if (ch1 != nullptr)
            {
                s1 = ch1[i];
                if (!std::isfinite(s1)) s1 = 0.0f;
            }

            // Mono detector sum so stereo panorama stays strictly intact
            const float mono = (ch1 != nullptr) ? 0.5f * (s0 + s1) : s0;

            // Band-limit detector sidechain: 180 Hz HPF -> 4.5 kHz LPF
            float sc = scHpf.process(mono);
            sc = scLpf.process(sc);

            // 15.0 ms exponential RMS detector
            meanSquare += rmsAlpha * (sc * sc - meanSquare);
            const float speechLevelDb = (meanSquare > 1e-12f)
                ? (10.0f * std::log10(meanSquare))
                : -120.0f;

            // Soft speech activity gate (-42.0 .. -38.0 dBFS)
            const float speechActivity = std::clamp((speechLevelDb - kGateLowDb) / kGateWidthDb, 0.0f, 1.0f);

            // Ride computation with Range 24 dB ([-12.0, +12.0] dB)
            const float rawErrorDb = targetLevelDb - speechLevelDb;
            const float desiredGainDb = rawErrorDb * kRideRatio;
            const float gatedTargetGainDb = desiredGainDb * speechActivity;
            const float clampedTargetGainDb = std::clamp(gatedTargetGainDb, -12.0f, 12.0f);

            // Asymmetric FAST fader smoothing: 12 ms when pulling down (attenuation), 65 ms when lifting / returning to 0 dB
            const float coeff = (clampedTargetGainDb < smoothedGainDb) ? faderAttackCoeff : faderReleaseCoeff;
            smoothedGainDb += coeff * (clampedTargetGainDb - smoothedGainDb);

            const float gainLin = std::pow(10.0f, smoothedGainDb * 0.05f);
            ch0[i] = s0 * gainLin;
            if (ch1 != nullptr)
                ch1[i] = s1 * gainLin;
        }

        currentGainDbTelemetry.store(smoothedGainDb, std::memory_order_relaxed);
    }

    float getCurrentGainDb() const noexcept { return currentGainDbTelemetry.load(std::memory_order_relaxed); }
    int getLatencySamples() const noexcept { return 0; }

private:
    double currentSampleRate { 44100.0 };
    int activeMode { 0 };

    BiquadFilter scHpf;
    BiquadFilter scLpf;

    float rmsAlpha { 0.0015f };
    float faderAttackCoeff { 0.0018f };
    float faderReleaseCoeff { 0.00035f };

    float meanSquare { 0.0f };
    float smoothedGainDb { 0.0f };
    std::atomic<float> currentGainDbTelemetry { 0.0f };
};

} // namespace AsanovSound
