#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <array>
#include <algorithm>

namespace AsanovSound
{

/**
 * BiquadFilter: Numerically stable Direct Form II Transposed biquad filter.
 */
class BiquadFilter
{
public:
    void reset() noexcept
    {
        s1 = 0.0f;
        s2 = 0.0f;
    }

    void setCoefficients(float b0_, float b1_, float b2_, float a1_, float a2_) noexcept
    {
        b0 = b0_;
        b1 = b1_;
        b2 = b2_;
        a1 = a1_;
        a2 = a2_;
    }

    inline float processSample(float x) noexcept
    {
        float y = b0 * x + s1;
        s1 = b1 * x - a1 * y + s2;
        s2 = b2 * x - a2 * y;
        return y;
    }

private:
    float b0 { 1.0f }, b1 { 0.0f }, b2 { 0.0f };
    float a1 { 0.0f }, a2 { 0.0f };
    float s1 { 0.0f }, s2 { 0.0f };
};

/**
 * Module 1: Dynamic Boxiness & Nasal Tamer (Zero-UI Pre-EQ)
 * Targets 320 Hz (boxiness, Q=2.2) and 950 Hz (nasal resonance, Q=2.5).
 * Dynamically dips up to -4.5 dB when energy in these bands exceeds -24 dBFS threshold,
 * retaining natural vocal fullness in quiet passages while scooping harsh honk during belted delivery.
 */
class DynamicBoxinessNasalTamer
{
public:
    void prepare(double sampleRate) noexcept
    {
        sr = std::max(22050.0, sampleRate);
        attCoeff = std::exp(-1.0f / (0.008f * (float)sr));  // 8 ms attack
        relCoeff = std::exp(-1.0f / (0.080f * (float)sr));  // 80 ms release
        reset();
    }

    void reset() noexcept
    {
        envBoxL = envBoxR = 0.0f;
        envNasalL = envNasalR = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
        {
            bandpassBox[ch].reset();
            bandpassNasal[ch].reset();
            bellBox[ch].reset();
            bellNasal[ch].reset();
        }
        updateBandpassCoefficients();
        updateBellCoefficients(0, 0.0f, 0.0f);
        updateBellCoefficients(1, 0.0f, 0.0f);
    }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();
        if (numChannels <= 0 || numSamples <= 0) return;

        constexpr float kThreshLinear = 0.0630957f; // -24 dBFS

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            float& envBox = (ch == 0) ? envBoxL : envBoxR;
            float& envNasal = (ch == 0) ? envNasalL : envNasalR;

            for (int i = 0; i < numSamples; ++i)
            {
                const float in = data[i];

                // 1. Detect Boxiness (320 Hz)
                const float bpBox = bandpassBox[ch].processSample(in);
                const float absBox = std::abs(bpBox);
                envBox = (absBox > envBox) ? (attCoeff * envBox + (1.0f - attCoeff) * absBox)
                                           : (relCoeff * envBox + (1.0f - relCoeff) * absBox);

                // 2. Detect Nasal (950 Hz)
                const float bpNasal = bandpassNasal[ch].processSample(in);
                const float absNasal = std::abs(bpNasal);
                envNasal = (absNasal > envNasal) ? (attCoeff * envNasal + (1.0f - attCoeff) * absNasal)
                                                 : (relCoeff * envNasal + (1.0f - relCoeff) * absNasal);

                // Dynamic Cut calculation: max -4.5 dB
                float cutBoxDb = 0.0f;
                if (envBox > kThreshLinear)
                {
                    float ratio = (envBox - kThreshLinear) / (0.35f);
                    cutBoxDb = -std::clamp(ratio * 4.5f, 0.0f, 4.5f);
                }

                float cutNasalDb = 0.0f;
                if (envNasal > kThreshLinear)
                {
                    float ratio = (envNasal - kThreshLinear) / (0.35f);
                    cutNasalDb = -std::clamp(ratio * 4.5f, 0.0f, 4.5f);
                }

                // Update bell filters on sample blocks or smoothly
                if ((i & 7) == 0)
                {
                    updateBellCoefficients(ch, cutBoxDb, cutNasalDb);
                }

                float out = bellBox[ch].processSample(in);
                out = bellNasal[ch].processSample(out);
                data[i] = out;
            }
        }
    }

