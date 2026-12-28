#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <algorithm>
#include "AuthenticTubeAndCabEngine.h"

namespace GuitarFixDSP
{

/**
 * RhythmRigMatrixDSP:
 * Studio asymmetric stereo wall (100% L / 100% R) with 6 genre presets
 * of Amps, Cabs & Microphones (L/R Asymmetric Rigs) + Mono-Safe Auto-Doubler.
 *
 * Presets:
 * 0: Modern Metal (Peavey 5150 + TS9 | L: Mesa V30 SM57 Cap Edge | R: Mesa V30 R-121 Cone)
 * 1: Heavy / Thrash (Mesa Dual Rectifier + OD808 | L: 4x12 V30 SM57 Cap Edge | R: 4x12 G12T-75 MD421 Off-Axis)
 * 2: Classic Rock (Marshall JCM800/Plexi | L: 1960A Greenback G12M SM57 | R: 1960B G12H-30 U87 Cone)
 * 3: Punk / Alt Rock (Marshall JCM900/Orange | L: 4x12 V30 SM57 | R: Orange 4x12 V30 e906 Off-Axis)
 * 4: Indie / Garage (Vox AC30 / RAT | L: Open-Back 2x12 Alnico Blue SM57 | R: Semi-Open Greenback M160 Cone)
 * 5: Doom / Stoner (Orange OR120 / Matamp + Fuzz | L: 4x12 G12K-100 MD421 | R: Swamp Thang R-121 + SM7B)
 */
class RhythmRigMatrixDSP
{
public:
    // =========================================================================
    // Filter Primitives (Direct Form II Transposed for maximum numeric stability)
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

        static BiquadCoeffs makeHPF(double fs, float f0, float Q = 0.7071f)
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

        static BiquadCoeffs makeLPF(double fs, float f0, float Q = 0.7071f)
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

    struct FirstOrderLPFCoeffs
    {
        float b0 = 0.0f, b1 = 0.0f, a1 = 0.0f;

