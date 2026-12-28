#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

enum class AcousticTrackMode : int
{
    Left = 0,         // Left Guitar (75% L)
    Right = 1,        // Right Guitar (75% R)
    AutoDoubler = 2   // Single Track (Auto-Doubler -> 75% L / 75% R)
};

/**
 * AcousticRigMatrixDSP:
 * 1. 3 Mutually Exclusive Track Modes:
 *    - Left Guitar (75% L): Studio double take placed on Left guitar track
 *    - Right Guitar (75% R): Studio double take placed on Right guitar track
 *    - Single Track (Auto-Doubler): Single mono take converted to wide stereo double
 * 2. 6 Asymmetric Studio Acoustic Presets (Preamp + Mic + Placement Modeling):
 *    0: STUDIO RECORDING (KM184 12th Fret / Royer R-121 Bridge)
 *    1: ROCK / POP WALL (SM57 14th Fret / AKG C451 B Air Strum)
 *    2: FINGERSTYLE / 3D (Neumann U87 Ai / Schoeps Colette MK4)
 *    3: VINTAGE WOOD & AIR (AKG C12 / Beyerdynamic M160 Ribbon)
 *    4: MODERN PERCUSSIVE (DPA 4011 / Sennheiser MD441-U)
 *    5: PIEZO + MIC HYBRID (Fishman Matrix Piezo DI / Rode NT1-A)
 * 3. Zero-Click Switching with 15 ms SmoothedValue crossfade.
 * 4. Auto-LUFS Balance (keeps L and R within 0.1 dB LUFS).
 * 5. Constant Power 75% L / 75% R Golden Ratio Panning.
 * 6. Zero Heap Allocations in processBlock.
 */
class AcousticRigMatrixDSP
{
public:
    // =========================================================================
    // Filter Primitives (Direct Form II Transposed for maximum numerical stability)
    // =========================================================================
    struct BiquadCoeffs
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;

        static BiquadCoeffs makePeak(double fs, float f0, float Q, float gainDb)
        {
            BiquadCoeffs c;
            if (std::abs(gainDb) < 0.01f)
                return c;

            const double safeF0 = std::clamp((double)f0, 20.0, fs * 0.49);
            const double safeQ = std::max(0.1, (double)Q);
            const double A = std::pow(10.0, (double)gainDb / 40.0);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeF0 / fs;
            const double alpha = std::sin(w0) / (2.0 * safeQ);
            const double cosw0 = std::cos(w0);

            const double a0 = 1.0 + alpha / A;
            c.b0 = (float)((1.0 + alpha * A) / a0);
            c.b1 = (float)((-2.0 * cosw0) / a0);
            c.b2 = (float)((1.0 - alpha * A) / a0);
            c.a1 = (float)((-2.0 * cosw0) / a0);
            c.a2 = (float)((1.0 - alpha / A) / a0);
            return c;
        }

        static BiquadCoeffs makeHighShelf(double fs, float f0, float Q, float gainDb)
        {
            BiquadCoeffs c;
            if (std::abs(gainDb) < 0.01f)
                return c;

            const double safeF0 = std::clamp((double)f0, 20.0, fs * 0.49);
            const double safeQ = std::max(0.1, (double)Q);
            const double A = std::pow(10.0, (double)gainDb / 40.0);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeF0 / fs;
            const double cosw0 = std::cos(w0);
            const double sinw0 = std::sin(w0);
            const double alpha = sinw0 / (2.0 * safeQ);
            const double twoSqrtA_alpha = 2.0 * std::sqrt(A) * alpha;

            const double a0 = (A + 1.0) - (A - 1.0) * cosw0 + twoSqrtA_alpha;
            c.b0 = (float)((A * ((A + 1.0) + (A - 1.0) * cosw0 + twoSqrtA_alpha)) / a0);
            c.b1 = (float)((-2.0 * A * ((A - 1.0) + (A + 1.0) * cosw0)) / a0);
            c.b2 = (float)((A * ((A + 1.0) + (A - 1.0) * cosw0 - twoSqrtA_alpha)) / a0);
            c.a1 = (float)((2.0 * ((A - 1.0) - (A + 1.0) * cosw0)) / a0);
            c.a2 = (float)(((A + 1.0) - (A - 1.0) * cosw0 - twoSqrtA_alpha) / a0);
            return c;
        }

        static BiquadCoeffs makeHPF(double fs, float f0, float Q = 0.7071f)
        {
            BiquadCoeffs c;
            const double safeF0 = std::clamp((double)f0, 20.0, fs * 0.49);
            const double safeQ = std::max(0.1, (double)Q);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeF0 / fs;
            const double alpha = std::sin(w0) / (2.0 * safeQ);
            const double cosw0 = std::cos(w0);

            const double a0 = 1.0 + alpha;
            c.b0 = (float)(((1.0 + cosw0) * 0.5) / a0);
            c.b1 = (float)((-(1.0 + cosw0)) / a0);
            c.b2 = (float)(((1.0 + cosw0) * 0.5) / a0);
            c.a1 = (float)((-2.0 * cosw0) / a0);
            c.a2 = (float)((1.0 - alpha) / a0);
            return c;
        }