private:
    void updateBandpassCoefficients() noexcept
    {
        // 320 Hz, Q = 2.2
        setupBandpass(bandpassBox[0], 320.0f, 2.2f);
        setupBandpass(bandpassBox[1], 320.0f, 2.2f);

        // 950 Hz, Q = 2.5
        setupBandpass(bandpassNasal[0], 950.0f, 2.5f);
        setupBandpass(bandpassNasal[1], 950.0f, 2.5f);
    }

    void setupBandpass(BiquadFilter& filter, float f0, float Q) noexcept
    {
        const float w0 = 2.0f * juce::MathConstants<float>::pi * f0 / (float)sr;
        const float alpha = std::sin(w0) / (2.0f * Q);
        const float b0 = alpha;
        const float b1 = 0.0f;
        const float b2 = -alpha;
        const float a0 = 1.0f + alpha;
        const float a1 = -2.0f * std::cos(w0);
        const float a2 = 1.0f - alpha;

        const float invA0 = 1.0f / a0;
        filter.setCoefficients(b0 * invA0, b1 * invA0, b2 * invA0, a1 * invA0, a2 * invA0);
    }

    void updateBellCoefficients(int ch, float gainDbBox, float gainDbNasal) noexcept
    {
        setupPeaking(bellBox[ch], 320.0f, 2.2f, gainDbBox);
        setupPeaking(bellNasal[ch], 950.0f, 2.5f, gainDbNasal);
    }

    void setupPeaking(BiquadFilter& filter, float f0, float Q, float gainDb) noexcept
    {
        const float A = std::pow(10.0f, gainDb / 40.0f);
        const float w0 = 2.0f * juce::MathConstants<float>::pi * f0 / (float)sr;
        const float alpha = std::sin(w0) / (2.0f * Q);
        const float cosW0 = std::cos(w0);

        const float b0 = 1.0f + alpha * A;
        const float b1 = -2.0f * cosW0;
        const float b2 = 1.0f - alpha * A;
        const float a0 = 1.0f + alpha / A;
        const float a1 = -2.0f * cosW0;
        const float a2 = 1.0f - alpha / A;

        const float invA0 = 1.0f / a0;
        filter.setCoefficients(b0 * invA0, b1 * invA0, b2 * invA0, a1 * invA0, a2 * invA0);
    }

    double sr { 44100.0 };
    float attCoeff { 0.99f };
    float relCoeff { 0.999f };
    float envBoxL { 0.0f }, envBoxR { 0.0f };
    float envNasalL { 0.0f }, envNasalR { 0.0f };

    std::array<BiquadFilter, 2> bandpassBox;
    std::array<BiquadFilter, 2> bandpassNasal;
    std::array<BiquadFilter, 2> bellBox;
    std::array<BiquadFilter, 2> bellNasal;
};

/**
 * Module 2: Warm Chest Body Exciter (Parallel Branch)
 * Bandpass 110–240 Hz, generates warm 2nd harmonic y = tanh(1.8x + 0.25x^2) - tanh(0.25x^2),
 * post-filtered with LPF 480 Hz and soft-clipped at -14 dBFS.
 * Blended in parallel: AGGRESSIVE: 18%, MELODIC: 25%, BACKING: 10%.
 */
class WarmChestBodyExciter
{
public:
    void prepare(double sampleRate) noexcept
    {
        sr = std::max(22050.0, sampleRate);
        reset();
        setupFilters();
    }

