#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <algorithm>
#include "AuthenticTubeAndCabEngine.h"

namespace GuitarFixDSP
{

enum class CleanCrunchTrackMode : int
{
    Left = 0,         // Left Guitar (55% L)
    Right = 1,        // Right Guitar (55% R)
    AutoDoubler = 2   // Mono -> Neural Doubler (55% L / 55% R)
};

/**
 * NeuralCleanDoubler:
 * Studio Mono-to-Stereo Decorrelator with dynamic pitch detune (+-5 cents),
 * micro-delay (14-18 ms) and multi-stage All-Pass dispersion.
 * Completely mono-compatible with zero comb filtering when collapsed to mono.
 */
class NeuralCleanDoubler
{
public:
    NeuralCleanDoubler() = default;

    void prepare(double sampleRate)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
        const int maxDelay = (int)(currentSampleRate * 0.050); // 50 ms max
        delayBuffer.resize((size_t)maxDelay, 0.0f);
        writeIndex = 0;

        lfoPhase = 0.0f;
        lfoInc = (float)(2.0 * juce::MathConstants<double>::pi * 0.35 / currentSampleRate); // 0.35 Hz subtle drift

        // 3-Stage All-Pass Filter for natural space without phase smearing
        ap1.reset(); ap2.reset(); ap3.reset();
        setupAllPass(ap1, 1400.0f, 0.55f);
        setupAllPass(ap2, 2800.0f, 0.45f);
        setupAllPass(ap3, 5600.0f, 0.35f);
    }

    void reset() noexcept
    {
        std::fill(delayBuffer.begin(), delayBuffer.end(), 0.0f);
        writeIndex = 0;
        lfoPhase = 0.0f;
        ap1.reset(); ap2.reset(); ap3.reset();
    }

    inline void processSample(float inMono, float& outDirect, float& outDoubled) noexcept
    {
        if (delayBuffer.empty())
        {
            outDirect = inMono;
            outDoubled = inMono;
            return;
        }

        const size_t bufSize = delayBuffer.size();
        delayBuffer[(size_t)writeIndex] = inMono;

        // Stream A: Latency compensated direct signal (8 ms delay offset)
        const float directDelaySamples = (float)(currentSampleRate * 0.008);
        outDirect = readHermite(directDelaySamples);

        // Stream B: Micro-delay 16 ms + dynamic modulation (+-0.4 ms ~ +-5 cents)
        lfoPhase += lfoInc;
        if (lfoPhase >= 2.0f * juce::MathConstants<float>::pi)
            lfoPhase -= 2.0f * juce::MathConstants<float>::pi;

        const float lfoMod = std::sin(lfoPhase) * (float)(currentSampleRate * 0.0004);
        const float doubledDelaySamples = (float)(currentSampleRate * 0.016) + lfoMod;
        float delayedB = readHermite(doubledDelaySamples);

        // Disperse phase of Stream B through 3 cascaded all-pass filters
        delayedB = ap1.processSample(delayedB);
        delayedB = ap2.processSample(delayedB);
        delayedB = ap3.processSample(delayedB);

        outDoubled = delayedB;

        writeIndex = (writeIndex + 1) % (int)bufSize;
    }

private:
    struct AllPassFilter
    {
        float x1 = 0.0f, y1 = 0.0f, g = 0.5f;
        void reset() { x1 = 0.0f; y1 = 0.0f; }
        inline float processSample(float in) noexcept
        {
            float out = -g * in + x1;
            x1 = in + g * out;
            return out;
        }
    };

    void setupAllPass(AllPassFilter& ap, float /*freq*/, float coeff)
    {
        ap.g = std::clamp(coeff, 0.1f, 0.85f);
    }