        static FirstOrderLPFCoeffs make(double fs, float f0)
        {
            FirstOrderLPFCoeffs c;
            const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0;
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

    // =========================================================================
    // AutoDoubler: 3-Stage Mono-Compatible Decorrelator (Right channel)
    // =========================================================================
    class AutoDoubler
    {
    public:
        static constexpr int kMaxDelaySamples = 9600; // 50 ms @ 192 kHz

        AutoDoubler()
        {
            delayBuffer.fill(0.0f);
        }

        void prepare(double sr)
        {
            sampleRate = sr > 8000.0 ? sr : 44100.0;
            writeIndex = 0;
            lfoPhase = 0.0f;
            delayBuffer.fill(0.0f);

            // 2 allpass stages: 320 Hz and 1400 Hz
            allpass1.prepare(sampleRate, 320.0f);
            allpass2.prepare(sampleRate, 1400.0f);
        }

        void reset()
        {
            delayBuffer.fill(0.0f);
            lfoPhase = 0.0f;
            allpass1.reset();
            allpass2.reset();
        }

        inline void process(float inL, float inR, float& outL, float& outR) noexcept
        {
            // 1. Mono sum
            const float monoIn = (inL + inR) * 0.70710678f;

            // 2. Left channel receives monoIn directly
            outL = monoIn;

            // 3. Right channel: Haas delay + pitch modulation + allpass dispersion
            delayBuffer[writeIndex] = monoIn;

            // Modulated delay: 12.5 ms +/- 0.35 ms (0.65 Hz)
            const float lfo = std::sin(lfoPhase);
            lfoPhase += (float)(juce::MathConstants<double>::twoPi * 0.65 / sampleRate);
            if (lfoPhase >= (float)juce::MathConstants<double>::twoPi)
                lfoPhase -= (float)juce::MathConstants<double>::twoPi;

            const float delaySec = 0.0125f + 0.00035f * lfo;
            const float delaySamples = delaySec * (float)sampleRate;

            // Read from circular buffer with linear interpolation
            float readPos = (float)writeIndex - delaySamples;
            while (readPos < 0.0f)
                readPos += (float)kMaxDelaySamples;

            size_t r0 = (size_t)readPos;
            size_t r1 = (r0 + 1) % (size_t)kMaxDelaySamples;
            float frac = readPos - (float)r0;
            float delayedSample = delayBuffer[r0] + frac * (delayBuffer[r1] - delayBuffer[r0]);

            writeIndex = (writeIndex + 1) % (size_t)kMaxDelaySamples;

            // 2 stages of All-Pass phase dispersion at 320 Hz and 1400 Hz
            outR = allpass2.process(allpass1.process(delayedSample));
        }

    private:
        double sampleRate = 44100.0;
        std::array<float, kMaxDelaySamples> delayBuffer;
        size_t writeIndex = 0;
        float lfoPhase = 0.0f;

        struct FirstOrderAllPass
        {
            float alpha = 0.0f;
            float s1 = 0.0f;

            void prepare(double sr, float freq)
            {
                float omega = std::tan((float)(juce::MathConstants<double>::pi * (double)freq / sr));
                alpha = (omega - 1.0f) / (omega + 1.0f);
                s1 = 0.0f;
            }

            void reset() { s1 = 0.0f; }

            inline float process(float x) noexcept
            {
                float y = alpha * x + s1;
                s1 = x - alpha * y;
                return y;
            }
        };

        FirstOrderAllPass allpass1;
        FirstOrderAllPass allpass2;
    };

    // =========================================================================
    // Genre Rig Definition & Filterbank
    // =========================================================================
    struct RigFilterbank
    {
        float driveBaseDb = 20.0f;
        float leftTrimGain = 1.0f;
        float rightTrimGain = 1.0f;

        // Pre-Boost (Common to L & R before waveshaper)
        BiquadCoeffs preHpf;
        BiquadCoeffs preBell;
        BiquadCoeffs preLpf; // Optional LPF
        bool hasPreLpf = false;

        // Left Cab & Mic
        BiquadCoeffs leftCabHpf2nd;
        FirstOrderHPFCoeffs leftCabHpf1st;
        bool leftHpfIs18dB = true;

        BiquadCoeffs leftBell1;
        BiquadCoeffs leftBell2;
        BiquadCoeffs leftBell3;
        bool hasLeftBell3 = false;

        BiquadCoeffs leftCabLpf1;
        BiquadCoeffs leftCabLpf2;
        FirstOrderLPFCoeffs leftCabLpf1st;
        bool leftLpfIs24dB = true; // true = 24dB (two 2nd order), false = 18dB (one 2nd order + 1st order)

        // Right Cab & Mic
        BiquadCoeffs rightCabHpf2nd;
        FirstOrderHPFCoeffs rightCabHpf1st;
        bool rightHpfIs18dB = true;

        BiquadCoeffs rightBell1;
        BiquadCoeffs rightBell2;
        BiquadCoeffs rightBell3;
        bool hasRightBell3 = false;

        BiquadCoeffs rightCabLpf1;
        BiquadCoeffs rightCabLpf2;
        FirstOrderLPFCoeffs rightCabLpf1st;
        bool rightLpfIs24dB = true;

        // Channel filter states for running
        struct ChannelState
        {
            FilterState preHpf;
            FilterState preBell;
            FilterState preLpf;

            FilterState cabHpf2nd;
            FirstOrderState cabHpf1st;

            FilterState bell1;
            FilterState bell2;
            FilterState bell3;

            FilterState cabLpf1;
            FilterState cabLpf2;
            FirstOrderState cabLpf1st;

            void reset()
            {
                preHpf.reset();
                preBell.reset();
                preLpf.reset();
                cabHpf2nd.reset();
                cabHpf1st.reset();
                bell1.reset();
                bell2.reset();
                bell3.reset();
                cabLpf1.reset();
                cabLpf2.reset();
                cabLpf1st.reset();
            }
        };

        ChannelState stateL;
        ChannelState stateR;

        void resetStates()
        {
            stateL.reset();
            stateR.reset();
        }
    };

    // =========================================================================
    // Constructor / Prepare / Reset
    // =========================================================================
    RhythmRigMatrixDSP()
        : oversampler(2, 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple)
    {
    }

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate > 8000.0 ? sampleRate : 44100.0;
        currentBlockSize = samplesPerBlock > 0 ? samplesPerBlock : 512;

        autoDoubler.prepare(currentSampleRate);

        oversampler.reset();
        oversampler.initProcessing((size_t)currentBlockSize);

        tubePreamp.prepare(currentSampleRate, currentBlockSize);
        powerAmpSag.prepare(currentSampleRate);
        speakerRes.prepare(currentSampleRate, true /* isHighGain */);
        cabinetAir.prepare(currentSampleRate);

        crossfadeGain.reset(currentSampleRate, 0.015); // 15 ms crossfade
        crossfadeGain.setCurrentAndTargetValue(1.0f);

        ampSimSmoothed.reset(currentSampleRate, 0.015); // 15 ms click-free crossfade for amp sim bypass
        ampSimSmoothed.setCurrentAndTargetValue(1.0f);

        // Scratch buffer for crossfading
        fadeBuffer.setSize(2, std::max(currentBlockSize, 2048), false, false, true);
        fadeBuffer.clear();
        dryBypassBuffer.setSize(2, std::max(currentBlockSize, 2048), false, false, true);
        dryBypassBuffer.clear();

        // 1. Hardcoded Safety Band-Limit: HPF 75 Hz (18 dB/oct) & LPF 11.5 kHz (12 dB/oct)
        safetyHpf2nd = BiquadCoeffs::makeHPF(currentSampleRate, 75.0f, 0.7071f);
        safetyHpf1st = FirstOrderHPFCoeffs::make(currentSampleRate, 75.0f);
        safetyLpf2nd = BiquadCoeffs::makeLPF(currentSampleRate, 11500.0f, 0.7071f);

        safetyHpf2ndL.reset(); safetyHpf2ndR.reset();
        safetyHpf1stL.reset(); safetyHpf1stR.reset();
        safetyLpf2ndL.reset(); safetyLpf2ndR.reset();

        initGenrePresets(currentSampleRate);
    }

    void reset() noexcept
    {
        autoDoubler.reset();
        oversampler.reset();
        tubePreamp.reset();
        powerAmpSag.reset();
        speakerRes.reset();
        cabinetAir.reset();
        crossfadeGain.setCurrentAndTargetValue(1.0f);
        ampSimSmoothed.setCurrentAndTargetValue(ampSimSmoothed.getTargetValue());
        fadeBuffer.clear();
        dryBypassBuffer.clear();

        safetyHpf2ndL.reset(); safetyHpf2ndR.reset();
        safetyHpf1stL.reset(); safetyHpf1stR.reset();
        safetyLpf2ndL.reset(); safetyLpf2ndR.reset();

        for (auto& rig : rigs)
            rig.resetStates();
    }