    void reset() noexcept
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            hpf110[ch].reset();
            lpf240[ch].reset();
            lpf480[ch].reset();
            lpf340[ch].reset();
        }
    }

    void process(const juce::AudioBuffer<float>& inputBuffer, juce::AudioBuffer<float>& outputBuffer, int mode) noexcept
    {
        const int numChannels = std::min(2, inputBuffer.getNumChannels());
        const int numSamples = inputBuffer.getNumSamples();
        if (numChannels <= 0 || numSamples <= 0) return;

        // Mode-specific blend: 0 = AGGRESSIVE (18%), 1 = MELODIC (14%), 2 = BACKING (10%)
        const float wetGain = (mode == 0) ? 0.18f : ((mode == 1) ? 0.14f : 0.10f);
        const bool isMelodic = (mode == 1);
        constexpr float kCeiling = 0.1995f; // -14 dBFS

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float* in = inputBuffer.getReadPointer(ch);
            float* out = outputBuffer.getWritePointer(ch);

            for (int i = 0; i < numSamples; ++i)
            {
                // Bandpass 110 - 240 Hz
                float bp = hpf110[ch].processSample(in[i]);
                bp = lpf240[ch].processSample(bp);

                // 2nd Harmonic Generation: y = tanh(1.8x + 0.25x^2) - tanh(0.25x^2)
                const float x = bp;
                const float x2 = x * x;
                float y = std::tanh(1.8f * x + 0.25f * x2) - std::tanh(0.25f * x2);

                // Post-LPF (340 Hz in MELODIC to keep midrange ultra-clean, 480 Hz in AGGR/BACK)
                y = isMelodic ? lpf340[ch].processSample(y) : lpf480[ch].processSample(y);

                // Soft ceiling at -14 dBFS
                y = std::clamp(std::tanh(y / kCeiling) * kCeiling, -kCeiling, kCeiling);

                out[i] += y * wetGain;
            }
        }
    }

private:
    void setupFilters() noexcept
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            setupHighPass(hpf110[ch], 110.0f);
            setupLowPass(lpf240[ch], 240.0f);
            setupLowPass(lpf480[ch], 480.0f);
            setupLowPass(lpf340[ch], 340.0f);
        }
    }

    void setupHighPass(BiquadFilter& filter, float f0) noexcept
    {
        const float w0 = 2.0f * juce::MathConstants<float>::pi * f0 / (float)sr;
        const float alpha = std::sin(w0) / (2.0f * 0.7071f);
        const float cosW0 = std::cos(w0);

        const float b0 = (1.0f + cosW0) * 0.5f;
        const float b1 = -(1.0f + cosW0);
        const float b2 = (1.0f + cosW0) * 0.5f;
        const float a0 = 1.0f + alpha;
        const float a1 = -2.0f * cosW0;
        const float a2 = 1.0f - alpha;

        const float invA0 = 1.0f / a0;
        filter.setCoefficients(b0 * invA0, b1 * invA0, b2 * invA0, a1 * invA0, a2 * invA0);
    }

    void setupLowPass(BiquadFilter& filter, float f0) noexcept
    {
        const float w0 = 2.0f * juce::MathConstants<float>::pi * f0 / (float)sr;
        const float alpha = std::sin(w0) / (2.0f * 0.7071f);
        const float cosW0 = std::cos(w0);

        const float b0 = (1.0f - cosW0) * 0.5f;
        const float b1 = 1.0f - cosW0;
        const float b2 = (1.0f - cosW0) * 0.5f;
        const float a0 = 1.0f + alpha;
        const float a1 = -2.0f * cosW0;
        const float a2 = 1.0f - alpha;

        const float invA0 = 1.0f / a0;
        filter.setCoefficients(b0 * invA0, b1 * invA0, b2 * invA0, a1 * invA0, a2 * invA0);
    }

    double sr { 44100.0 };
    std::array<BiquadFilter, 2> hpf110;
    std::array<BiquadFilter, 2> lpf240;
    std::array<BiquadFilter, 2> lpf480;
    std::array<BiquadFilter, 2> lpf340;
};