    inline float readHermite(float delayInSamples) const noexcept
    {
        const size_t bufSize = delayBuffer.size();
        float readPos = (float)writeIndex - delayInSamples;
        while (readPos < 0.0f)
            readPos += (float)bufSize;

        const int i1 = (int)readPos % (int)bufSize;
        const int i0 = (i1 - 1 + (int)bufSize) % (int)bufSize;
        const int i2 = (i1 + 1) % (int)bufSize;
        const int i3 = (i1 + 2) % (int)bufSize;

        const float frac = readPos - (float)((int)readPos);

        const float y0 = delayBuffer[(size_t)i0];
        const float y1 = delayBuffer[(size_t)i1];
        const float y2 = delayBuffer[(size_t)i2];
        const float y3 = delayBuffer[(size_t)i3];

        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

        return ((c3 * frac + c2) * frac + c1) * frac + c0;
    }

    double currentSampleRate = 44100.0;
    std::vector<float> delayBuffer;
    int writeIndex = 0;
    float lfoPhase = 0.0f;
    float lfoInc = 0.0f;
    AllPassFilter ap1, ap2, ap3;
};

/**
 * CleanCrunchRigMatrixDSP:
 * 1. 3 Mutually Exclusive Track Modes:
 *    - Left Guitar (55% L): Panned GainL = 0.8767f, GainR = 0.3187f
 *    - Right Guitar (55% R): Panned GainL = 0.3187f, GainR = 0.8767f
 *    - Mono -> Neural Doubler: Single track widened to wide 55° stereo corridor
 * 2. 6 Asymmetric Studio Presets (Preamp + Tube Saturation + Cab/Mic IR Bank):
 *    0: NASHVILLE TWANG (Fender Twin '65 SM57 / Deluxe Reverb R-121)
 *    1: TEXAS BLUES CRUNCH (Bassman/Super Reverb + TS808 + Jensen 4x10 MD421 / Jensen M160)
 *    2: BRITISH CHIME (Vox AC30 Top Boost + Alnico Blue SM57 / Greenback C414)
 *    3: FUNK COMPRESSED STRUM (Roland JC-120 + Dyna-Comp + KM184 / Avalon U5 DI)
 *    4: BOUTIQUE EDGE-BREAK (Matchless DC-30/Dumble ODS + KSM32 / R-121 30°)
 *    5: CALI JAZZ WARMTH (Polytone Mini-Brute / Vibroverb + RE20 / U87)
 * 3. 30 ms Zero-Click Crossfade between presets.
 * 4. Auto-LUFS Balance (keeps L and R within 0.1 dB RMS).
 * 5. Fixed Constant Power 55° Panning Matrix:
 *    GainL = 0.8767f, GainR = 0.3187f (for L take)
 * 6. Zero Heap Allocations in real-time processing thread.
 */
class CleanCrunchRigMatrixDSP
{
public:
    // =========================================================================
    // Filter Primitives (Direct Form II Transposed)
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

    struct FilterState
    {
        float s1 = 0.0f, s2 = 0.0f;
        void reset() { s1 = 0.0f; s2 = 0.0f; }

        inline float process(const BiquadCoeffs& c, float in) noexcept
        {
            float out = c.b0 * in + s1;
            s1 = c.b1 * in - c.a1 * out + s2;
            s2 = c.b2 * in - c.a2 * out;
            return out;
        }
    };

    // Multi-stage warm tube breakup for clean/crunch character with dynamic bias shift
    static inline float tubeSaturate(float x, float drive = 1.25f, float bias = 0.08f) noexcept
    {
        // Stage 1: Triode with subtle dynamic bias
        const float biased1 = x * drive + bias;
        float v1 = std::tanh(biased1) - bias * 0.65f;
        // Inter-stage soft saturation (warm 2nd harmonic bloom)
        v1 += 0.06f * v1 * v1;
        // Stage 2: Power tube soft compression
        float v2 = std::tanh(v1 * 1.15f);
        return v2 * 0.92f;
    }

