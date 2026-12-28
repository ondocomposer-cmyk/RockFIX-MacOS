#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <algorithm>

namespace MasterFixDSP
{

/**
 * FoundationBiquad:
 * Direct Form II transposed biquad structure (real-time safe, zero heap allocation).
 */
struct FoundationBiquad
{
    float b0 { 1.0f }, b1 { 0.0f }, b2 { 0.0f };
    float a1 { 0.0f }, a2 { 0.0f };
    float z1 { 0.0f }, z2 { 0.0f };

    void reset() noexcept
    {
        z1 = 0.0f;
        z2 = 0.0f;
    }

    inline float process(float in) noexcept
    {
        float out = b0 * in + z1;
        z1 = b1 * in - a1 * out + z2;
        z2 = b2 * in - a2 * out;
        return out;
    }

    void setupHighPass(float cutoffHz, float q, float sampleRate) noexcept
    {
        if (sampleRate <= 0.0f) sampleRate = 44100.0f;
        cutoffHz = std::clamp(cutoffHz, 10.0f, sampleRate * 0.45f);
        q = std::max(0.1f, q);

        const float w0 = 2.0f * 3.14159265358979323846f * (cutoffHz / sampleRate);
        const float cosW = std::cos(w0);
        const float sinW = std::sin(w0);
        const float alpha = sinW / (2.0f * q);

        const float a0 = 1.0f + alpha;
        b0 = ((1.0f + cosW) * 0.5f) / a0;
        b1 = (-(1.0f + cosW)) / a0;
        b2 = ((1.0f + cosW) * 0.5f) / a0;
        a1 = (-2.0f * cosW) / a0;
        a2 = (1.0f - alpha) / a0;
    }

    void setupLowPass(float cutoffHz, float q, float sampleRate) noexcept
    {
        if (sampleRate <= 0.0f) sampleRate = 44100.0f;
        cutoffHz = std::clamp(cutoffHz, 20.0f, sampleRate * 0.45f);
        q = std::max(0.1f, q);

        const float w0 = 2.0f * 3.14159265358979323846f * (cutoffHz / sampleRate);
        const float cosW = std::cos(w0);
        const float sinW = std::sin(w0);
        const float alpha = sinW / (2.0f * q);

        const float a0 = 1.0f + alpha;
        b0 = ((1.0f - cosW) * 0.5f) / a0;
        b1 = (1.0f - cosW) / a0;
        b2 = ((1.0f - cosW) * 0.5f) / a0;
        a1 = (-2.0f * cosW) / a0;
        a2 = (1.0f - alpha) / a0;
    }

    void setupPeaking(float centerHz, float q, float gainDb, float sampleRate) noexcept
    {
        if (sampleRate <= 0.0f) sampleRate = 44100.0f;
        centerHz = std::clamp(centerHz, 20.0f, sampleRate * 0.45f);
        q = std::max(0.1f, q);

        if (std::abs(gainDb) < 0.01f)
        {
            b0 = 1.0f; b1 = 0.0f; b2 = 0.0f;
            a1 = 0.0f; a2 = 0.0f;
            return;
        }

        const float A = std::pow(10.0f, gainDb / 40.0f);
        const float w0 = 2.0f * 3.14159265358979323846f * (centerHz / sampleRate);
        const float sinW = std::sin(w0);
        const float cosW = std::cos(w0);
        const float alpha = sinW / (2.0f * q);

        const float a0 = 1.0f + alpha / A;
        b0 = (1.0f + alpha * A) / a0;
        b1 = (-2.0f * cosW) / a0;
        b2 = (1.0f - alpha * A) / a0;
        a1 = (-2.0f * cosW) / a0;
        a2 = (1.0f - alpha / A) / a0;
    }