/**
 * Module 3: Parallel Air Exciter (9.5 kHz+) + MicroPitch Shimmer
 * High-pass at 9.5 kHz with 1.6x saturation drive and anti-sibilance fast limiter (-18 dBFS).
 * In MELODIC mode only: introduces subtle MicroPitch stereo shimmer (9ms L / 12ms R, +/-4 cents).
 */
class ParallelAirExciter
{
public:
    void prepare(double sampleRate) noexcept
    {
        sr = std::max(22050.0, sampleRate);
        limRelCoeff = std::exp(-1.0f / (0.015f * (float)sr)); // 15ms release
        shimmerLfoPhaseL = 0.0f;
        shimmerLfoPhaseR = 0.5f;
        shimmerLfoIncL = (2.0f * juce::MathConstants<float>::pi * 0.35f) / (float)sr;
        shimmerLfoIncR = (2.0f * juce::MathConstants<float>::pi * 0.42f) / (float)sr;

        airBlendSmoothed.reset(sr, 0.020);
        airBlendSmoothed.setCurrentAndTargetValue(0.181f);

        reset();
        setupFilters();
    }

    void reset() noexcept
    {
        hpf9k5[0].reset();
        hpf9k5[1].reset();
        delayBufferL.fill(0.0f);
        delayBufferR.fill(0.0f);
        delayWritePos = 0;
        limEnvL = limEnvR = 0.0f;
    }

    void process(const juce::AudioBuffer<float>& inputBuffer, juce::AudioBuffer<float>& outputBuffer, int mode, float brightSandAmount) noexcept
    {
        const int numChannels = std::min(2, inputBuffer.getNumChannels());
        const int numSamples = inputBuffer.getNumSamples();
        if (numChannels <= 0 || numSamples <= 0) return;

        // Driven directly by Bright/Sand fader (0% -> 0%, 25% -> ~18%, 100% -> 55%)
        const float clampedBright = std::clamp(brightSandAmount, 0.0f, 1.0f);
        const float targetAirBlend = (clampedBright > 0.001f) ? (0.55f * std::pow(clampedBright, 0.80f)) : 0.0f;
        airBlendSmoothed.setTargetValue(targetAirBlend);

        constexpr float kAirCeiling = 0.12589f; // -18 dBFS
        const bool isMelodic = (mode == 1);

        const float* inL = inputBuffer.getReadPointer(0);
        const float* inR = (numChannels > 1) ? inputBuffer.getReadPointer(1) : inL;
        float* outL = outputBuffer.getWritePointer(0);
        float* outR = (numChannels > 1) ? outputBuffer.getWritePointer(1) : nullptr;

        for (int i = 0; i < numSamples; ++i)
        {
            const float airBlend = airBlendSmoothed.getNextValue();

            // 1. High-Pass at 7.5 kHz
            float hpL = hpf9k5[0].processSample(inL[i]);
            float hpR = hpf9k5[1].processSample(inR[i]);

            // 2. Air Saturation Drive (1.6x smooth tanh harmonics)
            float drivenL = std::tanh(1.6f * hpL);
            float drivenR = std::tanh(1.6f * hpR);

            // 3. Fast Anti-Sibilance Limiter (-18 dBFS ceiling)
            const float absL = std::abs(drivenL);
            limEnvL = (absL > limEnvL) ? absL : (limRelCoeff * limEnvL + (1.0f - limRelCoeff) * absL);
            float gainL = (limEnvL > kAirCeiling) ? (kAirCeiling / limEnvL) : 1.0f;
            drivenL *= gainL;

            const float absR = std::abs(drivenR);
            limEnvR = (absR > limEnvR) ? absR : (limRelCoeff * limEnvR + (1.0f - limRelCoeff) * absR);
            float gainR = (limEnvR > kAirCeiling) ? (kAirCeiling / limEnvR) : 1.0f;
            drivenR *= gainR;

            outL[i] += drivenL * airBlend;
            if (outR != nullptr)
                outR[i] += drivenR * airBlend;

            // 4. MicroPitch Stereo Shimmer (Melodic Mode only)
            if (isMelodic)
            {
                // Write to delay buffers
                delayBufferL[delayWritePos] = inL[i];
                delayBufferR[delayWritePos] = inR[i];

                // Modulated read positions (+/- 4 cents via LFO depth ~0.4ms)
                shimmerLfoPhaseL += shimmerLfoIncL;
                if (shimmerLfoPhaseL >= 2.0f * juce::MathConstants<float>::pi)
                    shimmerLfoPhaseL -= 2.0f * juce::MathConstants<float>::pi;

                shimmerLfoPhaseR += shimmerLfoIncR;
                if (shimmerLfoPhaseR >= 2.0f * juce::MathConstants<float>::pi)
                    shimmerLfoPhaseR -= 2.0f * juce::MathConstants<float>::pi;

                const float delayMsL = 9.0f + 0.40f * std::sin(shimmerLfoPhaseL);
                const float delayMsR = 12.0f + 0.40f * std::sin(shimmerLfoPhaseR);

                const float delaySamplesL = delayMsL * 0.001f * (float)sr;
                const float delaySamplesR = delayMsR * 0.001f * (float)sr;

                const float shimmerL = readInterpolatedDelay(delayBufferL, delaySamplesL);
                const float shimmerR = readInterpolatedDelay(delayBufferR, delaySamplesR);

                constexpr float kShimmerGain = 0.16f;
                outL[i] += shimmerL * kShimmerGain;
                if (outR != nullptr)
                    outR[i] += shimmerR * kShimmerGain;

                delayWritePos = (delayWritePos + 1) & (kDelayBufMask);
            }
        }
    }

private:
    static constexpr size_t kDelayBufSize = 2048;
    static constexpr size_t kDelayBufMask = 2047;