    void setAmpSimEnabled(bool enabled) noexcept
    {
        ampSimSmoothed.setTargetValue(enabled ? 1.0f : 0.0f);
    }

    bool isAmpSimEnabled() const noexcept
    {
        return ampSimSmoothed.getTargetValue() > 0.5f;
    }

    void setParameters(int trackModeIdx, int presetIdx, float drivePct = 50.0f, float widthPct = 100.0f) noexcept
    {
        trackMode = std::clamp(trackModeIdx, 0, 2);
        int clampedPreset = std::clamp(presetIdx, 0, 5);

        if (clampedPreset != targetPresetIndex)
        {
            previousPresetIndex = activePresetIndex;
            targetPresetIndex = clampedPreset;
            activePresetIndex = clampedPreset;
            crossfadeGain.setCurrentAndTargetValue(0.0f);
            crossfadeGain.setTargetValue(1.0f);
        }

        drivePercent = std::clamp(drivePct, 0.0f, 100.0f);
        widthPercent = std::clamp(widthPct, 0.0f, 100.0f);
    }

    // =========================================================================
    // Process Block
    // =========================================================================
    void process(juce::AudioBuffer<float>& buffer, int numSamples) noexcept
    {
        if (numSamples <= 0 || buffer.getNumChannels() < 2)
            return;

        float* pL = buffer.getWritePointer(0);
        float* pR = buffer.getWritePointer(1);

        // 1. Input Routing by Track Mode:
        // 0 = Left Guitar (90% L)
        // 1 = Right Guitar (90% R)
        // 2 = Single Track (Stereo Doubler)
        if (trackMode == 2)
        {
            for (int i = 0; i < numSamples; ++i)
                autoDoubler.process(pL[i], pR[i], pL[i], pR[i]);
        }
        else
        {
            // Mono sum input for clean double tracking feeds
            for (int i = 0; i < numSamples; ++i)
            {
                float mono = (pL[i] + pR[i]) * 0.70710678f;
                pL[i] = mono;
                pR[i] = mono;
            }
        }

        // 2. Preset Processing with 15ms click-free crossfading & Amp Sim Bypass
        const bool ampSimBypassed = (ampSimSmoothed.getCurrentValue() <= 0.0001f && !ampSimSmoothed.isSmoothing());
        const bool ampSimSmoothing = ampSimSmoothed.isSmoothing();

        if (!ampSimBypassed)
        {
            if (ampSimSmoothing)
            {
                dryBypassBuffer.setSize(2, numSamples, false, false, true);
                dryBypassBuffer.copyFrom(0, 0, buffer, 0, 0, numSamples);
                dryBypassBuffer.copyFrom(1, 0, buffer, 1, 0, numSamples);
            }

            const float driveNorm = drivePercent * 0.01f;
            const float makeupTrim = juce::Decibels::decibelsToGain(-14.0f - (driveNorm * 4.0f));

            if (crossfadeGain.isSmoothing())
            {
                // Prepare fadeBuffer copy for previous preset
                fadeBuffer.setSize(2, numSamples, false, false, true);
                fadeBuffer.copyFrom(0, 0, buffer, 0, 0, numSamples);
                fadeBuffer.copyFrom(1, 0, buffer, 1, 0, numSamples);

                // Process previous preset in fadeBuffer
                processRig(rigs[(size_t)previousPresetIndex], previousPresetIndex, fadeBuffer, numSamples, driveNorm, makeupTrim);

                // Process active preset in primary buffer
                processRig(rigs[(size_t)activePresetIndex], activePresetIndex, buffer, numSamples, driveNorm, makeupTrim);

                // Crossfade sample-by-sample
                float* prevL = fadeBuffer.getWritePointer(0);
                float* prevR = fadeBuffer.getWritePointer(1);
                for (int i = 0; i < numSamples; ++i)
                {
                    const float fade = crossfadeGain.getNextValue();
                    pL[i] = prevL[i] * (1.0f - fade) + pL[i] * fade;
                    pR[i] = prevR[i] * (1.0f - fade) + pR[i] * fade;
                }
            }
            else
            {
                processRig(rigs[(size_t)activePresetIndex], activePresetIndex, buffer, numSamples, driveNorm, makeupTrim);
            }

            if (ampSimSmoothing)
            {
                const float* dryL = dryBypassBuffer.getReadPointer(0);
                const float* dryR = dryBypassBuffer.getReadPointer(1);
                for (int i = 0; i < numSamples; ++i)
                {
                    const float w = ampSimSmoothed.getNextValue();
                    pL[i] = dryL[i] * (1.0f - w) + pL[i] * w;
                    pR[i] = dryR[i] * (1.0f - w) + pR[i] * w;
                }
            }
        }

        // 3. Post-START Hardcoded Band-Limit: HPF 75 Hz (18 dB/oct) & LPF 11.5 kHz (12 dB/oct)
        for (int i = 0; i < numSamples; ++i)
        {
            pL[i] = safetyHpf1stL.process(safetyHpf1st, safetyHpf2ndL.process(safetyHpf2nd, pL[i]));
            pL[i] = safetyLpf2ndL.process(safetyLpf2nd, pL[i]);

            pR[i] = safetyHpf1stR.process(safetyHpf1st, safetyHpf2ndR.process(safetyHpf2nd, pR[i]));
            pR[i] = safetyLpf2ndR.process(safetyLpf2nd, pR[i]);
        }

        // 4. Stereo Panning / Width Application based on Track Mode
        const float widthNorm = widthPercent * 0.01f;
        if (trackMode == 0) // Left Guitar: 90% L (pL: 0.9487f, pR: 0.3162f bleed)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                float s = pL[i];
                pL[i] = s * 0.9487f;
                pR[i] = s * 0.3162f;
            }
        }
        else if (trackMode == 1) // Right Guitar: 90% R (pL: 0.3162f bleed, pR: 0.9487f)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                float s = pR[i];
                pL[i] = s * 0.3162f;
                pR[i] = s * 0.9487f;
            }
        }
        else // Single Track (Stereo Doubler with M/S width)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                const float mid = 0.5f * (pL[i] + pR[i]);
                const float side = 0.5f * (pL[i] - pR[i]) * widthNorm;
                pL[i] = mid + side;
                pR[i] = mid - side;
            }
        }
    }

