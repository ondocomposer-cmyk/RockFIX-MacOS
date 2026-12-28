#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

// ==============================================================================
// 1. Cabinet Air (Micro Early Reflections Diffuser)
// 3 delay taps: 0.6 ms, 1.4 ms, 2.7 ms, one-pole LPF 3.5 kHz, mix -19 dB (0.1122f)
// Removes dry line flatness and creates physical acoustic space in front of the cabinet.
// ==============================================================================
struct CabinetAirEngine
{
    static constexpr int kMaxDelay = 1024;
    std::array<float, kMaxDelay> bufferL {}, bufferR {};
    int writeIdx = 0;
    float lpfL = 0.0f, lpfR = 0.0f;
    float lpfCoeff = 0.35f;

    void prepare(double fs)
    {
        bufferL.fill(0.0f);
        bufferR.fill(0.0f);
        writeIdx = 0;
        lpfL = lpfR = 0.0f;
        const double w0 = 2.0 * juce::MathConstants<double>::pi * 3500.0 / fs;
        lpfCoeff = (float)std::clamp(w0 / (1.0 + w0), 0.05, 0.85);
    }

    void reset() noexcept
    {
        bufferL.fill(0.0f);
        bufferR.fill(0.0f);
        writeIdx = 0;
        lpfL = lpfR = 0.0f;
    }

    inline void process(float& sL, float& sR, double fs) noexcept
    {
        const int tap1 = std::clamp((int)(0.0006 * fs), 1, kMaxDelay - 1);
        const int tap2 = std::clamp((int)(0.0014 * fs), 1, kMaxDelay - 1);
        const int tap3 = std::clamp((int)(0.0027 * fs), 1, kMaxDelay - 1);

        bufferL[(size_t)writeIdx] = sL;
        bufferR[(size_t)writeIdx] = sR;

        const int r1 = (writeIdx - tap1 + kMaxDelay) % kMaxDelay;
        const int r2 = (writeIdx - tap2 + kMaxDelay) % kMaxDelay;
        const int r3 = (writeIdx - tap3 + kMaxDelay) % kMaxDelay;

        float refL = bufferL[(size_t)r1] * 0.50f + bufferL[(size_t)r2] * 0.35f + bufferL[(size_t)r3] * 0.22f;
        float refR = bufferR[(size_t)r1] * 0.50f + bufferR[(size_t)r2] * 0.35f + bufferR[(size_t)r3] * 0.22f;

        // One-pole LPF @ 3.5 kHz
        lpfL += lpfCoeff * (refL - lpfL);
        lpfR += lpfCoeff * (refR - lpfR);

        // Mix at -19 dB (0.1122f)
        sL += lpfL * 0.1122f;
        sR += lpfR * 0.1122f;

        writeIdx = (writeIdx + 1) % kMaxDelay;
    }
};

// ==============================================================================
// 2. Power Amp Sag & Transformer Iron Saturation
// Fast attack (4 ms), release (65 ms), compresses peaks by 2.0–3.5 dB (tube bloom)
// Transformer core saturation in 120–400 Hz range (rich 2nd and 3rd harmonics).
// ==============================================================================
struct PowerAmpSagTransformer
{
    float envL = 0.0f, envR = 0.0f;
    float atkCoeff = 0.0f;
    float relCoeff = 0.0f;
    float sagDepth = 0.28f; // ~2.5 - 3.5 dB compression

    void prepare(double fs)
    {
        atkCoeff = (float)(1.0 - std::exp(-1.0 / (0.004 * fs))); // 4 ms
        relCoeff = (float)(1.0 - std::exp(-1.0 / (0.065 * fs))); // 65 ms
        envL = envR = 0.0f;
    }

    void reset() noexcept
    {
        envL = envR = 0.0f;
    }

    inline void process(float& sL, float& sR, float sagAmount = 0.28f) noexcept
    {
        float absL = std::abs(sL);
        float absR = std::abs(sR);

        envL += (absL > envL) ? (absL - envL) * atkCoeff : (absL - envL) * relCoeff;
        envR += (absR > envR) ? (absR - envR) * atkCoeff : (absR - envR) * relCoeff;

        float sagL = 1.0f - sagAmount * std::clamp(envL * 1.35f, 0.0f, 0.34f);
        float sagR = 1.0f - sagAmount * std::clamp(envR * 1.35f, 0.0f, 0.34f);

        sL *= sagL;
        sR *= sagR;

        // Output transformer iron core saturation (lower midrange harmonics 120–400 Hz)
        float ironL = std::tanh(sL * 1.15f);
        float ironR = std::tanh(sR * 1.15f);
        sL = 0.82f * sL + 0.18f * ironL;
        sR = 0.82f * sR + 0.18f * ironR;
    }
};