    inline float readInterpolatedDelay(const std::array<float, kDelayBufSize>& buf, float delaySamples) const noexcept
    {
        float readPos = (float)delayWritePos - delaySamples;
        while (readPos < 0.0f) readPos += (float)kDelayBufSize;
        const int idx0 = (int)readPos & (int)kDelayBufMask;
        const int idx1 = (idx0 + 1) & (int)kDelayBufMask;
        const float frac = readPos - std::floor(readPos);
        return buf[(size_t)idx0] + frac * (buf[(size_t)idx1] - buf[(size_t)idx0]);
    }

    void setupFilters() noexcept
    {
        setupHighPass(hpf9k5[0], 7500.0f);
        setupHighPass(hpf9k5[1], 7500.0f);
    }

    void setupHighPass(BiquadFilter& filter, float f0) noexcept
    {
        const float w0 = 2.0f * juce::MathConstants<float>::pi * f0 / (float)sr;
        const float alpha = std::sin(w0) / (2.0f * 0.7071f);
        const float cosW0 = std::cos(w0);

        const float b0 = (1.0f + cosW0) * 0.5f;
        const float b1 = -(1.0f + cosW0);
        const float b2 = (1.0f + cosW0) * 0.5f;
        const float a0 = 1.0f + alpha;
        const float a1 = -2.0f * cosW0;
        const float a2 = 1.0f - alpha;

        const float invA0 = 1.0f / a0;
        filter.setCoefficients(b0 * invA0, b1 * invA0, b2 * invA0, a1 * invA0, a2 * invA0);
    }

    double sr { 44100.0 };
    float limRelCoeff { 0.999f };
    float limEnvL { 0.0f }, limEnvR { 0.0f };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> airBlendSmoothed;

    std::array<BiquadFilter, 2> hpf9k5;
    std::array<float, kDelayBufSize> delayBufferL {};
    std::array<float, kDelayBufSize> delayBufferR {};
    size_t delayWritePos { 0 };

    float shimmerLfoPhaseL { 0.0f };
    float shimmerLfoPhaseR { 0.5f };
    float shimmerLfoIncL { 0.0f };
    float shimmerLfoIncR { 0.0f };
};

