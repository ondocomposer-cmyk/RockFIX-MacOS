#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * RhythmEqualizerDSP: Precision Studio Rhythm Guitar Equalizer.
 * 
 * Includes:
 * 1. Hardcoded Protective Filters:
 *    - Infrasonic Low Cut: 75 Hz (18 dB/oct Butterworth 3rd-order: 2nd-order Q=1.0 + 1st-order)
 *    - Ultrasonic High Cut: 11.5 kHz (12 dB/oct Butterworth 2nd-order Q=0.7071)
 * 2. User-Faced Surgical Bands + Dual-Zone Harshness Suppression:
 *    - CLARITY: Bell 280 Hz (Q=1.2, 0.0 to -4.0 dB cut)
 *    - TIGHT: Dynamic Bell 105 Hz (Q=1.4, sidechain bandpass detector, dynamic reduction 0.0 to -5.0 dB)
 *    - DEPTH: Bell 1.3 kHz (Q=1.1, -3.0 dB recessed to +3.5 dB upfront)
 *    - BITE: Bell 2.8 kHz (Q=1.3, 0.0 to +3.0 dB pick attack boost)
 *    - HARSH (rhy_dist_harsh 0..1):
 *        * Cascade A: Dynamic Bell/Notch 4.0 kHz (Q=4.5, 4.0 kHz Q=3.5 SC BP, 5ms/60ms env, 0..-5.5 dB)
 *        * Cascade B: Static Bell 7.5 kHz (Q=1.8, 0..-3.0 dB) + Adaptive 12 dB/oct LPF (11.5 kHz -> 9.6 kHz)
 */
class RhythmEqualizerDSP
{
public:
    struct BiquadCoeffs
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;

        static BiquadCoeffs makePeak(double fs, float f0, float Q, float gainDb)
        {
            BiquadCoeffs c;
            if (std::abs(gainDb) < 0.01f)
                return c;

            const double A = std::pow(10.0, (double)gainDb / 40.0);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0 / fs;
            const double alpha = std::sin(w0) / (2.0 * (double)Q);
            const double cosw0 = std::cos(w0);

            const double a0 = 1.0 + alpha / A;
            c.b0 = (float)((1.0 + alpha * A) / a0);
            c.b1 = (float)((-2.0 * cosw0) / a0);
            c.b2 = (float)((1.0 - alpha * A) / a0);
            c.a1 = (float)((-2.0 * cosw0) / a0);
            c.a2 = (float)((1.0 - alpha / A) / a0);
            return c;
        }

        static BiquadCoeffs makeHPF(double fs, float f0, float Q)
        {
            BiquadCoeffs c;
            const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0 / fs;
            const double alpha = std::sin(w0) / (2.0 * (double)Q);
            const double cosw0 = std::cos(w0);

            const double a0 = 1.0 + alpha;
            c.b0 = (float)(((1.0 + cosw0) * 0.5) / a0);
            c.b1 = (float)((-(1.0 + cosw0)) / a0);
            c.b2 = (float)(((1.0 + cosw0) * 0.5) / a0);
            c.a1 = (float)((-2.0 * cosw0) / a0);
            c.a2 = (float)((1.0 - alpha) / a0);
            return c;
        }

        static BiquadCoeffs makeLPF(double fs, float f0, float Q)
        {
            BiquadCoeffs c;
            const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0 / fs;
            const double alpha = std::sin(w0) / (2.0 * (double)Q);
            const double cosw0 = std::cos(w0);

            const double a0 = 1.0 + alpha;
            c.b0 = (float)(((1.0 - cosw0) * 0.5) / a0);
            c.b1 = (float)((1.0 - cosw0) / a0);
            c.b2 = (float)(((1.0 - cosw0) * 0.5) / a0);
            c.a1 = (float)((-2.0 * cosw0) / a0);
            c.a2 = (float)((1.0 - alpha) / a0);
            return c;
        }

