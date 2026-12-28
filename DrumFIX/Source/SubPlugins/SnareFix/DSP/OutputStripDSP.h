#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include <array>

namespace SnareFix
{

/**
 * FastBiquad: Ultra-fast direct form II transposed biquad IIR filter.
 * Zero dynamic allocations, real-time audio thread safe.
 */
struct OutputStripBiquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float s1 = 0.0f, s2 = 0.0f;

    void reset() noexcept { s1 = 0.0f; s2 = 0.0f; }

    static OutputStripBiquad makeHPF(double sr, double freq, double q = 0.7071) noexcept
    {
        OutputStripBiquad f;
        double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        double cosw0 = std::cos(w0);
        double sinw0 = std::sin(w0);
        double alpha = sinw0 / (2.0 * q);
        double a0 = 1.0 + alpha;
        f.b0 = (float)(((1.0 + cosw0) / 2.0) / a0);
        f.b1 = (float)(-(1.0 + cosw0) / a0);
        f.b2 = (float)(((1.0 + cosw0) / 2.0) / a0);
        f.a1 = (float)(-2.0 * cosw0 / a0);
        f.a2 = (float)((1.0 - alpha) / a0);
        return f;
    }

    static OutputStripBiquad makeLPF(double sr, double freq, double q = 0.7071) noexcept
    {
        OutputStripBiquad f;
        double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        double cosw0 = std::cos(w0);
        double sinw0 = std::sin(w0);
        double alpha = sinw0 / (2.0 * q);
        double a0 = 1.0 + alpha;
        f.b0 = (float)(((1.0 - cosw0) / 2.0) / a0);
        f.b1 = (float)((1.0 - cosw0) / a0);
        f.b2 = (float)(((1.0 - cosw0) / 2.0) / a0);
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
 * FastFirstOrderHPF: 1st-order High-Pass Filter (6 dB/oct) via Bilinear Transform.
 * Unconditionally stable, minimum-phase.
 */
struct FastFirstOrderHPF
{
    float b0 = 1.0f, b1 = -1.0f;
    float a1 = 0.0f;
    float x1 = 0.0f, y1 = 0.0f;

    void reset() noexcept { x1 = 0.0f; y1 = 0.0f; }

    static FastFirstOrderHPF makeHPF(double sr, double freq) noexcept
    {
        FastFirstOrderHPF f;
        double K = std::tan(juce::MathConstants<double>::pi * freq / sr);
        f.b0 = (float)(1.0 / (1.0 + K));
        f.b1 = (float)(-1.0 / (1.0 + K));
        f.a1 = (float)((K - 1.0) / (1.0 + K));
        return f;
    }

    inline float process(float in) noexcept
    {
        float out = b0 * in + b1 * x1 - a1 * y1;
        x1 = in;
        y1 = out;
        return out;
    }
};

/**
 * OutputStripDSP: Final Output Strip Module for Kick Processing.
 *
 * Signal Flow:
 * Input -> Cascade 1: Hardcoded Cleanup Filters & Mid/Side 100 Hz Mono-Maker
 *       -> Cascade 2: Smoothed Output Gain Fader (-12 dB to +12 dB)
 *       -> Cascade 3: Hidden Transparent Adaptive Limiter (0.74 ms lookahead, -1.0 dBFS ceiling, 2.5 dB soft knee, 80-220 ms adaptive release)
 *       -> Final Hardware Safety Clamp at -1.0 dBFS (0.8912509f) -> Output
 *
 * Latency:
 * - 0.740 ms fixed lookahead latency reported to DAW via getLatencySamples().
 */
class OutputStripDSP
{
public:
    static constexpr float CeilingLinear = 0.891250938f; // -1.0 dBFS
    static constexpr float CeilingDb = -1.0f;
    static constexpr float KneeWidthDb = 2.5f;

    OutputStripDSP() = default;

    void prepare(double sr, int /*samplesPerBlock*/)
    {
        sampleRate = sr > 0.0 ? sr : 44100.0;

        // Fixed lookahead: strictly 0.740 ms (0.000740 s)
        lookaheadSamples = (int)std::max(1, (int)std::round(0.000740 * sampleRate));

        // Output Gain smoothing (~25 ms ramp)
        outputGainLinear.reset(sampleRate, 0.025);
        outputGainLinear.setCurrentAndTargetValue(1.0f);

        // Cascade 1 Filters recalculation
        // 1. Stereo Low-Cut: 40 Hz HPF 18 dB/oct (sub rumble protection)
        hpf25_2nd_L = OutputStripBiquad::makeHPF(sampleRate, 40.0, 1.0);
        hpf25_2nd_R = OutputStripBiquad::makeHPF(sampleRate, 40.0, 1.0);
        hpf25_1st_L = FastFirstOrderHPF::makeHPF(sampleRate, 40.0);
        hpf25_1st_R = FastFirstOrderHPF::makeHPF(sampleRate, 40.0);

        // 2. Stereo High-Cut: 20.0 kHz LPF (preserves snare wire sizzle & air up to Nyquist)
        double highCutFreq = std::min(20000.0, sampleRate * 0.46);
        lpf12k_L = OutputStripBiquad::makeLPF(sampleRate, highCutFreq, 0.7071);
        lpf12k_R = OutputStripBiquad::makeLPF(sampleRate, highCutFreq, 0.7071);

        // 3. Mid/Side 100 Hz Side HPF 18 dB/oct
        sideHpf100_2nd = OutputStripBiquad::makeHPF(sampleRate, 100.0, 1.0);
        sideHpf100_1st = FastFirstOrderHPF::makeHPF(sampleRate, 100.0);

        // Limiter coefficients
        // Smooth lookahead attack (~0.74 ms time constant)
        attackCoeff = 1.0f - std::exp(-2.5f / (float)lookaheadSamples);

        // Telemetry decay (~250 ms)
        meterDecayCoeff = std::exp(-1.0f / (0.250f * (float)sampleRate));

        reset();
    }

    void reset()
    {
        hpf25_2nd_L.reset();
        hpf25_2nd_R.reset();
        hpf25_1st_L.reset();
        hpf25_1st_R.reset();

        lpf12k_L.reset();
        lpf12k_R.reset();

        sideHpf100_2nd.reset();
        sideHpf100_1st.reset();

        delayBufferL.fill(0.0f);
        delayBufferR.fill(0.0f);
        delayReadPos = 0;
        delayWritePos = (size_t)lookaheadSamples & BufferMask;

        gainReductionFactor = 1.0f;
        hitDensityTracker = 0.0f;
        currentGrDb = 0.0f;
        safetyIndicatorHoldSamples = 0;

        peakL = 0.0f;
        peakR = 0.0f;
    }

    std::atomic<bool> isBypassedFlag { false };
    void setBypassed(bool b) noexcept { isBypassedFlag.store(b, std::memory_order_release); }
    bool isBypassed() const noexcept { return isBypassedFlag.load(std::memory_order_relaxed); }

    int getLatencySamples() const noexcept { return lookaheadSamples; }

    void setOutputGainDb(float gainVal) noexcept
    {
        targetGainDb.store(gainVal, std::memory_order_relaxed);
        float lin = 0.0f;
        if (gainVal > 0.1f)
        {
            if (gainVal <= 75.0f)
            {
                float norm = gainVal / 75.0f;
                lin = std::pow(norm, 2.0f); // 0 at 0%, 1.0 (0 dB unity) at 75%
            }
            else
            {
                float norm = (gainVal - 75.0f) / 25.0f;
                const float maxLin = 3.9810717f; // +12 dB
                lin = 1.0f + norm * (maxLin - 1.0f);
            }
        }
        outputGainLinear.setTargetValue(lin);
    }

    float getOutputGainDb() const noexcept { return targetGainDb.load(std::memory_order_relaxed); }
    float getGainReductionDb() const noexcept { return currentGrDb.load(std::memory_order_relaxed); }
    bool isSafetyActive() const noexcept { return isSafetyLimiting.load(std::memory_order_relaxed); }
    bool isLimiterActive() const noexcept { return isSafetyLimiting.load(std::memory_order_relaxed); }
    float getPeakL() const noexcept { return peakL.load(std::memory_order_relaxed); }
    float getPeakR() const noexcept { return peakR.load(std::memory_order_relaxed); }
    float getOutputPeakL() const noexcept { return peakL.load(std::memory_order_relaxed); }
    float getOutputPeakR() const noexcept { return peakR.load(std::memory_order_relaxed); }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();

        if (numSamples <= 0 || numChannels <= 0)
            return;

        const bool bypassed = isBypassed();
        float* chL = buffer.getWritePointer(0);
        float* chR = numChannels > 1 ? buffer.getWritePointer(1) : nullptr;

        const float invSqrt2 = 0.70710678f;
        float blockMaxGR = 0.0f;
        float blockMaxPeakL = 0.0f;
        float blockMaxPeakR = 0.0f;

        // Adaptive release time constants
        const float sampleRateF = (float)sampleRate;
        const float densityDecay = std::exp(-1.0f / (1.5f * sampleRateF));

        for (int i = 0; i < numSamples; ++i)
        {
            float sL = chL[i];
            float sR = chR ? chR[i] : sL;

            if (!bypassed)
            {
                // =================================================================
                // CASCADE 1: Hardcoded Cleanup Filters & Mid/Side 100 Hz Mono-Maker
                // =================================================================
                // 1. Stereo Low-Cut (25 Hz HPF, 18 dB/oct)
                sL = hpf25_1st_L.process(hpf25_2nd_L.process(sL));
                sR = hpf25_1st_R.process(hpf25_2nd_R.process(sR));

                // 2. Stereo High-Cut (12 kHz LPF, 12 dB/oct)
                sL = lpf12k_L.process(sL);
                sR = lpf12k_R.process(sR);

                // 3. Mid/Side 100 Hz Bass Mono-Maker (only applicable if stereo)
                if (numChannels > 1)
                {
                    float mid  = (sL + sR) * invSqrt2;
                    float side = (sL - sR) * invSqrt2;

                    // 100 Hz HPF 18 dB/oct on Side channel
                    side = sideHpf100_1st.process(sideHpf100_2nd.process(side));

                    // Recombine to L/R
                    sL = (mid + side) * invSqrt2;
                    sR = (mid - side) * invSqrt2;
                }

                // =================================================================
                // CASCADE 2: Output Gain Fader
                // =================================================================
                float gain = outputGainLinear.getNextValue();
                sL *= gain;
                sR *= gain;
            }

            // =================================================================
            // CASCADE 3: Hidden Adaptive Limiter (0.74 ms Lookahead & Soft Knee)
            // =================================================================
            // Dry audio goes into lookahead ring buffer
            delayBufferL[delayWritePos] = sL;
            delayBufferR[delayWritePos] = sR;

            float delayedL = delayBufferL[delayReadPos];
            float delayedR = delayBufferR[delayReadPos];

            delayWritePos = (delayWritePos + 1) & BufferMask;
            delayReadPos  = (delayReadPos  + 1) & BufferMask;

            if (bypassed)
            {
                chL[i] = delayedL;
                if (chR) chR[i] = delayedR;
                blockMaxPeakL = std::max(blockMaxPeakL, std::abs(delayedL));
                blockMaxPeakR = std::max(blockMaxPeakR, std::abs(delayedR));
                continue;
            }

            // Peak detector looking ahead on incoming sample (before delay)
            float lookaheadPeak = std::max(std::abs(sL), std::abs(sR));
            float peakDb = (lookaheadPeak > 1e-5f) ? (20.0f * std::log10(lookaheadPeak)) : -100.0f;

            // Quadratic 2.5 dB Soft Knee limiter characteristic
            // Threshold T = -1.0 dBFS, Knee W = 2.5 dB
            // Lower knee boundary = -2.25 dBFS, Upper boundary = +0.25 dBFS
            float targetGain = 1.0f;
            const float halfKnee = KneeWidthDb * 0.5f; // 1.25 dB
            const float lowerKnee = CeilingDb - halfKnee; // -2.25 dBFS
            const float upperKnee = CeilingDb + halfKnee; // +0.25 dBFS

            if (peakDb > lowerKnee)
            {
                float limitedDb = peakDb;
                if (peakDb <= upperKnee)
                {
                    // Inside soft knee curve
                    float excess = peakDb - lowerKnee;
                    limitedDb = peakDb - (excess * excess) / (2.0f * KneeWidthDb);
                }
                else
                {
                    // Above soft knee: hard ceiling limit
                    limitedDb = CeilingDb;
                }

                float grDb = peakDb - limitedDb;
                if (grDb > 0.0f)
                {
                    targetGain = std::pow(10.0f, -grDb * 0.05f);
                    hitDensityTracker += 0.001f;
                }
            }

            hitDensityTracker *= densityDecay;
            float clampedDensity = std::clamp(hitDensityTracker, 0.0f, 1.0f);

            // Auto-Release: 80 ms (sparse punch) to 220 ms (dense/sustained hits)
            float releaseMs = 80.0f + 140.0f * clampedDensity;
            float releaseCoeff = 1.0f - std::exp(-1.0f / ((releaseMs * 0.001f) * sampleRateF));

            // Envelope smoothing
            if (targetGain < gainReductionFactor)
                gainReductionFactor += (targetGain - gainReductionFactor) * attackCoeff;
            else
                gainReductionFactor += (targetGain - gainReductionFactor) * releaseCoeff;

            gainReductionFactor = std::clamp(gainReductionFactor, 0.0001f, 1.0f);

            // Apply limiter gain reduction to delayed audio
            float outL = delayedL * gainReductionFactor;
            float outR = delayedR * gainReductionFactor;

            // =================================================================
            // TRANSPARENT SOFT-CLIP SAFETY CEILING: -2.5 dBFS knee to -1.0 dBFS (0.8912509f)
            // =================================================================
            if (!std::isfinite(outL)) outL = 0.0f;
            if (!std::isfinite(outR)) outR = 0.0f;
            constexpr float scKnee = 0.7498942f;
            constexpr float scRange = CeilingLinear - scKnee;
            if (float axL = std::abs(outL); axL > scKnee)
                outL = std::copysign(std::min(CeilingLinear, scKnee + scRange * std::tanh((axL - scKnee) / scRange)), outL);
            if (float axR = std::abs(outR); axR > scKnee)
                outR = std::copysign(std::min(CeilingLinear, scKnee + scRange * std::tanh((axR - scKnee) / scRange)), outR);

            chL[i] = outL;
            if (chR)
                chR[i] = outR;

            // Telemetry metrics
            float sampleGrDb = -20.0f * std::log10(std::max(gainReductionFactor, 0.0001f));
            blockMaxGR = std::max(blockMaxGR, sampleGrDb);
            blockMaxPeakL = std::max(blockMaxPeakL, std::abs(outL));
            blockMaxPeakR = std::max(blockMaxPeakR, std::abs(outR));
        }

        // Update thread-safe telemetry
        float prevGr = currentGrDb.load(std::memory_order_relaxed);
        float nextGr = (blockMaxGR > prevGr) ? blockMaxGR : (prevGr * 0.92f);
        currentGrDb.store(nextGr, std::memory_order_relaxed);

        if (blockMaxGR > 0.05f)
        {
            safetyIndicatorHoldSamples = (int)(0.120 * sampleRate); // 120 ms visual hold
            isSafetyLimiting.store(true, std::memory_order_relaxed);
        }
        else
        {
            if (safetyIndicatorHoldSamples > 0)
                safetyIndicatorHoldSamples -= numSamples;
            else
                isSafetyLimiting.store(false, std::memory_order_relaxed);
        }

        if (std::isnan(blockMaxPeakL) || std::isinf(blockMaxPeakL)) blockMaxPeakL = 0.0f;
        if (std::isnan(blockMaxPeakR) || std::isinf(blockMaxPeakR)) blockMaxPeakR = 0.0f;
        float pL = peakL.load(std::memory_order_relaxed);
        float pR = peakR.load(std::memory_order_relaxed);
        if (std::isnan(pL) || std::isinf(pL)) pL = 0.0f;
        if (std::isnan(pR) || std::isinf(pR)) pR = 0.0f;
        peakL.store(std::max(blockMaxPeakL, pL * 0.90f), std::memory_order_relaxed);
        peakR.store(std::max(blockMaxPeakR, pR * 0.90f), std::memory_order_relaxed);
    }

private:
    double sampleRate = 44100.0;
    int lookaheadSamples = 33;

    std::atomic<float> targetGainDb { 0.0f };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGainLinear;

    // Filters
    OutputStripBiquad hpf25_2nd_L;
    OutputStripBiquad hpf25_2nd_R;
    FastFirstOrderHPF hpf25_1st_L;
    FastFirstOrderHPF hpf25_1st_R;

    OutputStripBiquad lpf12k_L;
    OutputStripBiquad lpf12k_R;

    OutputStripBiquad sideHpf100_2nd;
    FastFirstOrderHPF sideHpf100_1st;

    // Lookahead Ring Buffer (2048 samples, static allocation, zero heap allocation)
    static constexpr size_t BufferSize = 2048;
    static constexpr size_t BufferMask = BufferSize - 1;
    std::array<float, BufferSize> delayBufferL {};
    std::array<float, BufferSize> delayBufferR {};
    size_t delayWritePos = 0;
    size_t delayReadPos = 0;

    // Limiter state
    float gainReductionFactor = 1.0f;
    float attackCoeff = 0.0f;
    float meterDecayCoeff = 0.0f;
    float hitDensityTracker = 0.0f;
    int safetyIndicatorHoldSamples = 0;

    // Meters & Indicator
    std::atomic<float> currentGrDb { 0.0f };
    std::atomic<bool> isSafetyLimiting { false };
    std::atomic<float> peakL { 0.0f };
    std::atomic<float> peakR { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OutputStripDSP)
};

} // namespace SnareFix