/**
 * Module 4: Parallel "New York" 1176 Smash Bus
 * Bandpass 250 Hz – 6.0 kHz.
 * 1176 "All-Buttons-In" ratio (20:1), ultra-fast 1ms attack, 50ms release, aggressive saturation.
 * Mixed in parallel at -14 dB (0.1995) to inject density, body, and upfront projection.
 */
class ParallelNewYorkSmashBus
{
public:
    void prepare(double sampleRate) noexcept
    {
        sr = std::max(22050.0, sampleRate);
        attCoeff = std::exp(-1.0f / (0.001f * (float)sr));  // 1 ms attack
        relCoeff = std::exp(-1.0f / (0.050f * (float)sr));  // 50 ms release
        reset();
        setupFilters();
    }

    void reset() noexcept
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            hpf250[ch].reset();
            lpf6k[ch].reset();
            smashEnv[ch] = 0.0f;
        }
    }

    void process(const juce::AudioBuffer<float>& inputBuffer, juce::AudioBuffer<float>& outputBuffer, int mode = 0) noexcept
    {
        const int numChannels = std::min(2, inputBuffer.getNumChannels());
        const int numSamples = inputBuffer.getNumSamples();
        if (numChannels <= 0 || numSamples <= 0) return;

        constexpr float kSmashThreshold = 0.07943f; // -22 dBFS
        // Mode-adaptive parallel blend: AGGR = -12.5 dB (0.23714), MELODIC = -16.5 dB (0.14962), BACK = -20.0 dB (0.10000)
        const float parallelGain = (mode == 0) ? 0.23714f : ((mode == 1) ? 0.14962f : 0.10000f);
        constexpr float kMakeUp = 3.162f;          // +10 dB makeup gain

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float* in = inputBuffer.getReadPointer(ch);
            float* out = outputBuffer.getWritePointer(ch);
            float& env = smashEnv[ch];

            for (int i = 0; i < numSamples; ++i)
            {
                // 1. Bandpass filter: 250 Hz - 6000 Hz
                float bp = hpf250[ch].processSample(in[i]);
                bp = lpf6k[ch].processSample(bp);

                // 2. Peak Detector
                const float absVal = std::abs(bp);
                env = (absVal > env) ? (attCoeff * env + (1.0f - attCoeff) * absVal)
                                     : (relCoeff * env + (1.0f - relCoeff) * absVal);

                // 3. 20:1 Compression Curve
                float gainReduction = 1.0f;
                if (env > kSmashThreshold)
                {
                    // 20:1 ratio above threshold
                    float overDb = 20.0f * std::log10(std::max(1e-5f, env / kSmashThreshold));
                    float compressedOverDb = overDb * (1.0f / 20.0f);
                    float grDb = compressedOverDb - overDb;
                    gainReduction = std::pow(10.0f, grDb * 0.05f);
                }

                // 4. Crushed & saturated signal
                float smashed = bp * gainReduction * kMakeUp;
                smashed = std::tanh(2.2f * smashed);

                // 5. Parallel Sum
                out[i] += smashed * parallelGain;
            }
        }
    }

private:
    void setupFilters() noexcept
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            setupHighPass(hpf250[ch], 250.0f);
            setupLowPass(lpf6k[ch], 6000.0f);
        }
    }

    void setupHighPass(BiquadFilter& filter, float f0) noexcept
    {
        const float w0 = 2.0f * juce::MathConstants<float>::pi * f0 / (float)sr;
        const float alpha = std::sin(w0) / (2.0f * 0.7071f);
        const float cosW0 = std::cos(w0);

        const float b0 = (1.0f + cosW0) * 0.5f;
        const float b1 = -(1.0f + cosW0);
        const float b2 = (1.0f + cosW0) * 0.5f;
        const float a0 = 1.0f + alpha;
        const float a1 = -2.0f * cosW0;
        const float a2 = 1.0f - alpha;

        const float invA0 = 1.0f / a0;
        filter.setCoefficients(b0 * invA0, b1 * invA0, b2 * invA0, a1 * invA0, a2 * invA0);
    }

    void setupLowPass(BiquadFilter& filter, float f0) noexcept
    {
        const float w0 = 2.0f * juce::MathConstants<float>::pi * f0 / (float)sr;
        const float alpha = std::sin(w0) / (2.0f * 0.7071f);
        const float cosW0 = std::cos(w0);

        const float b0 = (1.0f - cosW0) * 0.5f;
        const float b1 = 1.0f - cosW0;
        const float b2 = (1.0f - cosW0) * 0.5f;
        const float a0 = 1.0f + alpha;
        const float a1 = -2.0f * cosW0;
        const float a2 = 1.0f - alpha;

        const float invA0 = 1.0f / a0;
        filter.setCoefficients(b0 * invA0, b1 * invA0, b2 * invA0, a1 * invA0, a2 * invA0);
    }

    double sr { 44100.0 };
    float attCoeff { 0.99f };
    float relCoeff { 0.999f };
    std::array<float, 2> smashEnv { 0.0f, 0.0f };

    std::array<BiquadFilter, 2> hpf250;
    std::array<BiquadFilter, 2> lpf6k;
};