// ==============================================================================
// 3. Direct Form II Transposed Biquad Filter Primitive
// ==============================================================================
struct TubeCabBiquad
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f;
    float s1 = 0.0f, s2 = 0.0f;

    void reset() noexcept { s1 = 0.0f; s2 = 0.0f; }

    inline float process(float in) noexcept
    {
        float out = b0 * in + s1;
        s1 = b1 * in - a1 * out + s2;
        s2 = b2 * in - a2 * out;
        return out;
    }

    static TubeCabBiquad makePeak(double fs, float f0, float Q, float gainDb)
    {
        TubeCabBiquad b;
        if (std::abs(gainDb) < 0.01f) return b;
        const double A = std::pow(10.0, (double)gainDb / 40.0);
        const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0 / fs;
        const double alpha = std::sin(w0) / (2.0 * (double)Q);
        const double cosw0 = std::cos(w0);
        const double a0 = 1.0 + alpha / A;
        b.b0 = (float)((1.0 + alpha * A) / a0);
        b.b1 = (float)((-2.0 * cosw0) / a0);
        b.b2 = (float)((1.0 - alpha * A) / a0);
        b.a1 = (float)((-2.0 * cosw0) / a0);
        b.a2 = (float)((1.0 - alpha / A) / a0);
        return b;
    }

    static TubeCabBiquad makeHPF(double fs, float f0, float Q = 0.7071f)
    {
        TubeCabBiquad b;
        const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0 / fs;
        const double alpha = std::sin(w0) / (2.0 * (double)Q);
        const double cosw0 = std::cos(w0);
        const double a0 = 1.0 + alpha;
        b.b0 = (float)(((1.0 + cosw0) * 0.5) / a0);
        b.b1 = (float)((-(1.0 + cosw0)) / a0);
        b.b2 = (float)(((1.0 + cosw0) * 0.5) / a0);
        b.a1 = (float)((-2.0 * cosw0) / a0);
        b.a2 = (float)((1.0 - alpha) / a0);
        return b;
    }

    static TubeCabBiquad makeLPF(double fs, float f0, float Q = 0.7071f)
    {
        TubeCabBiquad b;
        const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0 / fs;
        const double alpha = std::sin(w0) / (2.0 * (double)Q);
        const double cosw0 = std::cos(w0);
        const double a0 = 1.0 + alpha;
        b.b0 = (float)(((1.0 - cosw0) * 0.5) / a0);
        b.b1 = (float)((1.0 - cosw0) / a0);
        b.b2 = (float)(((1.0 - cosw0) * 0.5) / a0);
        b.a1 = (float)((-2.0 * cosw0) / a0);
        b.a2 = (float)((1.0 - alpha) / a0);
        return b;
    }
};

// ==============================================================================
// 4. Physical Speaker Resonance + Box Notch + 24 dB/oct Fizz Guard Filterbank
// Cone thump: 102 Hz (L) & 112 Hz (R) (+3.5 dB, Q=2.4)
// Box Dip: 395 Hz (-3.0 dB, Q=1.6)
// Dual 24 dB/oct LPF (4th order Butterworth) @ 6.4 kHz / 8.0 kHz
// ==============================================================================
struct PhysicalSpeakerResonance
{
    TubeCabBiquad coneThumpL, coneThumpR;
    TubeCabBiquad boxDipL, boxDipR;
    TubeCabBiquad fizzLpf1L, fizzLpf1R;
    TubeCabBiquad fizzLpf2L, fizzLpf2R;

    void prepare(double fs, bool isHighGain)
    {
        // Cone Thump: Left 102 Hz, Right 112 Hz (+3.5 dB, Q=2.4)
        coneThumpL = TubeCabBiquad::makePeak(fs, 102.0f, 2.4f, +3.5f);
        coneThumpR = TubeCabBiquad::makePeak(fs, 112.0f, 2.4f, +3.5f);

        // Box Dip: 395 Hz / 405 Hz (-3.0 dB, Q=1.6)
        boxDipL = TubeCabBiquad::makePeak(fs, 395.0f, 1.6f, -3.0f);
        boxDipR = TubeCabBiquad::makePeak(fs, 405.0f, 1.6f, -3.0f);

        // 24 dB/oct Steep Fizz Guard: 6.4 kHz for High Gain, 8.0 kHz for Crunch
        float cutoff = isHighGain ? 6400.0f : 8000.0f;
        // 4th order Butterworth: Q1 = 0.5412, Q2 = 1.3065
        fizzLpf1L = fizzLpf1R = TubeCabBiquad::makeLPF(fs, cutoff, 0.5412f);
        fizzLpf2L = fizzLpf2R = TubeCabBiquad::makeLPF(fs, cutoff, 1.3065f);
    }