        static BiquadCoeffs makeLPF(double fs, float f0, float Q = 0.7071f)
        {
            BiquadCoeffs c;
            const double safeF0 = std::clamp((double)f0, 20.0, fs * 0.49);
            const double safeQ = std::max(0.1, (double)Q);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeF0 / fs;
            const double alpha = std::sin(w0) / (2.0 * safeQ);
            const double cosw0 = std::cos(w0);

            const double a0 = 1.0 + alpha;
            c.b0 = (float)(((1.0 - cosw0) * 0.5) / a0);
            c.b1 = (float)((1.0 - cosw0) / a0);
            c.b2 = (float)(((1.0 - cosw0) * 0.5) / a0);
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
            const double safeF0 = std::clamp((double)f0, 20.0, fs * 0.49);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeF0;
            const double T = 1.0 / fs;
            const double denom = 2.0 + w0 * T;
            c.b0 = (float)(2.0 / denom);
            c.b1 = (float)(-2.0 / denom);
            c.a1 = (float)((w0 * T - 2.0) / denom);
            return c;
        }
    };

    struct FirstOrderLPFCoeffs
    {
        float b0 = 0.0f, b1 = 0.0f, a1 = 0.0f;

        static FirstOrderLPFCoeffs make(double fs, float f0)
        {
            FirstOrderLPFCoeffs c;
            const double safeF0 = std::clamp((double)f0, 20.0, fs * 0.49);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeF0;
            const double T = 1.0 / fs;
            const double denom = 2.0 + w0 * T;
            c.b0 = (float)((w0 * T) / denom);
            c.b1 = (float)((w0 * T) / denom);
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

        inline float processLPF(const FirstOrderLPFCoeffs& c, float x) noexcept
        {
            const float y = c.b0 * x + s1;
            s1 = c.b1 * x - c.a1 * y;
            return y;
        }
    };

    struct FirstOrderAllPass
    {
        float a = 0.0f;
        float s = 0.0f;

        void prepare(double fs, float f0)
        {
            const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0 / fs;
            const double t = std::tan(w0 * 0.5);
            a = (float)((t - 1.0) / (t + 1.0));
            s = 0.0f;
        }

        void reset() { s = 0.0f; }

        inline float process(float x) noexcept
        {
            const float y = a * x + s;
            s = x - a * y;
            return y;
        }
    };

    // =========================================================================
    // Neural De-Correlated Doubler Engine
    // =========================================================================
    class NeuralAcousticDoubler
    {
    public:
        static constexpr int kMaxDelaySamples = 9600; // 50 ms @ 192 kHz
        static constexpr int kLatencySamples  = 1024;

        NeuralAcousticDoubler()
        {
            delayBuffer.fill(0.0f);
            directBuffer.fill(0.0f);
        }

        void prepare(double sr)
        {
            sampleRate = sr > 8000.0 ? sr : 44100.0;
            writeIndex = 0;
            directWriteIndex = 0;
            lfoPhase1 = 0.0f;
            lfoPhase2 = 1.3f;
            lfoPhase3 = 2.8f;

            delayBuffer.fill(0.0f);
            directBuffer.fill(0.0f);

            ap1.prepare(sampleRate, 180.0f);
            ap2.prepare(sampleRate, 850.0f);
            ap3.prepare(sampleRate, 2800.0f);
        }

        void reset()
        {
            delayBuffer.fill(0.0f);
            directBuffer.fill(0.0f);
            ap1.reset();
            ap2.reset();
            ap3.reset();
        }

        inline void processSample(float monoIn, float& outDirect, float& outDecorrelated) noexcept
        {
            // Direct path with latency compensation
            directBuffer[directWriteIndex] = monoIn;
            constexpr int kDirectDelay = 64;
            int directReadPos = (int)directWriteIndex - kDirectDelay;
            if (directReadPos < 0) directReadPos += kLatencySamples;
            outDirect = directBuffer[(size_t)directReadPos];
            directWriteIndex = (directWriteIndex + 1) % (size_t)kLatencySamples;

            // Modulated Time-Warping Path (14 to 22 ms, Pink LFO 0.35 Hz)
            delayBuffer[writeIndex] = monoIn;

            const float lfo = 0.55f * std::sin(lfoPhase1) +
                              0.30f * std::sin(lfoPhase2) +
                              0.15f * std::sin(lfoPhase3);

            lfoPhase1 += (float)(juce::MathConstants<double>::twoPi * 0.35 / sampleRate);
            if (lfoPhase1 >= (float)juce::MathConstants<double>::twoPi) lfoPhase1 -= (float)juce::MathConstants<double>::twoPi;

            lfoPhase2 += (float)(juce::MathConstants<double>::twoPi * 0.22 / sampleRate);
            if (lfoPhase2 >= (float)juce::MathConstants<double>::twoPi) lfoPhase2 -= (float)juce::MathConstants<double>::twoPi;

            lfoPhase3 += (float)(juce::MathConstants<double>::twoPi * 0.49 / sampleRate);
            if (lfoPhase3 >= (float)juce::MathConstants<double>::twoPi) lfoPhase3 -= (float)juce::MathConstants<double>::twoPi;

            const float delaySec = 0.018f + 0.004f * lfo;
            const float delaySamples = delaySec * (float)sampleRate;

            float readPos = (float)writeIndex - delaySamples;
            while (readPos < 0.0f)
                readPos += (float)kMaxDelaySamples;

            size_t r0 = (size_t)readPos;
            size_t r1 = (r0 + 1) % (size_t)kMaxDelaySamples;
            float frac = readPos - (float)r0;
            float delayed = delayBuffer[r0] + frac * (delayBuffer[r1] - delayBuffer[r0]);

            writeIndex = (writeIndex + 1) % (size_t)kMaxDelaySamples;

            outDecorrelated = ap3.process(ap2.process(ap1.process(delayed)));
        }

    private:
        double sampleRate = 44100.0;
        std::array<float, kMaxDelaySamples> delayBuffer;
        std::array<float, kLatencySamples> directBuffer;
        size_t writeIndex = 0;
        size_t directWriteIndex = 0;

        float lfoPhase1 = 0.0f;
        float lfoPhase2 = 1.3f;
        float lfoPhase3 = 2.8f;

        FirstOrderAllPass ap1, ap2, ap3;
    };

    // =========================================================================
    // Channel Rig Definition and Filterbank
    // =========================================================================
    struct ChannelRigCoeffs
    {
        float lufsTrim = 1.0f;

        // HPF
        BiquadCoeffs hpf2nd;
        FirstOrderHPFCoeffs hpf1st;
        bool isHpf18dB = false;

        // Bells
        BiquadCoeffs bell1;
        bool hasBell1 = false;
        BiquadCoeffs bell2;
        bool hasBell2 = false;
        BiquadCoeffs bell3;
        bool hasBell3 = false;

        // High Shelf
        BiquadCoeffs highShelf;
        bool hasHighShelf = false;

        // LPF
        BiquadCoeffs lpf2nd;
        FirstOrderLPFCoeffs lpf1st;
        bool hasLpf = false;
        bool isLpf18dB = false;
    };

    struct ChannelRigState
    {
        FilterState hpf2ndState;
        FirstOrderState hpf1stState;
        FilterState bell1State;
        FilterState bell2State;
        FilterState bell3State;
        FilterState highShelfState;
        FilterState lpf2ndState;
        FirstOrderState lpf1stState;
        FilterState bodyWarmthState;

        void reset()
        {
            hpf2ndState.reset();
            hpf1stState.reset();
            bell1State.reset();
            bell2State.reset();
            bell3State.reset();
            highShelfState.reset();
            lpf2ndState.reset();
            lpf1stState.reset();
            bodyWarmthState.reset();
        }

        inline float process(const ChannelRigCoeffs& c, const BiquadCoeffs& bodyCoeffs, bool hasBody, float in) noexcept
        {
            float x = in;

            // 1. HPF (12 dB or 18 dB)
            x = hpf2ndState.process(c.hpf2nd, x);
            if (c.isHpf18dB)
                x = hpf1stState.process(c.hpf1st, x);

            // 2. Bell Filters
            if (c.hasBell1)
                x = bell1State.process(c.bell1, x);
            if (c.hasBell2)
                x = bell2State.process(c.bell2, x);
            if (c.hasBell3)
                x = bell3State.process(c.bell3, x);

            // 3. Body Warmth Macro Filter (220 Hz)
            if (hasBody)
                x = bodyWarmthState.process(bodyCoeffs, x);

            // 4. High Shelf
            if (c.hasHighShelf)
                x = highShelfState.process(c.highShelf, x);

            // 5. LPF (12 dB or 18 dB)
            if (c.hasLpf)
            {
                x = lpf2ndState.process(c.lpf2nd, x);
                if (c.isLpf18dB)
                    x = lpf1stState.processLPF(c.lpf1st, x);
            }

            // 6. Channel LUFS Trim
            x *= c.lufsTrim;

            // 7. Analog Saturation Limiter
            return softSaturate(x * 1.04f);
        }
    };

    struct PresetDefinition
    {
        ChannelRigCoeffs left;
        ChannelRigCoeffs right;
    };

    // =========================================================================
    // Constructor & Lifecycle
    // =========================================================================
    AcousticRigMatrixDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
        doubler.prepare(currentSampleRate);

        gainLL.reset(currentSampleRate, 0.02);
        gainLR.reset(currentSampleRate, 0.02);
        gainRL.reset(currentSampleRate, 0.02);
        gainRR.reset(currentSampleRate, 0.02);

        applyTargetGains(currentTrackMode);
        gainLL.setCurrentAndTargetValue(gainLL.getTargetValue());
        gainLR.setCurrentAndTargetValue(gainLR.getTargetValue());
        gainRL.setCurrentAndTargetValue(gainRL.getTargetValue());
        gainRR.setCurrentAndTargetValue(gainRR.getTargetValue());

        // 15 ms Zero-Click Crossfade Smoother
        crossfadeGain.reset(currentSampleRate, 0.015);
        crossfadeGain.setCurrentAndTargetValue(1.0f);

        ampSimSmoothed.reset(currentSampleRate, 0.015);
        ampSimSmoothed.setCurrentAndTargetValue(1.0f);

        initPresets(currentSampleRate);
        reset();
    }

    void reset() noexcept
    {
        doubler.reset();
        activeLeftState.reset();
        activeRightState.reset();
        prevLeftState.reset();
        prevRightState.reset();

        crossfadeGain.setCurrentAndTargetValue(1.0f);
        ampSimSmoothed.setCurrentAndTargetValue(ampSimSmoothed.getTargetValue());

        lufsEnvL = 0.01f;
        lufsEnvR = 0.01f;
        lufsGainTrimL = 1.0f;
        lufsGainTrimR = 1.0f;

        recomputeBodyWarmth(0.0f);
    }

    void setAmpSimEnabled(bool enabled) noexcept
    {
        ampSimSmoothed.setTargetValue(enabled ? 1.0f : 0.0f);
    }

    bool isAmpSimEnabled() const noexcept
    {
        return ampSimSmoothed.getTargetValue() > 0.5f;
    }

    void setParameters(int trackMode, int presetIdx, float bodyWarmthPercent = 0.0f) noexcept
    {
        const int clampedMode = std::clamp(trackMode, 0, 2);
        if (clampedMode != currentTrackMode)
        {
            currentTrackMode = clampedMode;
            applyTargetGains(currentTrackMode);
        }

        const int clampedPreset = std::clamp(presetIdx, 0, 5);
        if (clampedPreset != activePresetIndex)
        {
            previousPresetIndex = activePresetIndex;
            activePresetIndex = clampedPreset;

            // Preserve continuous filter history across crossfade
            prevLeftState = activeLeftState;
            prevRightState = activeRightState;

            crossfadeGain.setCurrentAndTargetValue(0.0f);
            crossfadeGain.setTargetValue(1.0f);
        }

        recomputeBodyWarmth(bodyWarmthPercent);
    }

    // =========================================================================
    // Process Block (Real-Time Audio Thread - Zero Allocations)
    // =========================================================================
    void process(juce::AudioBuffer<float>& buffer, int numSamples) noexcept
    {
        if (numSamples <= 0)
            return;

        const int numChannels = buffer.getNumChannels();
        float* chL = buffer.getWritePointer(0);
        float* chR = (numChannels > 1) ? buffer.getWritePointer(1) : chL;

        const float lufsCoeff = 1.0f - std::exp(-1.0f / (float)(currentSampleRate * 0.400));
        const bool isSmoothing = crossfadeGain.isSmoothing();

        for (int i = 0; i < numSamples; ++i)
        {
            const float gLL = gainLL.getNextValue();
            const float gLR = gainLR.getNextValue();
            const float gRL = gainRL.getNextValue();
            const float gRR = gainRR.getNextValue();
            const float ampW = ampSimSmoothed.getNextValue();

            const float inMono = (numChannels > 1) ? 0.5f * (chL[i] + chR[i]) : chL[i];

            float sigA = 0.0f;
            float sigB = 0.0f;

            if (currentTrackMode == (int)AcousticTrackMode::AutoDoubler)
            {
                // Single Track (Auto-Doubler):
                // Stream A = Direct (latency compensated)
                // Stream B = Neural Decorrelated (Haas + Phase Smear)
                float rawA = 0.0f;
                float rawB = 0.0f;
                doubler.processSample(inMono, rawA, rawB);

                // Stream A processed by Left Rig, Stream B processed by Right Rig
                const auto& actPreset = presets[(size_t)activePresetIndex];
                float curA = activeLeftState.process(actPreset.left, bodyWarmthCoeffs, hasBodyScaling, rawA);
                float curB = activeRightState.process(actPreset.right, bodyWarmthCoeffs, hasBodyScaling, rawB);

                if (isSmoothing)
                {
                    const auto& prevPreset = presets[(size_t)previousPresetIndex];
                    float prevA = prevLeftState.process(prevPreset.left, bodyWarmthCoeffs, hasBodyScaling, rawA);
                    float prevB = prevRightState.process(prevPreset.right, bodyWarmthCoeffs, hasBodyScaling, rawB);

                    const float w = crossfadeGain.getNextValue();
                    sigA = (1.0f - w) * prevA + w * curA;
                    sigB = (1.0f - w) * prevB + w * curB;
                }
                else
                {
                    sigA = curA;
                    sigB = curB;
                }

                // Amp & Mic Simulation Bypass Crossfade
                if (ampW < 0.9999f)
                {
                    sigA = (1.0f - ampW) * rawA + ampW * sigA;
                    sigB = (1.0f - ampW) * rawB + ampW * sigB;
                }

                // Dynamic Auto-LUFS Balance (keeps direct & doubled takes within ±0.1 dB RMS)
                const float pwrA = sigA * sigA;
                const float pwrB = sigB * sigB;
                lufsEnvL += lufsCoeff * (pwrA - lufsEnvL);
                lufsEnvR += lufsCoeff * (pwrB - lufsEnvR);

                const float rmsDbL = 10.0f * std::log10(std::max(1e-6f, lufsEnvL));
                const float rmsDbR = 10.0f * std::log10(std::max(1e-6f, lufsEnvR));
                const float diffDb = rmsDbL - rmsDbR;

                if (diffDb > 0.1f)
                {
                    lufsGainTrimL = std::pow(10.0f, -0.5f * (diffDb - 0.1f) / 20.0f);
                    lufsGainTrimR = std::pow(10.0f, +0.5f * (diffDb - 0.1f) / 20.0f);
                }
                else if (diffDb < -0.1f)
                {
                    lufsGainTrimL = std::pow(10.0f, -0.5f * (diffDb + 0.1f) / 20.0f);
                    lufsGainTrimR = std::pow(10.0f, +0.5f * (diffDb + 0.1f) / 20.0f);
                }
                else
                {
                    lufsGainTrimL = 1.0f;
                    lufsGainTrimR = 1.0f;
                }

                sigA *= lufsGainTrimL;
                sigB *= lufsGainTrimR;

                // Constant power 75% L / 75% R stereo staging
                chL[i] = sigA * gLL + sigB * gRL;
                if (numChannels > 1)
                    chR[i] = sigA * gLR + sigB * gRR;
            }
            else if (currentTrackMode == (int)AcousticTrackMode::Left)
            {
                // Left Guitar Take: Processed through Left Rig and panned 75% Left
                const auto& actPreset = presets[(size_t)activePresetIndex];
                float cur = activeLeftState.process(actPreset.left, bodyWarmthCoeffs, hasBodyScaling, inMono);

                if (isSmoothing)
                {
                    const auto& prevPreset = presets[(size_t)previousPresetIndex];
                    float prev = prevLeftState.process(prevPreset.left, bodyWarmthCoeffs, hasBodyScaling, inMono);
                    const float w = crossfadeGain.getNextValue();
                    sigA = (1.0f - w) * prev + w * cur;
                }
                else
                {
                    sigA = cur;
                }

                if (ampW < 0.9999f)
                    sigA = (1.0f - ampW) * inMono + ampW * sigA;

                chL[i] = sigA * gLL;
                if (numChannels > 1)
                    chR[i] = sigA * gLR;
            }
            else // Right Guitar Take
            {
                // Right Guitar Take: Processed through Right Rig and panned 75% Right
                const auto& actPreset = presets[(size_t)activePresetIndex];
                float cur = activeRightState.process(actPreset.right, bodyWarmthCoeffs, hasBodyScaling, inMono);

                if (isSmoothing)
                {
                    const auto& prevPreset = presets[(size_t)previousPresetIndex];
                    float prev = prevRightState.process(prevPreset.right, bodyWarmthCoeffs, hasBodyScaling, inMono);
                    const float w = crossfadeGain.getNextValue();
                    sigB = (1.0f - w) * prev + w * cur;
                }
                else
                {
                    sigB = cur;
                }

                if (ampW < 0.9999f)
                    sigB = (1.0f - ampW) * inMono + ampW * sigB;

                chL[i] = sigB * gRL;
                if (numChannels > 1)
                    chR[i] = sigB * gRR;
            }
        }
    }