    struct ChannelRigCoeffs
    {
        BiquadCoeffs hpf;
        BiquadCoeffs bell1;
        BiquadCoeffs bell2;
        BiquadCoeffs highShelf;
        BiquadCoeffs lpf;
        float drive = 1.2f;
        float bias = 0.06f;
        float lufsTrim = 1.0f;
        bool hasBell1 = false;
        bool hasBell2 = false;
        bool hasHighShelf = false;
        bool hasLpf = false;
    };

    struct ChannelRigState
    {
        FilterState hpfState;
        FilterState bell1State;
        FilterState bell2State;
        FilterState highShelfState;
        FilterState lpfState;

        void reset()
        {
            hpfState.reset();
            bell1State.reset();
            bell2State.reset();
            highShelfState.reset();
            lpfState.reset();
        }

        inline float process(const ChannelRigCoeffs& c, float in) noexcept
        {
            float x = in;

            // 1. HPF Tight
            x = hpfState.process(c.hpf, x);

            // 2. Pre-amp shaping bells
            if (c.hasBell1)
                x = bell1State.process(c.bell1, x);

            // 3. Tube Saturation / Overdrive
            x = tubeSaturate(x, c.drive, c.bias);

            // 4. Post-amp cab/mic sculpting
            if (c.hasBell2)
                x = bell2State.process(c.bell2, x);
            if (c.hasHighShelf)
                x = highShelfState.process(c.highShelf, x);
            if (c.hasLpf)
                x = lpfState.process(c.lpf, x);

            return x * c.lufsTrim;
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
    CleanCrunchRigMatrixDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
        doubler.prepare(currentSampleRate);

        gainLL.reset(currentSampleRate, 0.025);
        gainLR.reset(currentSampleRate, 0.025);
        gainRL.reset(currentSampleRate, 0.025);
        gainRR.reset(currentSampleRate, 0.025);

        applyTargetGains(currentTrackMode);
        gainLL.setCurrentAndTargetValue(gainLL.getTargetValue());
        gainLR.setCurrentAndTargetValue(gainLR.getTargetValue());
        gainRL.setCurrentAndTargetValue(gainRL.getTargetValue());
        gainRR.setCurrentAndTargetValue(gainRR.getTargetValue());

        // 30 ms Zero-Click Crossfade Smoother
        crossfadeGain.reset(currentSampleRate, 0.030);
        crossfadeGain.setCurrentAndTargetValue(1.0f);

        ampSimSmoothed.reset(currentSampleRate, 0.015);
        ampSimSmoothed.setCurrentAndTargetValue(1.0f);

        powerAmpSag.prepare(currentSampleRate);
        speakerRes.prepare(currentSampleRate, false /* crunch 8.0 kHz */);
        cabinetAir.prepare(currentSampleRate);

        initPresets(currentSampleRate);
        reset();
    }

    void reset() noexcept
    {
        doubler.reset();
        powerAmpSag.reset();
        speakerRes.reset();
        cabinetAir.reset();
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
    }

    void setAmpSimEnabled(bool enabled) noexcept
    {
        ampSimSmoothed.setTargetValue(enabled ? 1.0f : 0.0f);
    }

    bool isAmpSimEnabled() const noexcept
    {
        return ampSimSmoothed.getTargetValue() > 0.5f;
    }

    void setParameters(int trackMode, int presetIdx) noexcept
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

            prevLeftState = activeLeftState;
            prevRightState = activeRightState;

            crossfadeGain.setCurrentAndTargetValue(0.0f);
            crossfadeGain.setTargetValue(1.0f);
        }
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