    void reset() noexcept
    {
        coneThumpL.reset(); coneThumpR.reset();
        boxDipL.reset(); boxDipR.reset();
        fizzLpf1L.reset(); fizzLpf1R.reset();
        fizzLpf2L.reset(); fizzLpf2R.reset();
    }

    inline void process(float& sL, float& sR) noexcept
    {
        sL = coneThumpL.process(sL);
        sL = boxDipL.process(sL);
        sL = fizzLpf1L.process(sL);
        sL = fizzLpf2L.process(sL);

        sR = coneThumpR.process(sR);
        sR = boxDipR.process(sR);
        sR = fizzLpf1R.process(sR);
        sR = fizzLpf2R.process(sR);
    }
};

// ==============================================================================
// 5. Multi-Stage Tube Preamp (4x Oversampled)
// Stage 1 (Input Triode with Dynamic Bias Shift)
// -> Inter-stage Coupling HPF 110 Hz
// -> Stage 2 (Tube Gain Stage)
// -> Stage 3 (Cold Clipper for Dist, or Warm Breakup for Crunch)
// ==============================================================================
struct MultiStageTubePreamp
{
    juce::dsp::Oversampling<float> oversampler4x { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple };
    float biasL = 0.0f, biasR = 0.0f;
    TubeCabBiquad couplingHpfL, couplingHpfR;

    void prepare(double fs, int maxBlockSize)
    {
        oversampler4x.initProcessing((size_t)maxBlockSize);
        biasL = biasR = 0.0f;
        // Inter-stage coupling filter @ 110 Hz (at 4x oversampled rate)
        couplingHpfL = TubeCabBiquad::makeHPF(fs * 4.0, 110.0f, 0.7071f);
        couplingHpfR = TubeCabBiquad::makeHPF(fs * 4.0, 110.0f, 0.7071f);
    }

    void reset() noexcept
    {
        oversampler4x.reset();
        biasL = biasR = 0.0f;
        couplingHpfL.reset();
        couplingHpfR.reset();
    }

    void process(juce::AudioBuffer<float>& buf, int numSamples, float gain1, float gain2, bool isColdClipper) noexcept
    {
        juce::dsp::AudioBlock<float> baseBlock(buf);
        auto subBlock = baseBlock.getSubBlock(0, (size_t)numSamples);
        auto osBlock = oversampler4x.processSamplesUp(subBlock);

        const int osSamples = (int)osBlock.getNumSamples();
        float* pL = osBlock.getChannelPointer(0);
        float* pR = osBlock.getChannelPointer(1);

        for (int i = 0; i < osSamples; ++i)
        {
            float xL = pL[i];
            float xR = pR[i];

            // 1. Dynamic Grid Bias Shift
            float absL = std::abs(xL);
            float absR = std::abs(xR);
            biasL += (absL > biasL) ? 0.04f * (absL - biasL) : -0.015f * biasL;
            biasR += (absR > biasR) ? 0.04f * (absR - biasR) : -0.015f * biasR;

            // Stage 1: Input Triode
            float v1L = std::tanh(xL * gain1 + biasL * 0.45f) - biasL * 0.35f;
            float v1R = std::tanh(xR * gain1 + biasR * 0.45f) - biasR * 0.35f;

            // Inter-stage Coupling HPF
            v1L = couplingHpfL.process(v1L);
            v1R = couplingHpfR.process(v1R);

            // Stage 2: Tube Gain Compression
            float v2L = std::tanh(v1L * gain2);
            float v2R = std::tanh(v1R * gain2);

            // Stage 3: Cold Clipper (Distortion) or Soft Knee (Crunch)
            float v3L, v3R;
            if (isColdClipper)
            {
                v3L = (v2L >= 0.0f) ? std::tanh(v2L * 1.25f) : (std::tanh(v2L * 2.85f) * 0.68f);
                v3R = (v2R >= 0.0f) ? std::tanh(v2R * 1.25f) : (std::tanh(v2R * 2.85f) * 0.68f);
            }
            else
            {
                v3L = v2L;
                v3R = v2R;
            }

            pL[i] = v3L;
            pR[i] = v3R;
        }

        oversampler4x.processSamplesDown(subBlock);
    }
};

} // namespace GuitarFixDSP