private:
    // =========================================================================
    // Single Rig Processor
    // =========================================================================
    void processRig(RigFilterbank& rig, int presetIdx, juce::AudioBuffer<float>& buf,
                    int numSamples, float driveNorm, float makeupTrim) noexcept
    {
        float* pL = buf.getWritePointer(0);
        float* pR = buf.getWritePointer(1);

        // Step A: Pre-Boost Filter (before distortion)
        for (int i = 0; i < numSamples; ++i)
        {
            float sL = rig.stateL.preHpf.process(rig.preHpf, pL[i]);
            sL = rig.stateL.preBell.process(rig.preBell, sL);
            if (rig.hasPreLpf)
                sL = rig.stateL.preLpf.process(rig.preLpf, sL);
            pL[i] = sL;

            float sR = rig.stateR.preHpf.process(rig.preHpf, pR[i]);
            sR = rig.stateR.preBell.process(rig.preBell, sR);
            if (rig.hasPreLpf)
                sR = rig.stateR.preLpf.process(rig.preLpf, sR);
            pR[i] = sR;
        }

        // Step B: Multi-Stage Tube Preamp (4x oversampled) + Power Amp Sag & Transformer Saturation
        const float actualDriveDb = rig.driveBaseDb + (driveNorm - 0.5f) * 16.0f;
        const float gain1 = juce::Decibels::decibelsToGain(actualDriveDb * 0.55f);
        const float gain2 = juce::Decibels::decibelsToGain(actualDriveDb * 0.45f);

        tubePreamp.process(buf, numSamples, gain1, gain2, true /* isColdClipper */);

        for (int i = 0; i < numSamples; ++i)
        {
            powerAmpSag.process(pL[i], pR[i], 0.28f);
        }

        // Step C: Dual Asymmetric Cab & Mic Filterbank (L vs R)
        for (int i = 0; i < numSamples; ++i)
        {
            // Left Channel Cab & Mic
            float sL = pL[i];
            if (rig.leftHpfIs18dB)
                sL = rig.stateL.cabHpf1st.process(rig.leftCabHpf1st, rig.stateL.cabHpf2nd.process(rig.leftCabHpf2nd, sL));
            else
                sL = rig.stateL.cabHpf2nd.process(rig.leftCabHpf2nd, sL);

            sL = rig.stateL.bell1.process(rig.leftBell1, sL);
            sL = rig.stateL.bell2.process(rig.leftBell2, sL);
            if (rig.hasLeftBell3)
                sL = rig.stateL.bell3.process(rig.leftBell3, sL);

            if (rig.leftLpfIs24dB)
                sL = rig.stateL.cabLpf2.process(rig.leftCabLpf2, rig.stateL.cabLpf1.process(rig.leftCabLpf1, sL));
            else
                sL = rig.stateL.cabLpf1st.processLPF(rig.leftCabLpf1st, rig.stateL.cabLpf1.process(rig.leftCabLpf1, sL));

            // Right Channel Cab & Mic
            float sR = pR[i];
            if (rig.rightHpfIs18dB)
                sR = rig.stateR.cabHpf1st.process(rig.rightCabHpf1st, rig.stateR.cabHpf2nd.process(rig.rightCabHpf2nd, sR));
            else
                sR = rig.stateR.cabHpf2nd.process(rig.rightCabHpf2nd, sR);

            sR = rig.stateR.bell1.process(rig.rightBell1, sR);
            sR = rig.stateR.bell2.process(rig.rightBell2, sR);
            if (rig.hasRightBell3)
                sR = rig.stateR.bell3.process(rig.rightBell3, sR);

            if (rig.rightLpfIs24dB)
                sR = rig.stateR.cabLpf2.process(rig.rightCabLpf2, rig.stateR.cabLpf1.process(rig.rightCabLpf1, sR));
            else
                sR = rig.stateR.cabLpf1st.processLPF(rig.rightCabLpf1st, rig.stateR.cabLpf1.process(rig.rightCabLpf1, sR));

            // Step D: Physical Speaker Resonance + Cabinet Air
            speakerRes.process(sL, sR);
            cabinetAir.process(sL, sR, currentSampleRate);

            pL[i] = sL * rig.leftTrimGain * makeupTrim * 0.42f;
            pR[i] = sR * rig.rightTrimGain * makeupTrim * 0.42f;
        }
    }

    // =========================================================================
    // Waveshaper Architectures per Genre
    // =========================================================================
    static inline float applyWaveshaper(int presetIdx, float in, float preDriveGain) noexcept
    {
        const float x = in * preDriveGain;

        switch (presetIdx)
        {
            case 0: // MODERN METAL: Peavey 5150 High-Gain Asymmetrical tanh with sag
            {
                float s = std::tanh(x * 1.5f);
                return s - 0.06f * (s * s - 0.5f * std::abs(s));
            }
            case 1: // HEAVY / THRASH: Dual Rectifier Modern Tube Distortion (Rich 2nd & 3rd harmonics)
            {
                float s = std::tanh(x * 1.3f) + 0.12f * std::tanh(0.8f * x * x);
                return s * 0.9f;
            }
            case 2: // CLASSIC ROCK: JCM800 / Plexi Soft Asymmetrical Tube Crunch
            {
                float pos = std::tanh(x * 1.1f);
                float neg = std::tanh(x * 0.85f);
                return (x >= 0.0f ? pos : neg);
            }
            case 3: // PUNK / ALT ROCK: JCM900 / Orange Gritty Grain Punch
            {
                float c = std::clamp(x * 1.25f, -1.25f, 1.25f);
                return c - 0.16f * (c * c * c);
            }
            case 4: // INDIE / GARAGE: Vox AC30 Top Boost / ProCo RAT Diode Clipper with Attack Compression
            {
                float clipped = std::clamp(x * 1.35f, -1.0f, 1.0f);
                return clipped - 0.12f * std::tanh(clipped * 2.0f);
            }
            case 5: // DOOM / STONER: Matamp / OR120 + 2-Stage Quadratic Fuzz Saturator
            {
                float stage1 = std::tanh(x * 1.7f);
                float stage2 = std::copysign(1.0f - std::exp(-std::abs(stage1 * 2.2f)), stage1);
                return stage2 * 0.92f;
            }
            default:
                return std::tanh(x);
        }
    }

    // =========================================================================
    // Filter Initialization for the 6 Presets
    // =========================================================================
    void initGenrePresets(double fs)
    {
        // ---------------------------------------------------------------------
        // Preset 0: MODERN METAL
        // ---------------------------------------------------------------------
        {
            auto& r = rigs[0];
            r.driveBaseDb = 24.0f;
            r.leftTrimGain  = juce::Decibels::decibelsToGain(+1.05f);
            r.rightTrimGain = juce::Decibels::decibelsToGain(-1.70f);

            // Pre-Boost: TS9 HPF 160 Hz (12dB) + Bell +6.5dB @ 1.4kHz (Q=1.4) + LPF 4.5kHz (12dB)
            r.preHpf = BiquadCoeffs::makeHPF(fs, 160.0f, 0.7071f);
            r.preBell = BiquadCoeffs::makePeak(fs, 1400.0f, 1.4f, 6.5f);
            r.preLpf = BiquadCoeffs::makeLPF(fs, 4500.0f, 0.7071f);
            r.hasPreLpf = true;

            // Left (Mesa V30 + SM57 Cap Edge):
            // HPF 85Hz (18dB, Q=1.15), Bell 380Hz (-3.5dB, Q=1.5), Bell 2.9k (+4.5dB, Q=1.8), Bell 4.2k (+2.5dB, Q=2.5), LPF 6.2k (24dB)
            r.leftCabHpf2nd = BiquadCoeffs::makeHPF(fs, 85.0f, 1.15f);
            r.leftCabHpf1st = FirstOrderHPFCoeffs::make(fs, 85.0f);
            r.leftHpfIs18dB = true;

            r.leftBell1 = BiquadCoeffs::makePeak(fs, 380.0f, 1.5f, -3.5f);
            r.leftBell2 = BiquadCoeffs::makePeak(fs, 2900.0f, 1.8f, 4.5f);
            r.leftBell3 = BiquadCoeffs::makePeak(fs, 4200.0f, 2.5f, 2.5f);
            r.hasLeftBell3 = true;

            r.leftCabLpf1 = BiquadCoeffs::makeLPF(fs, 6200.0f, 0.7071f);
            r.leftCabLpf2 = BiquadCoeffs::makeLPF(fs, 6200.0f, 0.7071f);
            r.leftLpfIs24dB = true;

            // Right (Mesa V30 + R-121 Ribbon + SM57 Cone):
            // HPF 80Hz (18dB, Q=1.25), Bell 145Hz (+3.0dB, Q=1.4), Bell 1.8k (+2.0dB, Q=1.3), Bell 3.8k (-2.5dB, Q=2.0), LPF 5.1k (24dB)
            r.rightCabHpf2nd = BiquadCoeffs::makeHPF(fs, 80.0f, 1.25f);
            r.rightCabHpf1st = FirstOrderHPFCoeffs::make(fs, 80.0f);
            r.rightHpfIs18dB = true;

            r.rightBell1 = BiquadCoeffs::makePeak(fs, 145.0f, 1.4f, 3.0f);
            r.rightBell2 = BiquadCoeffs::makePeak(fs, 1800.0f, 1.3f, 2.0f);
            r.rightBell3 = BiquadCoeffs::makePeak(fs, 3800.0f, 2.0f, -2.5f);
            r.hasRightBell3 = true;

            r.rightCabLpf1 = BiquadCoeffs::makeLPF(fs, 5100.0f, 0.7071f);
            r.rightCabLpf2 = BiquadCoeffs::makeLPF(fs, 5100.0f, 0.7071f);
            r.rightLpfIs24dB = true;
            r.resetStates();
        }

        // ---------------------------------------------------------------------
        // Preset 1: HEAVY / THRASH
        // ---------------------------------------------------------------------
        {
            auto& r = rigs[1];
            r.driveBaseDb = 21.0f;
            r.leftTrimGain  = juce::Decibels::decibelsToGain(+3.95f);
            r.rightTrimGain = juce::Decibels::decibelsToGain(+2.50f);

            // Pre-Boost: OD808 HPF 125 Hz (12dB) + Bell +5.0dB @ 1.2kHz (Q=1.3)
            r.preHpf = BiquadCoeffs::makeHPF(fs, 125.0f, 0.7071f);
            r.preBell = BiquadCoeffs::makePeak(fs, 1200.0f, 1.3f, 5.0f);
            r.hasPreLpf = false;

            // Left (4x12 V30 + SM57 Cap Edge):
            // HPF 82Hz (18dB), Bell 550Hz (-4.0dB, Q=1.4), Bell 2.4kHz (+4.0dB, Q=1.6), LPF 6.0kHz (24dB)
            r.leftCabHpf2nd = BiquadCoeffs::makeHPF(fs, 82.0f, 0.7071f);
            r.leftCabHpf1st = FirstOrderHPFCoeffs::make(fs, 82.0f);
            r.leftHpfIs18dB = true;

            r.leftBell1 = BiquadCoeffs::makePeak(fs, 550.0f, 1.4f, -4.0f);
            r.leftBell2 = BiquadCoeffs::makePeak(fs, 2400.0f, 1.6f, 4.0f);
            r.hasLeftBell3 = false;

            r.leftCabLpf1 = BiquadCoeffs::makeLPF(fs, 6000.0f, 0.7071f);
            r.leftCabLpf2 = BiquadCoeffs::makeLPF(fs, 6000.0f, 0.7071f);
            r.leftLpfIs24dB = true;

            // Right (4x12 G12T-75 + MD421 Off-Axis):
            // HPF 78Hz (18dB), Bell 115Hz (+3.5dB, Q=1.3), Bell 750Hz (-5.5dB, Q=1.5), Bell 3.6kHz (+3.5dB, Q=1.9), LPF 6.5kHz (24dB)
            r.rightCabHpf2nd = BiquadCoeffs::makeHPF(fs, 78.0f, 0.7071f);
            r.rightCabHpf1st = FirstOrderHPFCoeffs::make(fs, 78.0f);
            r.rightHpfIs18dB = true;

            r.rightBell1 = BiquadCoeffs::makePeak(fs, 115.0f, 1.3f, 3.5f);
            r.rightBell2 = BiquadCoeffs::makePeak(fs, 750.0f, 1.5f, -5.5f);
            r.rightBell3 = BiquadCoeffs::makePeak(fs, 3600.0f, 1.9f, 3.5f);
            r.hasRightBell3 = true;

            r.rightCabLpf1 = BiquadCoeffs::makeLPF(fs, 6500.0f, 0.7071f);
            r.rightCabLpf2 = BiquadCoeffs::makeLPF(fs, 6500.0f, 0.7071f);
            r.rightLpfIs24dB = true;
            r.resetStates();
        }

        // ---------------------------------------------------------------------
        // Preset 2: CLASSIC ROCK
        // ---------------------------------------------------------------------
        {
            auto& r = rigs[2];
            r.driveBaseDb = 13.0f;
            r.leftTrimGain  = juce::Decibels::decibelsToGain(+8.75f);
            r.rightTrimGain = juce::Decibels::decibelsToGain(+7.45f);

            // Pre-Shape: HPF 95 Hz (12dB) + Bell +3.5dB @ 950Hz (Q=1.1)
            r.preHpf = BiquadCoeffs::makeHPF(fs, 95.0f, 0.7071f);
            r.preBell = BiquadCoeffs::makePeak(fs, 950.0f, 1.1f, 3.5f);
            r.hasPreLpf = false;

            // Left (Greenback G12M + SM57 Bright Cap):
            // HPF 90Hz (18dB), Bell 1.1kHz (+3.5dB, Q=1.2), Bell 2.7kHz (+3.0dB, Q=1.7), LPF 6.4kHz (18dB)
            r.leftCabHpf2nd = BiquadCoeffs::makeHPF(fs, 90.0f, 0.7071f);
            r.leftCabHpf1st = FirstOrderHPFCoeffs::make(fs, 90.0f);
            r.leftHpfIs18dB = true;

            r.leftBell1 = BiquadCoeffs::makePeak(fs, 1100.0f, 1.2f, 3.5f);
            r.leftBell2 = BiquadCoeffs::makePeak(fs, 2700.0f, 1.7f, 3.0f);
            r.hasLeftBell3 = false;

            r.leftCabLpf1 = BiquadCoeffs::makeLPF(fs, 6400.0f, 0.7071f);
            r.leftCabLpf1st = FirstOrderLPFCoeffs::make(fs, 6400.0f);
            r.leftLpfIs24dB = false; // 18 dB/oct

            // Right (Marshall 1960B G12H-30 + Neumann U87 @ Cone):
            // HPF 82Hz (18dB), Bell 130Hz (+2.5dB, Q=1.3), Bell 650Hz (+2.0dB, Q=1.2), Bell 4.8kHz (+2.5dB, Q=1.6), LPF 7.2kHz (18dB)
            r.rightCabHpf2nd = BiquadCoeffs::makeHPF(fs, 82.0f, 0.7071f);
            r.rightCabHpf1st = FirstOrderHPFCoeffs::make(fs, 82.0f);
            r.rightHpfIs18dB = true;

            r.rightBell1 = BiquadCoeffs::makePeak(fs, 130.0f, 1.3f, 2.5f);
            r.rightBell2 = BiquadCoeffs::makePeak(fs, 650.0f, 1.2f, 2.0f);
            r.rightBell3 = BiquadCoeffs::makePeak(fs, 4800.0f, 1.6f, 2.5f);
            r.hasRightBell3 = true;

            r.rightCabLpf1 = BiquadCoeffs::makeLPF(fs, 7200.0f, 0.7071f);
            r.rightCabLpf1st = FirstOrderLPFCoeffs::make(fs, 7200.0f);
            r.rightLpfIs24dB = false; // 18 dB/oct
            r.resetStates();
        }

        // ---------------------------------------------------------------------
        // Preset 3: PUNK / ALT ROCK
        // ---------------------------------------------------------------------
        {
            auto& r = rigs[3];
            r.driveBaseDb = 18.0f;
            r.leftTrimGain  = juce::Decibels::decibelsToGain(+3.45f);
            r.rightTrimGain = juce::Decibels::decibelsToGain(+1.50f);

            // Pre-Shape: HPF 115 Hz (12dB) + Bell +4.5dB @ 1.1kHz (Q=1.2)
            r.preHpf = BiquadCoeffs::makeHPF(fs, 115.0f, 0.7071f);
            r.preBell = BiquadCoeffs::makePeak(fs, 1100.0f, 1.2f, 4.5f);
            r.hasPreLpf = false;

            // Left (4x12 V30 + SM57 On-Axis Cap Edge):
            // HPF 90Hz (18dB), Bell 1.6kHz (+4.0dB, Q=1.4), Bell 3.1kHz (+3.5dB, Q=1.8), LPF 6.0kHz (24dB)
            r.leftCabHpf2nd = BiquadCoeffs::makeHPF(fs, 90.0f, 0.7071f);
            r.leftCabHpf1st = FirstOrderHPFCoeffs::make(fs, 90.0f);
            r.leftHpfIs18dB = true;

            r.leftBell1 = BiquadCoeffs::makePeak(fs, 1600.0f, 1.4f, 4.0f);
            r.leftBell2 = BiquadCoeffs::makePeak(fs, 3100.0f, 1.8f, 3.5f);
            r.hasLeftBell3 = false;

            r.leftCabLpf1 = BiquadCoeffs::makeLPF(fs, 6000.0f, 0.7071f);
            r.leftCabLpf2 = BiquadCoeffs::makeLPF(fs, 6000.0f, 0.7071f);
            r.leftLpfIs24dB = true;

            // Right (Orange 4x12 V30 + Sennheiser e906 @ 45° Off-Axis):
            // HPF 85Hz (18dB), Bell 280Hz (+3.0dB, Q=1.3), Bell 1.2kHz (+2.5dB, Q=1.3), Bell 4.1kHz (-3.0dB, Q=2.5), LPF 5.3kHz (24dB)
            r.rightCabHpf2nd = BiquadCoeffs::makeHPF(fs, 85.0f, 0.7071f);
            r.rightCabHpf1st = FirstOrderHPFCoeffs::make(fs, 85.0f);
            r.rightHpfIs18dB = true;

            r.rightBell1 = BiquadCoeffs::makePeak(fs, 280.0f, 1.3f, 3.0f);
            r.rightBell2 = BiquadCoeffs::makePeak(fs, 1200.0f, 1.3f, 2.5f);
            r.rightBell3 = BiquadCoeffs::makePeak(fs, 4100.0f, 2.5f, -3.0f);
            r.hasRightBell3 = true;

            r.rightCabLpf1 = BiquadCoeffs::makeLPF(fs, 5300.0f, 0.7071f);
            r.rightCabLpf2 = BiquadCoeffs::makeLPF(fs, 5300.0f, 0.7071f);
            r.rightLpfIs24dB = true;
            r.resetStates();
        }

        // ---------------------------------------------------------------------
        // Preset 4: INDIE / GARAGE
        // ---------------------------------------------------------------------
        {
            auto& r = rigs[4];
            r.driveBaseDb = 15.0f;
            r.leftTrimGain  = juce::Decibels::decibelsToGain(+4.80f);
            r.rightTrimGain = juce::Decibels::decibelsToGain(+4.50f);

            // RAT Pre-Filter: HPF 110 Hz (12dB) + Bell +4.0dB @ 1.5kHz (Q=1.3)
            r.preHpf = BiquadCoeffs::makeHPF(fs, 110.0f, 0.7071f);
            r.preBell = BiquadCoeffs::makePeak(fs, 1500.0f, 1.3f, 4.0f);
            r.hasPreLpf = false;

            // Left (Open-Back 2x12 Celestion Alnico Blue + SM57):
            // HPF 105Hz (12dB), Bell 800Hz (+3.5dB, Q=1.3), Bell 3.7kHz (+4.5dB, Q=1.6), LPF 6.8kHz (18dB)
            r.leftCabHpf2nd = BiquadCoeffs::makeHPF(fs, 105.0f, 0.7071f);
            r.leftHpfIs18dB = false; // 12 dB/oct open back roll-off

            r.leftBell1 = BiquadCoeffs::makePeak(fs, 800.0f, 1.3f, 3.5f);
            r.leftBell2 = BiquadCoeffs::makePeak(fs, 3700.0f, 1.6f, 4.5f);
            r.hasLeftBell3 = false;

            r.leftCabLpf1 = BiquadCoeffs::makeLPF(fs, 6800.0f, 0.7071f);
            r.leftCabLpf1st = FirstOrderLPFCoeffs::make(fs, 6800.0f);
            r.leftLpfIs24dB = false; // 18 dB/oct

            // Right (Semi-open 2x12 Greenback + Ribbon Beyerdynamic M160 @ Cone):
            // HPF 95Hz (18dB), Bell 450Hz (+3.5dB, Q=1.4), Bell 1.9kHz (+2.0dB, Q=1.5), LPF 4.8kHz (24dB)
            r.rightCabHpf2nd = BiquadCoeffs::makeHPF(fs, 95.0f, 0.7071f);
            r.rightCabHpf1st = FirstOrderHPFCoeffs::make(fs, 95.0f);
            r.rightHpfIs18dB = true;

            r.rightBell1 = BiquadCoeffs::makePeak(fs, 450.0f, 1.4f, 3.5f);
            r.rightBell2 = BiquadCoeffs::makePeak(fs, 1900.0f, 1.5f, 2.0f);
            r.hasRightBell3 = false;

            r.rightCabLpf1 = BiquadCoeffs::makeLPF(fs, 4800.0f, 0.7071f);
            r.rightCabLpf2 = BiquadCoeffs::makeLPF(fs, 4800.0f, 0.7071f);
            r.rightLpfIs24dB = true;
            r.resetStates();
        }

        // ---------------------------------------------------------------------
        // Preset 5: DOOM / STONER
        // ---------------------------------------------------------------------
        {
            auto& r = rigs[5];
            r.driveBaseDb = 26.0f;
            r.leftTrimGain  = juce::Decibels::decibelsToGain(+0.65f);
            r.rightTrimGain = juce::Decibels::decibelsToGain(-1.20f);

            // Fuzz Pre-Shape: HPF 68 Hz (12dB) + Bell +5.0dB @ 700Hz (Q=1.1)
            r.preHpf = BiquadCoeffs::makeHPF(fs, 68.0f, 0.7071f);
            r.preBell = BiquadCoeffs::makePeak(fs, 700.0f, 1.1f, 5.0f);
            r.hasPreLpf = false;

            // Left (4x12 Celestion G12K-100 + Sennheiser MD421 @ Cap Edge):
            // HPF 75Hz (18dB), Bell 1.35kHz (+4.0dB, Q=1.4), Bell 2.8kHz (+3.0dB, Q=1.6), LPF 5.6kHz (24dB)
            r.leftCabHpf2nd = BiquadCoeffs::makeHPF(fs, 75.0f, 0.7071f);
            r.leftCabHpf1st = FirstOrderHPFCoeffs::make(fs, 75.0f);
            r.leftHpfIs18dB = true;

            r.leftBell1 = BiquadCoeffs::makePeak(fs, 1350.0f, 1.4f, 4.0f);
            r.leftBell2 = BiquadCoeffs::makePeak(fs, 2800.0f, 1.6f, 3.0f);
            r.hasLeftBell3 = false;

            r.leftCabLpf1 = BiquadCoeffs::makeLPF(fs, 5600.0f, 0.7071f);
            r.leftCabLpf2 = BiquadCoeffs::makeLPF(fs, 5600.0f, 0.7071f);
            r.leftLpfIs24dB = true;

            // Right (4x12 Swamp Thang + R-121 + SM7B @ Deep Cone):
            // HPF 72Hz (18dB), Bell 110Hz (+4.5dB, Q=1.2), Bell 320Hz (+2.5dB, Q=1.3), LPF 4.4kHz (24dB)
            r.rightCabHpf2nd = BiquadCoeffs::makeHPF(fs, 72.0f, 0.7071f);
            r.rightCabHpf1st = FirstOrderHPFCoeffs::make(fs, 72.0f);
            r.rightHpfIs18dB = true;

            r.rightBell1 = BiquadCoeffs::makePeak(fs, 110.0f, 1.2f, 4.5f);
            r.rightBell2 = BiquadCoeffs::makePeak(fs, 320.0f, 1.3f, 2.5f);
            r.hasRightBell3 = false;

            r.rightCabLpf1 = BiquadCoeffs::makeLPF(fs, 4400.0f, 0.7071f);
            r.rightCabLpf2 = BiquadCoeffs::makeLPF(fs, 4400.0f, 0.7071f);
            r.rightLpfIs24dB = true;
            r.resetStates();
        }
    }

    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;

    int trackMode = 0; // 0 = Left (90% L), 1 = Right (90% R), 2 = Single Track (Stereo Doubler)
    int activePresetIndex = 0;
    int previousPresetIndex = 0;
    int targetPresetIndex = 0;
    float drivePercent = 50.0f;
    float widthPercent = 100.0f;

    AutoDoubler autoDoubler;
    juce::dsp::Oversampling<float> oversampler;
    MultiStageTubePreamp tubePreamp;
    PowerAmpSagTransformer powerAmpSag;
    PhysicalSpeakerResonance speakerRes;
    CabinetAirEngine cabinetAir;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> crossfadeGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> ampSimSmoothed;
    juce::AudioBuffer<float> fadeBuffer;
    juce::AudioBuffer<float> dryBypassBuffer;

    std::array<RigFilterbank, 6> rigs;

    // Hardcoded Safety Band-Limit: HPF 75 Hz (18 dB/oct) & LPF 11.5 kHz (12 dB/oct)
    BiquadCoeffs safetyHpf2nd;
    FirstOrderHPFCoeffs safetyHpf1st;
    BiquadCoeffs safetyLpf2nd;

    FilterState safetyHpf2ndL, safetyHpf2ndR;
    FirstOrderState safetyHpf1stL, safetyHpf1stR;
    FilterState safetyLpf2ndL, safetyLpf2ndR;
};

} // namespace GuitarFixDSP