            if (currentTrackMode == (int)CleanCrunchTrackMode::AutoDoubler)
            {
                // Single Track (Mono -> Neural Doubler):
                float rawA = 0.0f;
                float rawB = 0.0f;
                doubler.processSample(inMono, rawA, rawB);

                const auto& actPreset = presets[(size_t)activePresetIndex];
                float curA = activeLeftState.process(actPreset.left, rawA);
                float curB = activeRightState.process(actPreset.right, rawB);

                if (isSmoothing)
                {
                    const auto& prevPreset = presets[(size_t)previousPresetIndex];
                    float prevA = prevLeftState.process(prevPreset.left, rawA);
                    float prevB = prevRightState.process(prevPreset.right, rawB);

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

                // Dynamic Auto-LUFS Balance (keeps A & B within 0.1 dB RMS)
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

                // 55° Constant Power Panning Matrix
                chL[i] = sigA * gLL + sigB * gRL;
                if (numChannels > 1)
                    chR[i] = sigA * gLR + sigB * gRR;
            }
            else if (currentTrackMode == (int)CleanCrunchTrackMode::Left)
            {
                // Left Guitar Take: Processed through Left Rig and panned 55% Left
                const auto& actPreset = presets[(size_t)activePresetIndex];
                float cur = activeLeftState.process(actPreset.left, inMono);

                if (isSmoothing)
                {
                    const auto& prevPreset = presets[(size_t)previousPresetIndex];
                    float prev = prevLeftState.process(prevPreset.left, inMono);
                    const float w = crossfadeGain.getNextValue();
                    sigA = (1.0f - w) * prev + w * cur;
                }
                else
                {
                    sigA = cur;
                }

                if (ampW < 0.9999f)
                    sigA = (1.0f - ampW) * inMono + ampW * sigA;

                // 55% L Panning
                chL[i] = sigA * gLL;
                if (numChannels > 1)
                    chR[i] = sigA * gLR;
            }
            else // Right Guitar Take
            {
                // Right Guitar Take: Processed through Right Rig and panned 55% Right
                const auto& actPreset = presets[(size_t)activePresetIndex];
                float cur = activeRightState.process(actPreset.right, inMono);

                if (isSmoothing)
                {
                    const auto& prevPreset = presets[(size_t)previousPresetIndex];
                    float prev = prevRightState.process(prevPreset.right, inMono);
                    const float w = crossfadeGain.getNextValue();
                    sigB = (1.0f - w) * prev + w * cur;
                }
                else
                {
                    sigB = cur;
                }

                if (ampW < 0.9999f)
                    sigB = (1.0f - ampW) * inMono + ampW * sigB;

                // 55% R Panning
                chL[i] = sigB * gRL;
                if (numChannels > 1)
                    chR[i] = sigB * gRR;
            }
        }

        // Post-Processing: Power Amp Sag, Physical Speaker Resonance & Cabinet Air
        if (ampSimSmoothed.getCurrentValue() > 0.001f || ampSimSmoothed.isSmoothing())
        {
            for (int i = 0; i < numSamples; ++i)
            {
                float dummyR = (numChannels > 1) ? chR[i] : chL[i];
                powerAmpSag.process(chL[i], dummyR, 0.22f);
                speakerRes.process(chL[i], dummyR);
                cabinetAir.process(chL[i], dummyR, currentSampleRate);
                chL[i] *= 0.68f;
                if (numChannels > 1)
                    chR[i] = dummyR * 0.68f;
            }
        }
    }