    void setupHighShelf(float cutoffHz, float gainDb, float sampleRate) noexcept
    {
        if (sampleRate <= 0.0f) sampleRate = 44100.0f;
        cutoffHz = std::clamp(cutoffHz, 20.0f, sampleRate * 0.45f);

        if (std::abs(gainDb) < 0.01f)
        {
            b0 = 1.0f; b1 = 0.0f; b2 = 0.0f;
            a1 = 0.0f; a2 = 0.0f;
            return;
        }

        const float A = std::pow(10.0f, gainDb / 40.0f);
        const float w0 = 2.0f * 3.14159265358979323846f * (cutoffHz / sampleRate);
        const float sinW = std::sin(w0);
        const float cosW = std::cos(w0);
        const float alpha = sinW * 0.70710678f;
        const float sqrtA2Alpha = 2.0f * std::sqrt(A) * alpha;

        const float a0 = (A + 1.0f) - (A - 1.0f) * cosW + sqrtA2Alpha;
        b0 = (A * ((A + 1.0f) + (A - 1.0f) * cosW + sqrtA2Alpha)) / a0;
        b1 = (-2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosW)) / a0;
        b2 = (A * ((A + 1.0f) + (A - 1.0f) * cosW - sqrtA2Alpha)) / a0;
        a1 = (2.0f * ((A - 1.0f) - (A + 1.0f) * cosW)) / a0;
        a2 = ((A + 1.0f) - (A - 1.0f) * cosW - sqrtA2Alpha) / a0;
    }
};

/**
 * FoundationFirstOrderHPF:
 * 1st-order bilinear High Pass filter.
 */
struct FoundationFirstOrderHPF
{
    float b0 { 1.0f }, b1 { -1.0f }, a1 { 0.0f };
    float z1 { 0.0f };
    bool bypassed { false };

    void reset() noexcept { z1 = 0.0f; }

    inline float process(float in) noexcept
    {
        if (bypassed) return in;
        float out = b0 * in + z1;
        z1 = b1 * in - a1 * out;
        return out;
    }

    void setup(float cutoffHz, float sampleRate) noexcept
    {
        if (sampleRate <= 0.0f) sampleRate = 44100.0f;
        cutoffHz = std::clamp(cutoffHz, 10.0f, sampleRate * 0.45f);
        const float wa = 2.0f * sampleRate * std::tan(3.14159265358979323846f * cutoffHz / sampleRate);
        const float denom = 2.0f * sampleRate + wa;
        b0 = (2.0f * sampleRate) / denom;
        b1 = -b0;
        a1 = (wa - 2.0f * sampleRate) / denom;
        bypassed = false;
    }
};

/**
 * MasterBusFoundationDSP:
 * 
 * Hardware-grade processing chain inserted directly after Master Output Gain:
 * 1. Master Low Cut (Infrasonic HPF): 25-31 Hz (18 dB/oct or 12 dB/oct Butterworth)
 * 2. Master High Cut (LPF): 16.2-19.5 kHz (12 dB/oct)
 * 3. Bass Mono-Maker (Side HPF): 95-128 Hz (12 dB/oct)
 * 4. Mid/Side Tonal Shaping: Clean Mud (280-320 Hz) + Punch/Warmth + Side Presence/Stereo Air
 */
