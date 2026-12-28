#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace BassFix
{

/**
 * DynamicResonanceDucker: Frequency-dependent dynamic resonance ducking at 65 Hz
 * Specifically designed for Kick-Bass fundamental collision resolution.
 * - Center Frequency: 65 Hz (Kick fundamental punch)
 * - Filter Type: Bell / Peak IIR Biquad
 * - Q: 2.5 (Narrow precision band, preserving sub < 45 Hz and warmth > 90 Hz)
 * - Maximum Ducking Depth: Strictly -5.0 dB
 * - Attack Time: 0.5 ms ultra-fast transient onset
 * - Recovery Time: 25 - 200 ms (User controlled via RECOVERY fader)
 * - Real-Time Safety: 100% lock-free, zero heap allocation
 */
class DynamicResonanceDucker
{
public:
    DynamicResonanceDucker() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = sampleRate > 1000.0 ? sampleRate : 44100.0;

        // Precompute constant trigonometric terms for 65 Hz, Q = 2.5
        const double f0 = 65.0;
        const double q  = 2.5;
        const double w0 = 2.0 * juce::MathConstants<double>::pi * f0 / currentSampleRate;

        cosW0 = (float)std::cos(w0);
        sinW0 = (float)std::sin(w0);
        alpha0 = sinW0 / (2.0f * (float)q);

        // Attack coefficient: 0.5 ms (0.0005s)
        attackCoeff = std::exp(-1.0f / (0.0005f * (float)currentSampleRate));

        // Fallback disconnect coefficient: 10 ms (0.010s)
        fallbackCoeff = std::exp(-1.0f / (0.010f * (float)currentSampleRate));

        updateReleaseCoeff();
        reset();
    }

    void reset() noexcept
    {
        s1 = 0.0f;
        s2 = 0.0f;
        currentGainReductionDb = 0.0f;
        smoothedGainReductionDb.store(0.0f, std::memory_order_relaxed);
    }

    void setRecoveryTimeMs(float recoveryMs) noexcept
    {
        float clamped = std::clamp(recoveryMs, 25.0f, 200.0f);
        if (std::abs(clamped - targetRecoveryMs) > 0.05f)
        {
            targetRecoveryMs = clamped;
            updateReleaseCoeff();
        }
    }

    float getRecoveryTimeMs() const noexcept
    {
        return targetRecoveryMs;
    }

    float getCurrentGainReductionDb() const noexcept
    {
        return smoothedGainReductionDb.load(std::memory_order_relaxed);
    }

    /**
     * Process a mono audio block
     */
    void process(float* channelData, int numSamples, bool isKickConnected, bool isKickHit, float kickPeak) noexcept
    {
        if (channelData == nullptr || numSamples <= 0)
            return;

        // Determine target ducking in dB
        float targetDb = 0.0f;
        if (isKickConnected && (isKickHit || kickPeak > 0.03162277f)) // -30 dBFS threshold
        {
            targetDb = -5.0f;
        }

        const float relCoeff = isKickConnected ? releaseCoeff : fallbackCoeff;

        for (int i = 0; i < numSamples; ++i)
        {
            // Ballistics: 0.5 ms attack, user-specified recovery
            if (targetDb < currentGainReductionDb)
            {
                currentGainReductionDb = attackCoeff * currentGainReductionDb + (1.0f - attackCoeff) * targetDb;
            }
            else
            {
                currentGainReductionDb = relCoeff * currentGainReductionDb + (1.0f - relCoeff) * targetDb;
            }

            // Calculate Bell Biquad coefficients for current gain reduction
            // A = 10^(gainDb / 40)
            float A = std::pow(10.0f, currentGainReductionDb * 0.025f);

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

            // Direct Form II Transposed filter
            float in = channelData[i];
            float out = normB0 * in + s1;
            s1 = normB1 * in - normA1 * out + s2;
            s2 = normB2 * in - normA2 * out;

            channelData[i] = out;
        }

        smoothedGainReductionDb.store(currentGainReductionDb, std::memory_order_relaxed);
    }

private:
    void updateReleaseCoeff() noexcept
    {
        float recSec = targetRecoveryMs * 0.001f;
        releaseCoeff = std::exp(-1.0f / (recSec * (float)currentSampleRate));
    }

    double currentSampleRate = 44100.0;
    float targetRecoveryMs = 50.0f;

    float cosW0 = 1.0f;
    float sinW0 = 0.0f;
    float alpha0 = 0.0f;

    float attackCoeff = 0.95f;
    float releaseCoeff = 0.999f;
    float fallbackCoeff = 0.99f;

    float currentGainReductionDb = 0.0f;
    std::atomic<float> smoothedGainReductionDb { 0.0f };

    // Filter states (Direct Form II Transposed)
    float s1 = 0.0f;
    float s2 = 0.0f;
};

} // namespace BassFix