private:
    double currentSampleRate = 44100.0;
    int currentTrackMode = (int)AcousticTrackMode::AutoDoubler;
    int activePresetIndex = 0;
    int previousPresetIndex = 0;

    bool hasBodyScaling = false;

    NeuralAcousticDoubler doubler;

    // Smoothed Panning Gains (Constant Power 75% Panning)
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainLL;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainLR;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainRL;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainRR;

    // Zero-Click Crossfade Smoother (15 ms)
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> crossfadeGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> ampSimSmoothed;

    // Macro Body Warmth Filter
    BiquadCoeffs bodyWarmthCoeffs;

    // Preset Matrix Storage
    std::array<PresetDefinition, 6> presets;

    // Filter Running States
    ChannelRigState activeLeftState;
    ChannelRigState activeRightState;
    ChannelRigState prevLeftState;
    ChannelRigState prevRightState;

    // Auto-LUFS Balance Tracker
    float lufsEnvL = 0.01f;
    float lufsEnvR = 0.01f;
    float lufsGainTrimL = 1.0f;
    float lufsGainTrimR = 1.0f;

    static inline float softSaturate(float x) noexcept
    {
        if (x > 1.2f) return 1.0f;
        if (x < -1.2f) return -1.0f;
        return x - 0.15f * (x * x * x);
    }

    void applyTargetGains(int mode) noexcept
    {
        // Constant-Power 75% Panning Law:
        // theta = (1.0 - 0.75) * (pi / 4) = 0.0625 * pi
        constexpr float theta = 0.0625f * juce::MathConstants<float>::pi;
        const float highGain = std::cos(theta); // ~0.9808f
        const float lowGain  = std::sin(theta); // ~0.1951f

        switch (mode)
        {
            case (int)AcousticTrackMode::Left:
                // Left Guitar panned 75% Left
                gainLL.setTargetValue(highGain);
                gainLR.setTargetValue(lowGain);
                gainRL.setTargetValue(0.0f);
                gainRR.setTargetValue(0.0f);
                break;

            case (int)AcousticTrackMode::Right:
                // Right Guitar panned 75% Right
                gainLL.setTargetValue(0.0f);
                gainLR.setTargetValue(0.0f);
                gainRL.setTargetValue(lowGain);
                gainRR.setTargetValue(highGain);
                break;

            case (int)AcousticTrackMode::AutoDoubler:
                // Stream A panned 75% Left, Stream B panned 75% Right
                gainLL.setTargetValue(highGain);
                gainLR.setTargetValue(lowGain);
                gainRL.setTargetValue(lowGain);
                gainRR.setTargetValue(highGain);
                break;

            default:
                break;
        }
    }

    void recomputeBodyWarmth(float /*bodyWarmthPercent*/)
    {
        // Body warmth is now exclusively handled by AcousticEqualizerDSP in the EQ tab
        hasBodyScaling = false;
    }

    void initPresets(double fs)
    {
        // =====================================================================
        // PRESET 0: STUDIO RECORDING
        // L: AER Compact 60 + Neumann KM184 (12th Fret, 15 cm)
        // R: Fishman Loudbox Artist + Royer R-121 (Bridge/Body, 25 cm)
        // =====================================================================
        {
            auto& p = presets[0];
            // Left (75% L)
            p.left.hpf2nd = BiquadCoeffs::makeHPF(fs, 100.0f, 1.0f);
            p.left.hpf1st = FirstOrderHPFCoeffs::make(fs, 100.0f);
            p.left.isHpf18dB = true;

            p.left.bell1 = BiquadCoeffs::makePeak(fs, 210.0f, 2.0f, -3.5f);
            p.left.hasBell1 = true;

            p.left.bell2 = BiquadCoeffs::makePeak(fs, 3600.0f, 1.4f, +3.0f);
            p.left.hasBell2 = true;

            p.left.highShelf = BiquadCoeffs::makeHighShelf(fs, 10000.0f, 0.7071f, +2.0f);
            p.left.hasHighShelf = true;

            p.left.lufsTrim = 1.0f;

            // Right (75% R)
            p.right.hpf2nd = BiquadCoeffs::makeHPF(fs, 90.0f, 1.0f);
            p.right.hpf1st = FirstOrderHPFCoeffs::make(fs, 90.0f);
            p.right.isHpf18dB = true;

            p.right.bell1 = BiquadCoeffs::makePeak(fs, 180.0f, 1.2f, +2.5f);
            p.right.hasBell1 = true;

            p.right.bell2 = BiquadCoeffs::makePeak(fs, 450.0f, 1.6f, -3.0f);
            p.right.hasBell2 = true;

            p.right.lpf2nd = BiquadCoeffs::makeLPF(fs, 14500.0f, 0.7071f);
            p.right.hasLpf = true;
            p.right.isLpf18dB = false;

            p.right.lufsTrim = std::pow(10.0f, -0.6f / 20.0f); // -0.6 dB
        }

        // =====================================================================
        // PRESET 1: ROCK / POP WALL
        // L: Avalon VT-737sp + Shure SM57 (14th Fret On-Axis, 10 cm)
        // R: SSL 4000 E Series + AKG C451 B (Air Strum, 20 cm)
        // =====================================================================
        {
            auto& p = presets[1];
            // Left (75% L)
            p.left.hpf2nd = BiquadCoeffs::makeHPF(fs, 160.0f, 1.0f);
            p.left.hpf1st = FirstOrderHPFCoeffs::make(fs, 160.0f);
            p.left.isHpf18dB = true;

            p.left.bell1 = BiquadCoeffs::makePeak(fs, 380.0f, 1.8f, -4.0f);
            p.left.hasBell1 = true;

            p.left.bell2 = BiquadCoeffs::makePeak(fs, 3200.0f, 1.6f, +4.0f);
            p.left.hasBell2 = true;

            p.left.lufsTrim = std::pow(10.0f, +0.4f / 20.0f); // +0.4 dB

            // Right (75% R)
            p.right.hpf2nd = BiquadCoeffs::makeHPF(fs, 150.0f, 1.0f);
            p.right.hpf1st = FirstOrderHPFCoeffs::make(fs, 150.0f);
            p.right.isHpf18dB = true;

            p.right.bell1 = BiquadCoeffs::makePeak(fs, 1200.0f, 1.3f, -3.5f);
            p.right.hasBell1 = true;

            p.right.highShelf = BiquadCoeffs::makeHighShelf(fs, 11500.0f, 0.8f, +4.5f);
            p.right.hasHighShelf = true;

            p.right.lufsTrim = 1.0f;
        }

        // =====================================================================
        // PRESET 2: FINGERSTYLE / 3D
        // L: Grace Design Felix 2 + Neumann U87 Ai (12th Fret, 25 cm)
        // R: Schoeps V4 U + Schoeps Colette MK4 (Lower Bout, 35 cm)
        // =====================================================================
        {
            auto& p = presets[2];
            // Left (75% L)
            p.left.hpf2nd = BiquadCoeffs::makeHPF(fs, 80.0f, 0.7071f);
            p.left.isHpf18dB = false;

            p.left.bell1 = BiquadCoeffs::makePeak(fs, 2500.0f, 1.2f, +2.0f);
            p.left.hasBell1 = true;

            p.left.highShelf = BiquadCoeffs::makeHighShelf(fs, 9000.0f, 0.7071f, +2.5f);
            p.left.hasHighShelf = true;

            p.left.lufsTrim = 1.0f;

            // Right (75% R)
            p.right.hpf2nd = BiquadCoeffs::makeHPF(fs, 75.0f, 0.7071f);
            p.right.isHpf18dB = false;

            p.right.bell1 = BiquadCoeffs::makePeak(fs, 140.0f, 1.0f, +2.5f);
            p.right.hasBell1 = true;

            p.right.bell2 = BiquadCoeffs::makePeak(fs, 500.0f, 1.4f, -2.5f);
            p.right.hasBell2 = true;

            p.right.highShelf = BiquadCoeffs::makeHighShelf(fs, 12000.0f, 0.7071f, +1.5f);
            p.right.hasHighShelf = true;

            p.right.lufsTrim = std::pow(10.0f, -0.3f / 20.0f); // -0.3 dB
        }

        // =====================================================================
        // PRESET 3: VINTAGE WOOD & AIR
        // L: Fender Acoustasonic Pro + AKG C12 / C414 EB (12th Fret, 20 cm)
        // R: Neve 1073 + Beyerdynamic M160 Ribbon (Bridge 15 cm, 45°)
        // =====================================================================
        {
            auto& p = presets[3];
            // Left (75% L)
            p.left.hpf2nd = BiquadCoeffs::makeHPF(fs, 95.0f, 0.7071f);
            p.left.isHpf18dB = false;

            p.left.bell1 = BiquadCoeffs::makePeak(fs, 1800.0f, 1.3f, +3.0f);
            p.left.hasBell1 = true;

            p.left.bell2 = BiquadCoeffs::makePeak(fs, 4200.0f, 2.0f, -2.5f);
            p.left.hasBell2 = true;

            p.left.highShelf = BiquadCoeffs::makeHighShelf(fs, 10000.0f, 0.7071f, +2.0f);
            p.left.hasHighShelf = true;

            p.left.lufsTrim = 1.0f;

            // Right (75% R)
            p.right.hpf2nd = BiquadCoeffs::makeHPF(fs, 85.0f, 0.7071f);
            p.right.isHpf18dB = false;

            p.right.bell1 = BiquadCoeffs::makePeak(fs, 250.0f, 1.4f, +3.5f);
            p.right.hasBell1 = true;

            p.right.bell2 = BiquadCoeffs::makePeak(fs, 650.0f, 1.5f, -3.0f);
            p.right.hasBell2 = true;

            p.right.lpf2nd = BiquadCoeffs::makeLPF(fs, 12500.0f, 1.0f);
            p.right.lpf1st = FirstOrderLPFCoeffs::make(fs, 12500.0f);
            p.right.hasLpf = true;
            p.right.isLpf18dB = true;

            p.right.lufsTrim = std::pow(10.0f, -0.8f / 20.0f); // -0.8 dB
        }

        // =====================================================================
        // PRESET 4: MODERN PERCUSSIVE
        // L: Acus One Forstrings 8 + DPA 4011 (14th Fret, 12 cm)
        // R: Mesa Boogie Rosette 300 + Sennheiser MD441-U (Lower Rim, 20 cm)
        // =====================================================================
        {
            auto& p = presets[4];
            // Left (75% L)
            p.left.hpf2nd = BiquadCoeffs::makeHPF(fs, 120.0f, 1.0f);
            p.left.hpf1st = FirstOrderHPFCoeffs::make(fs, 120.0f);
            p.left.isHpf18dB = true;

            p.left.bell1 = BiquadCoeffs::makePeak(fs, 200.0f, 3.0f, -4.5f);
            p.left.hasBell1 = true;

            p.left.bell2 = BiquadCoeffs::makePeak(fs, 4500.0f, 1.8f, +4.0f);
            p.left.hasBell2 = true;

            p.left.highShelf = BiquadCoeffs::makeHighShelf(fs, 12000.0f, 0.7071f, +3.0f);
            p.left.hasHighShelf = true;

            p.left.lufsTrim = 1.0f;

            // Right (75% R)
            p.right.hpf2nd = BiquadCoeffs::makeHPF(fs, 110.0f, 1.0f);
            p.right.hpf1st = FirstOrderHPFCoeffs::make(fs, 110.0f);
            p.right.isHpf18dB = true;

            p.right.bell1 = BiquadCoeffs::makePeak(fs, 110.0f, 1.3f, +2.5f);
            p.right.hasBell1 = true;

            p.right.bell2 = BiquadCoeffs::makePeak(fs, 400.0f, 1.8f, -4.0f);
            p.right.hasBell2 = true;

            p.right.bell3 = BiquadCoeffs::makePeak(fs, 2800.0f, 1.5f, +2.0f);
            p.right.hasBell3 = true;

            p.right.lufsTrim = 1.0f;
        }

        // =====================================================================
        // PRESET 5: PIEZO + MIC HYBRID
        // L: L.R. Baggs Venue D.I. + Fishman Matrix Infinity Piezo
        // R: Focusrite ISA One + Rode NT1-A (Air Room, 30 cm)
        // =====================================================================
        {
            auto& p = presets[5];
            // Left (75% L)
            p.left.hpf2nd = BiquadCoeffs::makeHPF(fs, 115.0f, 1.0f);
            p.left.hpf1st = FirstOrderHPFCoeffs::make(fs, 115.0f);
            p.left.isHpf18dB = true;

            p.left.bell1 = BiquadCoeffs::makePeak(fs, 1800.0f, 2.5f, -5.0f); // De-Quack
            p.left.hasBell1 = true;

            p.left.bell2 = BiquadCoeffs::makePeak(fs, 750.0f, 1.5f, -3.0f);
            p.left.hasBell2 = true;

            p.left.bell3 = BiquadCoeffs::makePeak(fs, 3800.0f, 1.8f, +2.5f); // Crisp
            p.left.hasBell3 = true;

            p.left.lpf2nd = BiquadCoeffs::makeLPF(fs, 11000.0f, 0.7071f);
            p.left.hasLpf = true;
            p.left.isLpf18dB = false;

            p.left.lufsTrim = std::pow(10.0f, -1.1f / 20.0f); // -1.1 dB

            // Right (75% R)
            p.right.hpf2nd = BiquadCoeffs::makeHPF(fs, 90.0f, 0.7071f);
            p.right.isHpf18dB = false;

            p.right.bell1 = BiquadCoeffs::makePeak(fs, 250.0f, 1.0f, +2.0f);
            p.right.hasBell1 = true;

            p.right.bell2 = BiquadCoeffs::makePeak(fs, 450.0f, 1.5f, -2.0f);
            p.right.hasBell2 = true;

            p.right.highShelf = BiquadCoeffs::makeHighShelf(fs, 10500.0f, 0.7071f, +3.5f);
            p.right.hasHighShelf = true;

            p.right.lufsTrim = 1.0f;
        }
    }
};

} // namespace GuitarFixDSP