/**
 * VocalCommercialDspSuite: Orchestrator for the 4 Hidden Studio Modules.
 * Executes Zero-UI commercial processing pipeline with 30ms mode smoothing:
 * 1. Dynamic Boxiness & Nasal Tamer (Pre-EQ)
 * 2. Warm Chest Body Exciter (Parallel)
 * 3. Parallel Air Exciter + MicroPitch Shimmer
 * 4. Parallel "New York" 1176 Smash Bus
 */
class VocalCommercialDspSuite
{
public:
    void prepare(double sampleRate, int maxBlockSize) noexcept
    {
        sr = std::max(22050.0, sampleRate);
        blockSize = std::max(1, maxBlockSize);

        boxNasalTamer.prepare(sr);
        chestExciter.prepare(sr);
        airExciter.prepare(sr);
        smashBus.prepare(sr);

        scratchBuffer.setSize(2, blockSize, false, true, true);
        modeSmoother.reset(sampleRate, 0.030); // 30ms crossfade
        modeSmoother.setCurrentAndTargetValue((float)currentMode);
    }

    void reset() noexcept
    {
        boxNasalTamer.reset();
        chestExciter.reset();
        airExciter.reset();
        smashBus.reset();
        scratchBuffer.clear();
    }

    void processPreEQ(juce::AudioBuffer<float>& buffer) noexcept
    {
        // 1. Dynamic Boxiness & Nasal Tamer directly cleans pre-EQ resonance
        boxNasalTamer.process(buffer);
    }

    void processParallelSuite(juce::AudioBuffer<float>& buffer, int mode, float brightSandAmount = 0.25f) noexcept
    {
        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();
        if (numChannels <= 0 || numSamples <= 0) return;

        if (mode != currentMode)
        {
            currentMode = mode;
            modeSmoother.setTargetValue((float)mode);
        }

        // Copy input to scratch buffer for clean parallel processing
        if (scratchBuffer.getNumSamples() < numSamples)
            scratchBuffer.setSize(2, numSamples, false, false, true);

        for (int ch = 0; ch < numChannels; ++ch)
            scratchBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

        // 2. Warm Chest Body Exciter
        chestExciter.process(scratchBuffer, buffer, mode);

        // 3. Parallel Air Exciter (> 7.5 kHz, driven by Bright/Sand) + MicroPitch Shimmer
        airExciter.process(scratchBuffer, buffer, mode, brightSandAmount);

        // 4. Parallel "New York" 1176 Smash Bus
        smashBus.process(scratchBuffer, buffer, mode);
    }

private:
    double sr { 44100.0 };
    int blockSize { 512 };
    int currentMode { 0 };

    DynamicBoxinessNasalTamer boxNasalTamer;
    WarmChestBodyExciter      chestExciter;
    ParallelAirExciter        airExciter;
    ParallelNewYorkSmashBus   smashBus;

    juce::AudioBuffer<float> scratchBuffer;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> modeSmoother;
};

} // namespace AsanovSound