        static BiquadCoeffs makeBPF(double fs, float f0, float Q)
        {
            BiquadCoeffs c;
            const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0 / fs;
            const double alpha = std::sin(w0) / (2.0 * (double)Q);
            const double cosw0 = std::cos(w0);

            const double a0 = 1.0 + alpha;
            c.b0 = (float)(alpha / a0);
            c.b1 = 0.0f;
            c.b2 = (float)(-alpha / a0);
            c.a1 = (float)((-2.0 * cosw0) / a0);
            c.a2 = (float)((1.0 - alpha) / a0);
            return c;
        }
    };

    struct FirstOrderHPFCoeffs
    {
        float b0 = 1.0f, b1 = -1.0f, a1 = 0.0f;

        static FirstOrderHPFCoeffs make(double fs, float f0)
        {
            FirstOrderHPFCoeffs c;
            const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0;
            const double T = 1.0 / fs;
            const double denom = 2.0 + w0 * T;
            c.b0 = (float)(2.0 / denom);
            c.b1 = (float)(-2.0 / denom);
            c.a1 = (float)((w0 * T - 2.0) / denom);
            return c;
        }
    };

    struct FilterState
    {
        float s1 = 0.0f, s2 = 0.0f;
        void reset() { s1 = 0.0f; s2 = 0.0f; }

        inline float process(const BiquadCoeffs& c, float x) noexcept
        {
            const float y = c.b0 * x + s1;
            s1 = c.b1 * x - c.a1 * y + s2;
            s2 = c.b2 * x - c.a2 * y;
            return y;
        }
    };

    struct FirstOrderState
    {
        float s1 = 0.0f;
        void reset() { s1 = 0.0f; }

        inline float process(const FirstOrderHPFCoeffs& c, float x) noexcept
        {
            const float y = c.b0 * x + s1;
            s1 = c.b1 * x - c.a1 * y;
            return y;
        }
    };

    RhythmEqualizerDSP() = default;

    void prepare(double newSampleRate, int /*samplesPerBlock*/)
    {
        sampleRate = (newSampleRate > 1000.0) ? newSampleRate : 44100.0;

        // 1. Hardcoded 75 Hz 18 dB/oct Low Cut (2nd-order Q=1.0 + 1st-order)
        hpf2ndCoeffs = BiquadCoeffs::makeHPF(sampleRate, 75.0f, 1.0f);
        hpf1stCoeffs = FirstOrderHPFCoeffs::make(sampleRate, 75.0f);

        // 2. Hardcoded 11.5 kHz 12 dB/oct High Cut (2nd-order Q=0.7071)
        lpf2ndCoeffs = BiquadCoeffs::makeLPF(sampleRate, 11500.0f, 0.7071f);

        // 3. Hardcoded De-Harsh Notch 4.1 kHz (-1.5 dB, Q=4.5) to permanently tame Vintage 30 fizz
        deharshCoeffs = BiquadCoeffs::makePeak(sampleRate, 4100.0f, 4.5f, -1.5f);

        // Dynamic detector bandpass at 105 Hz
        tightBpfCoeffs = BiquadCoeffs::makeBPF(sampleRate, 105.0f, 2.0f);

        // Dynamic detector envelope constants: Attack 2 ms, Release 60 ms
        tightAttackCoeff = 1.0f - std::exp(-1.0f / (float)(sampleRate * 0.002));
        tightReleaseCoeff = 1.0f - std::exp(-1.0f / (float)(sampleRate * 0.060));

        // HARSH Cascade A: Sidechain bandpass at 4.0 kHz (Q=3.5), Attack 5.0 ms, Release 60.0 ms
        harshBpfCoeffs = BiquadCoeffs::makeBPF(sampleRate, 4000.0f, 3.5f);
        harshAttackCoeff = 1.0f - std::exp(-1.0f / (float)(sampleRate * 0.005));
        harshReleaseCoeff = 1.0f - std::exp(-1.0f / (float)(sampleRate * 0.060));

        // 20 ms smoothing ramp for rhy_dist_harsh
        harshSmoothed.reset(sampleRate, 0.020);
        harshSmoothed.setCurrentAndTargetValue(harshTarget);

        lastLpfFreqHz = -1.0f;
        lastFizzCutDb = 999.0f;

        reset();
        updateFilterCoeffs(true);
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            hpf2ndState[ch].reset();
            hpf1stState[ch].reset();
            lpf2ndState[ch].reset();
            deharshState[ch].reset();
            clarityState[ch].reset();
            tightState[ch].reset();
            tightBpfState[ch].reset();
            depthState[ch].reset();
            biteState[ch].reset();
            harshBpfState[ch].reset();
            harshNotchState[ch].reset();
            harshFizzState[ch].reset();
            tightEnv[ch] = 0.0f;
            harshEnv[ch] = 0.0f;
        }
        currentTightReductionDb = 0.0f;
        currentHarshReductionDb = 0.0f;
        harshSmoothed.setCurrentAndTargetValue(harshTarget);
    }

    void setParameters(float clarityCutDb, float tightMaxCutDb, float depthGainDb, float biteGainDb, float harshAmount = 0.0f)
    {
        clarityDb = -std::clamp(clarityCutDb, 0.0f, 4.0f);          // 0 to -4 dB cut @ 280 Hz
        tightMaxReductionDb = std::clamp(tightMaxCutDb, 0.0f, 5.0f); // 0 to 5 dB reduction @ 105 Hz
        depthDb = std::clamp(depthGainDb, -3.0f, 3.5f);              // -3 to +3.5 dB @ 1.3 kHz
        biteDb = std::clamp(biteGainDb, 0.0f, 3.0f);                 // 0 to +3 dB @ 2.8 kHz
        harshTarget = std::clamp(harshAmount, 0.0f, 1.0f);           // 0..1 Dual-zone dynamic HARSH
        harshSmoothed.setTargetValue(harshTarget);

        updateFilterCoeffs(false);
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        const int numChannels = buffer.getNumChannels();
        if (numSamples == 0 || numChannels == 0)
            return;

        // Advance 20 ms parameter smoothing without allocations
        float smoothedHarsh = harshSmoothed.getCurrentValue();
        for (int i = 0; i < numSamples; ++i)
            smoothedHarsh = harshSmoothed.getNextValue();

        // Cascade B: Update adaptive 12 dB/oct High-Cut LPF (11500 Hz @ 0% -> 9600 Hz @ 100%) & 7.5 kHz Bell (0 -> -3.0 dB)
        const float targetLpfHz = 11500.0f - smoothedHarsh * (11500.0f - 9600.0f);
        if (std::abs(targetLpfHz - lastLpfFreqHz) > 1.0f)
        {
            lpf2ndCoeffs = BiquadCoeffs::makeLPF(sampleRate, targetLpfHz, 0.7071f);
            lastLpfFreqHz = targetLpfHz;
        }

        const float targetFizzCutDb = -3.0f * smoothedHarsh;
        if (std::abs(targetFizzCutDb - lastFizzCutDb) > 0.01f)
        {
            harshFizzCoeffs = BiquadCoeffs::makePeak(sampleRate, 7500.0f, 1.8f, targetFizzCutDb);
            lastFizzCutDb = targetFizzCutDb;
        }

        // Dynamic Bell (TIGHT @ 105 Hz) + Cascade A (HARSH @ 4.0 kHz) sidechain envelope detection
        float maxEnv = 0.0f;
        float maxHarshEnv = 0.0f;
        for (int ch = 0; ch < std::min(numChannels, 2); ++ch)
        {
            const float* readPtr = buffer.getReadPointer(ch);
            for (int i = 0; i < numSamples; ++i)
            {
                const float x = readPtr[i];
                const float bp = tightBpfState[ch].process(tightBpfCoeffs, x);
                const float absBp = std::abs(bp);
                const float coeff = (absBp > tightEnv[ch]) ? tightAttackCoeff : tightReleaseCoeff;
                tightEnv[ch] += coeff * (absBp - tightEnv[ch]);
                if (tightEnv[ch] > maxEnv)
                    maxEnv = tightEnv[ch];

                const float hbp = harshBpfState[ch].process(harshBpfCoeffs, x);
                const float absHbp = std::abs(hbp);
                const float hCoeff = (absHbp > harshEnv[ch]) ? harshAttackCoeff : harshReleaseCoeff;
                harshEnv[ch] += hCoeff * (absHbp - harshEnv[ch]);
                if (harshEnv[ch] > maxHarshEnv)
                    maxHarshEnv = harshEnv[ch];
            }
        }

        // Calculate TIGHT dynamic reduction: threshold ~ -18 dBFS (0.125)
        float targetTightRedDb = 0.0f;
        if (tightMaxReductionDb > 0.05f && maxEnv > 0.08f)
        {
            const float envDb = 20.0f * std::log10(maxEnv + 1e-6f);
            const float overshoot = envDb - (-20.0f);
            if (overshoot > 0.0f)
            {
                targetTightRedDb = std::clamp(overshoot * 0.6f, 0.0f, tightMaxReductionDb);
            }
        }

        // Smooth TIGHT dynamic reduction
        currentTightReductionDb += 0.05f * (targetTightRedDb - currentTightReductionDb);
        const BiquadCoeffs dynamicTightCoeffs = BiquadCoeffs::makePeak(sampleRate, 105.0f, 1.4f, -currentTightReductionDb);

        // Calculate HARSH Cascade A dynamic notch reduction @ 4.0 kHz (0.0 dB bypass when harsh == 0)
        float targetHarshRedDb = 0.0f;
        if (smoothedHarsh > 0.001f && maxHarshEnv > 0.02f)
        {
            const float envDb = 20.0f * std::log10(maxHarshEnv + 1e-6f);
            const float activity = std::clamp((envDb - (-32.0f)) / 14.0f, 0.0f, 1.0f);
            targetHarshRedDb = 5.5f * smoothedHarsh * activity;
        }
        if (smoothedHarsh <= 0.001f)
            currentHarshReductionDb = 0.0f;
        else
            currentHarshReductionDb += 0.15f * (targetHarshRedDb - currentHarshReductionDb);

        const BiquadCoeffs dynamicHarshCoeffs = (currentHarshReductionDb > 0.02f)
            ? BiquadCoeffs::makePeak(sampleRate, 4000.0f, 4.5f, -currentHarshReductionDb)
            : BiquadCoeffs();

        // Process audio channels
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const int stateCh = std::min(ch, 1);
            float* data = buffer.getWritePointer(ch);

            for (int i = 0; i < numSamples; ++i)
            {
                float x = data[i];

                // 1. Hardcoded 75 Hz 18 dB/oct Low Cut (2nd-order + 1st-order)
                x = hpf2ndState[stateCh].process(hpf2ndCoeffs, x);
                x = hpf1stState[stateCh].process(hpf1stCoeffs, x);

                // 2. Adaptive 11.5 kHz -> 9.6 kHz 12 dB/oct High Cut (HARSH Cascade B adaptive LPF)
                x = lpf2ndState[stateCh].process(lpf2ndCoeffs, x);

                // 3. Hardcoded De-Harsh Notch 4.1 kHz (-1.5 dB, Q=4.5)
                x = deharshState[stateCh].process(deharshCoeffs, x);

                // 4. CLARITY (Bell 280 Hz, 0 to -4 dB)
                x = clarityState[stateCh].process(clarityCoeffs, x);

                // 5. TIGHT (Dynamic Bell 105 Hz)
                x = tightState[stateCh].process(dynamicTightCoeffs, x);

                // 6. DEPTH (Bell 1.3 kHz, -3 to +3.5 dB)
                x = depthState[stateCh].process(depthCoeffs, x);

                // 7. BITE (Bell 2.8 kHz, 0 to +3 dB)
                x = biteState[stateCh].process(biteCoeffs, x);

                // 8. HARSH Cascade A: Dynamic Notch 4.0 kHz (Q=4.5, 0 to -5.5 dB)
                x = harshNotchState[stateCh].process(dynamicHarshCoeffs, x);

                // 9. HARSH Cascade B: Static Fizz Bell 7.5 kHz (Q=1.8, 0 to -3.0 dB)
                x = harshFizzState[stateCh].process(harshFizzCoeffs, x);

                data[i] = x;
            }
        }
    }

    float getCurrentTightReductionDb() const noexcept { return currentTightReductionDb; }
    float getCurrentHarshReductionDb() const noexcept { return currentHarshReductionDb; }
    float getCurrentLpfFreqHz() const noexcept { return lastLpfFreqHz > 0.0f ? lastLpfFreqHz : 11500.0f; }