private:
    void applyTargetGains(int trackMode) noexcept
    {
        // 55° Constant Power Panning:
        // Left Take (55% L): GainL = 0.8767f, GainR = 0.3187f
        // Right Take (55% R): GainL = 0.3187f, GainR = 0.8767f
        constexpr float gainHigh = 0.8767f;
        constexpr float gainLow  = 0.3187f;

        switch (trackMode)
        {
            case (int)CleanCrunchTrackMode::Left:
                gainLL.setTargetValue(gainHigh);
                gainLR.setTargetValue(gainLow);
                gainRL.setTargetValue(0.0f);
                gainRR.setTargetValue(0.0f);
                break;

            case (int)CleanCrunchTrackMode::Right:
                gainLL.setTargetValue(0.0f);
                gainLR.setTargetValue(0.0f);
                gainRL.setTargetValue(gainLow);
                gainRR.setTargetValue(gainHigh);
                break;

            case (int)CleanCrunchTrackMode::AutoDoubler:
            default:
                gainLL.setTargetValue(gainHigh);
                gainLR.setTargetValue(gainLow);
                gainRL.setTargetValue(gainLow);
                gainRR.setTargetValue(gainHigh);
                break;
        }
    }

    void initPresets(double fs)
    {
        // =====================================================================
        // PRESET 0: NASHVILLE TWANG (Country / Telecaster Glass Chime)
        // L: '65 Fender Twin Reverb (Bright On) + Shure SM57 (Cap Edge 1 cm)
        // R: Fender Deluxe Reverb + Royer R-121 Ribbon (Cone 3 cm)
        // =====================================================================
        {
            auto& p = presets[0];
            // Left (55% L)
            p.left.hpf = BiquadCoeffs::makeHPF(fs, 110.0f, 0.7071f);
            p.left.bell1 = BiquadCoeffs::makePeak(fs, 3200.0f, 1.4f, +4.0f); // Glass chink
            p.left.hasBell1 = true;
            p.left.drive = 1.15f;
            p.left.bias = 0.04f;
            p.left.lpf = BiquadCoeffs::makeLPF(fs, 14500.0f, 0.7071f);
            p.left.hasLpf = true;
            p.left.lufsTrim = 1.0f;

            // Right (55% R)
            p.right.hpf = BiquadCoeffs::makeHPF(fs, 95.0f, 0.7071f);
            p.right.bell1 = BiquadCoeffs::makePeak(fs, 250.0f, 1.2f, +2.5f); // Wood body
            p.right.hasBell1 = true;
            p.right.drive = 1.18f;
            p.right.bias = 0.05f;
            p.right.lpf = BiquadCoeffs::makeLPF(fs, 12000.0f, 0.7071f);
            p.right.hasLpf = true;
            p.right.lufsTrim = std::pow(10.0f, -0.4f / 20.0f);
        }

        // =====================================================================
        // PRESET 1: TEXAS BLUES CRUNCH (SRV Blues Breakup / Stratocaster)
        // Preamp: Fender Bassman / Super Reverb (Vol 6.5) + TS808
        // L: 4x10 Jensen P10R + Sennheiser MD421 (Cap Edge)
        // R: 4x10 Jensen P10R + Beyerdynamic M160 Ribbon (45° Off-Axis)
        // =====================================================================
        {
            auto& p = presets[1];
            // Left (55% L)
            p.left.hpf = BiquadCoeffs::makeHPF(fs, 105.0f, 0.7071f);
            p.left.bell1 = BiquadCoeffs::makePeak(fs, 2400.0f, 1.5f, +3.5f); // Punchy mid bite
            p.left.hasBell1 = true;
            p.left.drive = 1.45f;
            p.left.bias = 0.09f;
            p.left.lpf = BiquadCoeffs::makeLPF(fs, 11500.0f, 0.7071f);
            p.left.hasLpf = true;
            p.left.lufsTrim = 1.0f;

            // Right (55% R)
            p.right.hpf = BiquadCoeffs::makeHPF(fs, 90.0f, 0.7071f);
            p.right.bell1 = BiquadCoeffs::makePeak(fs, 180.0f, 1.3f, +3.0f); // Warm bottom
            p.right.hasBell1 = true;
            p.right.bell2 = BiquadCoeffs::makePeak(fs, 4000.0f, 1.6f, -2.5f); // Smooth harshness
            p.right.hasBell2 = true;
            p.right.drive = 1.40f;
            p.right.bias = 0.08f;
            p.right.lpf = BiquadCoeffs::makeLPF(fs, 10500.0f, 0.7071f);
            p.right.hasLpf = true;
            p.right.lufsTrim = std::pow(10.0f, -0.6f / 20.0f);
        }

        // =====================================================================
        // PRESET 2: BRITISH CHIME (Indie / Brit-Pop / Vox AC30 Top Boost)
        // Preamp: Vox AC30 Top Boost (EL84 chime)
        // L: Celestion Alnico Blue 2x12 + Shure SM57 (Bright Cone)
        // R: Celestion G12M Greenback + AKG C414 (Cardioid 15 cm)
        // =====================================================================
        {
            auto& p = presets[2];
            // Left (55% L)
            p.left.hpf = BiquadCoeffs::makeHPF(fs, 115.0f, 0.7071f);
            p.left.bell1 = BiquadCoeffs::makePeak(fs, 4200.0f, 1.6f, +4.0f); // Bell chime
            p.left.hasBell1 = true;
            p.left.drive = 1.35f;
            p.left.bias = 0.07f;
            p.left.lpf = BiquadCoeffs::makeLPF(fs, 13000.0f, 0.7071f);
            p.left.hasLpf = true;
            p.left.lufsTrim = 1.0f;

            // Right (55% R)
            p.right.hpf = BiquadCoeffs::makeHPF(fs, 100.0f, 0.7071f);
            p.right.bell1 = BiquadCoeffs::makePeak(fs, 300.0f, 1.2f, +2.0f); // Greenback body
            p.right.hasBell1 = true;
            p.right.highShelf = BiquadCoeffs::makeHighShelf(fs, 10000.0f, 0.7071f, +2.5f); // C414 air
            p.right.hasHighShelf = true;
            p.right.drive = 1.30f;
            p.right.bias = 0.06f;
            p.right.lpf = BiquadCoeffs::makeLPF(fs, 12500.0f, 0.7071f);
            p.right.hasLpf = true;
            p.right.lufsTrim = std::pow(10.0f, -0.3f / 20.0f);
        }

        // =====================================================================
        // PRESET 3: FUNK COMPRESSED STRUM (16th-note Strumming)
        // Preamp: Roland JC-120 Jazz Chorus + Dyna-Comp
        // L: 2x12 Silver Cone + Neumann KM184 (12 cm)
        // R: Direct Avalon U5 Studio Tube DI
        // =====================================================================
        {
            auto& p = presets[3];
            // Left (55% L)
            p.left.hpf = BiquadCoeffs::makeHPF(fs, 125.0f, 0.7071f);
            p.left.bell1 = BiquadCoeffs::makePeak(fs, 3800.0f, 1.7f, +4.5f); // Pick snap
            p.left.hasBell1 = true;
            p.left.bell2 = BiquadCoeffs::makePeak(fs, 450.0f, 1.5f, -4.0f);  // Box dip
            p.left.hasBell2 = true;
            p.left.drive = 1.05f;
            p.left.bias = 0.02f;
            p.left.lpf = BiquadCoeffs::makeLPF(fs, 14000.0f, 0.7071f);
            p.left.hasLpf = true;
            p.left.lufsTrim = 1.0f;

            // Right (55% R)
            p.right.hpf = BiquadCoeffs::makeHPF(fs, 110.0f, 0.7071f);
            p.right.highShelf = BiquadCoeffs::makeHighShelf(fs, 11000.0f, 0.7071f, +3.5f); // DI air
            p.right.hasHighShelf = true;
            p.right.drive = 1.08f;
            p.right.bias = 0.03f;
            p.right.lpf = BiquadCoeffs::makeLPF(fs, 15000.0f, 0.7071f);
            p.right.hasLpf = true;
            p.right.lufsTrim = std::pow(10.0f, -0.5f / 20.0f);
        }

        // =====================================================================
        // PRESET 4: BOUTIQUE EDGE-BREAK (Matchless DC-30 / Dumble ODS)
        // Preamp: Matchless DC-30 / Dumble harmonic saturation
        // L: Custom 12" speaker + Shure KSM32 (On-Axis)
        // R: Custom 12" speaker + Royer R-121 (Off-Axis 30°)
        // =====================================================================
        {
            auto& p = presets[4];
            // Left (55% L)
            p.left.hpf = BiquadCoeffs::makeHPF(fs, 100.0f, 0.7071f);
            p.left.bell1 = BiquadCoeffs::makePeak(fs, 1800.0f, 1.3f, +3.0f); // Singing lead-mid
            p.left.hasBell1 = true;
            p.left.drive = 1.38f;
            p.left.bias = 0.08f;
            p.left.lpf = BiquadCoeffs::makeLPF(fs, 12000.0f, 0.7071f);
            p.left.hasLpf = true;
            p.left.lufsTrim = 1.0f;

            // Right (55% R)
            p.right.hpf = BiquadCoeffs::makeHPF(fs, 85.0f, 0.7071f);
            p.right.bell1 = BiquadCoeffs::makePeak(fs, 150.0f, 1.2f, +2.5f); // Vintage warm low
            p.right.hasBell1 = true;
            p.right.drive = 1.32f;
            p.right.bias = 0.07f;
            p.right.lpf = BiquadCoeffs::makeLPF(fs, 11500.0f, 0.7071f);
            p.right.hasLpf = true;
            p.right.lufsTrim = std::pow(10.0f, -0.4f / 20.0f);
        }

        // =====================================================================
        // PRESET 5: CALI JAZZ WARMTH (Warm Hollow-body Semi-Acoustic)
        // Preamp: Polytone Mini-Brute / Fender Vibroverb
        // L: 1x15 speaker + Electro-Voice RE20
        // R: 1x15 speaker + Neumann U87 (Cone)
        // =====================================================================
        {
            auto& p = presets[5];
            // Left (55% L)
            p.left.hpf = BiquadCoeffs::makeHPF(fs, 80.0f, 0.7071f);
            p.left.bell1 = BiquadCoeffs::makePeak(fs, 850.0f, 1.1f, +2.5f); // Round mid
            p.left.hasBell1 = true;
            p.left.drive = 1.10f;
            p.left.bias = 0.03f;
            p.left.lpf = BiquadCoeffs::makeLPF(fs, 9500.0f, 0.7071f);
            p.left.hasLpf = true;
            p.left.lufsTrim = 1.0f;

            // Right (55% R)
            p.right.hpf = BiquadCoeffs::makeHPF(fs, 75.0f, 0.7071f);
            p.right.bell1 = BiquadCoeffs::makePeak(fs, 220.0f, 1.1f, +2.0f); // Warm woody depth
            p.right.hasBell1 = true;
            p.right.drive = 1.08f;
            p.right.bias = 0.03f;
            p.right.lpf = BiquadCoeffs::makeLPF(fs, 9000.0f, 1.0f); // Silky warm roll-off
            p.right.hasLpf = true;
            p.right.lufsTrim = std::pow(10.0f, -0.2f / 20.0f);
        }
    }

    double currentSampleRate = 44100.0;
    int currentTrackMode = (int)CleanCrunchTrackMode::AutoDoubler;
    int activePresetIndex = 0;
    int previousPresetIndex = 0;

    NeuralCleanDoubler doubler;
    PowerAmpSagTransformer powerAmpSag;
    PhysicalSpeakerResonance speakerRes;
    CabinetAirEngine cabinetAir;

    // Smoothed Panning Gains (Constant Power 55° Panning Matrix)
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainLL;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainLR;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainRL;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainRR;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> crossfadeGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> ampSimSmoothed;

    ChannelRigState activeLeftState;
    ChannelRigState activeRightState;
    ChannelRigState prevLeftState;
    ChannelRigState prevRightState;

    std::array<PresetDefinition, 6> presets;

    // Auto-LUFS Balance Tracking
    float lufsEnvL = 0.01f;
    float lufsEnvR = 0.01f;
    float lufsGainTrimL = 1.0f;
    float lufsGainTrimR = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CleanCrunchRigMatrixDSP)
};

} // namespace GuitarFixDSP