class MasterBusFoundationDSP
{
public:
    MasterBusFoundationDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/) noexcept
    {
        sr = (sampleRate > 8000.0) ? (float)sampleRate : 44100.0f;
        reset();
        updateFilters();
    }

    void reset() noexcept
    {
        masterHpf1stL.reset();
        masterHpf1stR.reset();
        masterHpf2ndL.reset();
        masterHpf2ndR.reset();

        masterLpfL.reset();
        masterLpfR.reset();

        sideMonoHpf.reset();

        midMudFilter.reset();
        midPunchFilter.reset();
        midToneFilter.reset();

        sideToneFilter.reset();
        sideAirShelf.reset();
    }

    void setParameters(int profileIndex, float cleanMudDb, float stereoAirDb) noexcept
    {
        profileIndex = std::clamp(profileIndex, 0, 2);
        cleanMudDb = std::clamp(cleanMudDb, 0.0f, 3.0f);
        stereoAirDb = std::clamp(stereoAirDb, 0.0f, 3.0f);

        if (profileIndex != currentProfile ||
            std::abs(cleanMudDb - currentCleanMud) > 0.02f ||
            std::abs(stereoAirDb - currentStereoAir) > 0.02f)
        {
            currentProfile = profileIndex;
            currentCleanMud = cleanMudDb;
            currentStereoAir = stereoAirDb;
            updateFilters();
        }
    }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        if (numSamples <= 0 || numChannels <= 0) return;

        float* lData = buffer.getWritePointer(0);
        float* rData = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        for (int i = 0; i < numSamples; ++i)
        {
            float l = lData[i];
            float r = (rData != nullptr) ? rData[i] : l;

            // 1. Master Low Cut (Infrasonic HPF on L & R)
            l = masterHpf1stL.process(l);
            l = masterHpf2ndL.process(l);

            r = masterHpf1stR.process(r);
            r = masterHpf2ndR.process(r);

            // 2. Master High Cut (Ultra-high LPF on L & R)
            l = masterLpfL.process(l);
            r = masterLpfR.process(r);

            if (rData != nullptr)
            {
                // 3. Mid / Side Encoding
                float mid = 0.5f * (l + r);
                float side = 0.5f * (l - r);

                // 4. Bass Mono-Maker (High-pass side channel)
                side = sideMonoHpf.process(side);

                // 5. Mid Channel Tonal Sculpting (Mud reduction + Punch/Warmth)
                mid = midMudFilter.process(mid);
                mid = midPunchFilter.process(mid);
                mid = midToneFilter.process(mid);

                // 6. Side Channel Air & Presence
                side = sideToneFilter.process(side);
                side = sideAirShelf.process(side);

                // 7. Reconstruction to Left & Right
                lData[i] = mid + side;
                rData[i] = mid - side;
            }
            else
            {
                // Mono track fallback
                l = midMudFilter.process(l);
                l = midPunchFilter.process(l);
                l = midToneFilter.process(l);
                lData[i] = l;
            }
        }
    }