private:
    void updateFilterCoeffs(bool forceAll)
    {
        if (forceAll || std::abs(clarityDb - lastClarityDb) > 0.02f)
        {
            clarityCoeffs = BiquadCoeffs::makePeak(sampleRate, 280.0f, 1.2f, clarityDb);
            lastClarityDb = clarityDb;
        }

        if (forceAll || std::abs(depthDb - lastDepthDb) > 0.02f)
        {
            depthCoeffs = BiquadCoeffs::makePeak(sampleRate, 1300.0f, 1.1f, depthDb);
            lastDepthDb = depthDb;
        }

        if (forceAll || std::abs(biteDb - lastBiteDb) > 0.02f)
        {
            biteCoeffs = BiquadCoeffs::makePeak(sampleRate, 2800.0f, 1.3f, biteDb);
            lastBiteDb = biteDb;
        }
    }

    double sampleRate = 44100.0;

    // Hardcoded protective filters
    BiquadCoeffs hpf2ndCoeffs;
    FirstOrderHPFCoeffs hpf1stCoeffs;
    BiquadCoeffs lpf2ndCoeffs;
    BiquadCoeffs deharshCoeffs;
    BiquadCoeffs tightBpfCoeffs;

    FilterState hpf2ndState[2];
    FirstOrderState hpf1stState[2];
    FilterState lpf2ndState[2];
    FilterState deharshState[2];
    FilterState tightBpfState[2];

    // User surgical bands
    BiquadCoeffs clarityCoeffs;
    BiquadCoeffs depthCoeffs;
    BiquadCoeffs biteCoeffs;

    FilterState clarityState[2];
    FilterState tightState[2];
    FilterState depthState[2];
    FilterState biteState[2];

    // Dynamic detector state
    float tightEnv[2] { 0.0f, 0.0f };
    float tightAttackCoeff = 0.01f;
    float tightReleaseCoeff = 0.001f;
    float currentTightReductionDb = 0.0f;

    // HARSH dual-zone filters & detector state
    BiquadCoeffs harshBpfCoeffs;
    BiquadCoeffs harshFizzCoeffs;
    FilterState harshBpfState[2];
    FilterState harshNotchState[2];
    FilterState harshFizzState[2];
    float harshEnv[2] { 0.0f, 0.0f };
    float harshAttackCoeff = 0.01f;
    float harshReleaseCoeff = 0.001f;
    float currentHarshReductionDb = 0.0f;
    float harshTarget = 0.0f;
    juce::SmoothedValue<float> harshSmoothed;
    float lastLpfFreqHz = -1.0f;
    float lastFizzCutDb = 999.0f;

    // Parameter values in dB
    float clarityDb = 0.0f;
    float tightMaxReductionDb = 0.0f;
    float depthDb = 0.0f;
    float biteDb = 0.0f;

    float lastClarityDb = 999.0f;
    float lastDepthDb = 999.0f;
    float lastBiteDb = 999.0f;

    JUCE_DECLARE_NON_COPYABLE(RhythmEqualizerDSP)
};

} // namespace GuitarFixDSP