private:
    float sr { 44100.0f };

    int currentProfile { 1 };      // 0 = Modern Metal, 1 = Hard/Radio Rock (Default), 2 = Vintage
    float currentCleanMud { 0.0f }; // 0.0 to 3.0 dB cut depth
    float currentStereoAir { 0.0f };// 0.0 to 3.0 dB boost

    // Infrasonic HPF filters
    FoundationFirstOrderHPF masterHpf1stL;
    FoundationFirstOrderHPF masterHpf1stR;
    FoundationBiquad masterHpf2ndL;
    FoundationBiquad masterHpf2ndR;

    // Ultra-high LPF filters
    FoundationBiquad masterLpfL;
    FoundationBiquad masterLpfR;

    // Mono-maker Side HPF
    FoundationBiquad sideMonoHpf;

    // Mid channel filters
    FoundationBiquad midMudFilter;
    FoundationBiquad midPunchFilter;
    FoundationBiquad midToneFilter;

    // Side channel filters
    FoundationBiquad sideToneFilter;
    FoundationBiquad sideAirShelf;

    void updateFilters() noexcept
    {
        switch (currentProfile)
        {
            case 0: // MODERN METAL / CORE (Drop A / Drop C)
            {
                // Master HPF: 25 Hz (18 dB/oct: 1st order + 2nd order Q=1.0)
                masterHpf1stL.setup(25.0f, sr);
                masterHpf1stR.setup(25.0f, sr);
                masterHpf2ndL.setupHighPass(25.0f, 1.0f, sr);
                masterHpf2ndR.setupHighPass(25.0f, 1.0f, sr);

                // Mono-Maker: 95 Hz (12 dB/oct Butterworth)
                sideMonoHpf.setupHighPass(95.0f, 0.7071f, sr);

                // Master LPF: 18.5 kHz (12 dB/oct Butterworth)
                masterLpfL.setupLowPass(18500.0f, 0.7071f, sr);
                masterLpfR.setupLowPass(18500.0f, 0.7071f, sr);

                // Mid Mud Cut: 320 Hz, Q = 1.6, base cut -2.0 dB - cleanMud
                const float totalMudCut = -2.0f - currentCleanMud;
                midMudFilter.setupPeaking(320.0f, 1.6f, totalMudCut, sr);
                midPunchFilter.setupPeaking(60.0f, 1.0f, 0.0f, sr); // Flat
                midToneFilter.setupPeaking(1000.0f, 1.0f, 0.0f, sr); // Flat

                // Side Contour & Air: High Shelf 12 kHz (+1.5 dB base + stereoAir)
                sideToneFilter.setupPeaking(2500.0f, 1.0f, 0.0f, sr); // Flat
                sideAirShelf.setupHighShelf(12000.0f, 1.5f + currentStereoAir, sr);
                break;
            }

            case 1: // HARD / RADIO ROCK (Standard E / Drop D - Default)
            {
                // Master HPF: 28 Hz (18 dB/oct: 1st order + 2nd order Q=1.0)
                masterHpf1stL.setup(28.0f, sr);
                masterHpf1stR.setup(28.0f, sr);
                masterHpf2ndL.setupHighPass(28.0f, 1.0f, sr);
                masterHpf2ndR.setupHighPass(28.0f, 1.0f, sr);

                // Mono-Maker: 110 Hz (12 dB/oct Butterworth)
                sideMonoHpf.setupHighPass(110.0f, 0.7071f, sr);

                // Master LPF: 19.5 kHz (12 dB/oct Butterworth)
                masterLpfL.setupLowPass(19500.0f, 0.7071f, sr);
                masterLpfR.setupLowPass(19500.0f, 0.7071f, sr);

                // Mid Mud Cut: 280 Hz, Q = 1.4, base cut -1.5 dB - cleanMud
                const float totalMudCut = -1.5f - currentCleanMud;
                midMudFilter.setupPeaking(280.0f, 1.4f, totalMudCut, sr);

                // Mid Punch Boost: 65 Hz, Q = 1.2, +1.0 dB
                midPunchFilter.setupPeaking(65.0f, 1.2f, 1.0f, sr);
                midToneFilter.setupPeaking(1000.0f, 1.0f, 0.0f, sr); // Flat

                // Side Presence: 2.5 kHz, Q = 1.0, +1.0 dB
                sideToneFilter.setupPeaking(2500.0f, 1.0f, 1.0f, sr);

                // Side Air Shelf: 10.5 kHz, 0.0 dB base + stereoAir
                sideAirShelf.setupHighShelf(10500.0f, currentStereoAir, sr);
                break;
            }

            case 2: // VINTAGE / INDIE / STONER (Warm 70s / Vinyl)
            {
                // Master HPF: 31 Hz (12 dB/oct smooth vintage Butterworth)
                masterHpf1stL.bypassed = true;
                masterHpf1stR.bypassed = true;
                masterHpf2ndL.setupHighPass(31.0f, 0.7071f, sr);
                masterHpf2ndR.setupHighPass(31.0f, 0.7071f, sr);

                // Mono-Maker: 128 Hz (12 dB/oct Butterworth for vintage vinyl standard)
                sideMonoHpf.setupHighPass(128.0f, 0.7071f, sr);

                // Master LPF: 16.2 kHz (12 dB/oct analog tape roll-off)
                masterLpfL.setupLowPass(16200.0f, 0.7071f, sr);
                masterLpfR.setupLowPass(16200.0f, 0.7071f, sr);

                // Mid Mud Cut: 300 Hz, Q = 1.4, base cut -1.0 dB - cleanMud
                const float totalMudCut = -1.0f - currentCleanMud;
                midMudFilter.setupPeaking(300.0f, 1.4f, totalMudCut, sr);

                // Mid Warm Boost: 120 Hz, Q = 1.2, +1.5 dB
                midPunchFilter.setupPeaking(120.0f, 1.2f, 1.5f, sr);

                // Mid Softening Dip: 3.8 kHz, Q = 1.0, -1.5 dB (tames vintage fuzz/cab bite)
                midToneFilter.setupPeaking(3800.0f, 1.0f, -1.5f, sr);

                // Side Contour: Flat
                sideToneFilter.setupPeaking(2500.0f, 1.0f, 0.0f, sr);

                // Side Air Shelf: 10.0 kHz, 0.0 dB base + stereoAir
                sideAirShelf.setupHighShelf(10000.0f, currentStereoAir, sr);
                break;
            }
        }
    }
};

} // namespace MasterFixDSP
