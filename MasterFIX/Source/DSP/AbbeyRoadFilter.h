#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <algorithm>

namespace MasterFixDSP
{

/**
 * Standard Transposed Direct Form II Biquad Filter (Real-Time Safe, Zero Heap Allocation)
 */
struct Biquad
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

        const float w0 = 2.0f * 3.14159265f * (cutoffHz / sampleRate);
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

        const float w0 = 2.0f * 3.14159265f * (cutoffHz / sampleRate);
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
};

/**
 * 1st-Order High Pass Filter
 * H(s) = s / (s + w0)
 */
struct FirstOrderHPF
{
    float b0 { 1.0f }, b1 { -1.0f }, a1 { 0.0f };
    float z1 { 0.0f };

    void reset() noexcept { z1 = 0.0f; }

    inline float process(float in) noexcept
    {
        float out = b0 * in + z1;
        z1 = b1 * in - a1 * out;
        return out;
    }

    void setup(float cutoffHz, float sampleRate) noexcept
    {
        if (sampleRate <= 0.0f) sampleRate = 44100.0f;
        cutoffHz = std::clamp(cutoffHz, 10.0f, sampleRate * 0.45f);

        // Bilinear transform: w = 2*pi*fc / fs
        const float wa = 2.0f * sampleRate * std::tan(3.14159265f * cutoffHz / sampleRate);
        const float denom = 2.0f * sampleRate + wa;
        b0 = (2.0f * sampleRate) / denom;
        b1 = -b0;
        a1 = (wa - 2.0f * sampleRate) / denom;
    }
};

/**
 * AbbeyRoadFilter:
 * Hardware-grade band-pass conditioning and Side-channel low-cut according to the
 * legendary Abbey Road Reverb Trick:
 *  1. High-Pass Filter: 180 Hz, 18 dB/oct (3rd-order Butterworth: 1st order + 2nd order Q=1.0)
 *  2. Low-Pass Filter:  3.2 kHz, 12 dB/oct (2nd-order Butterworth, Q=0.7071)
 *  3. Side HPF (Mono Lows): 150 Hz 12 dB/oct on Side channel (mono below 150 Hz)
 */
class AbbeyRoadFilter
{
public:
    AbbeyRoadFilter() = default;

    void prepare(double sampleRate) noexcept
    {
        sr = (sampleRate > 8000.0) ? (float)sampleRate : 44100.0f;

        // 180 Hz 18 dB/oct Butterworth HPF (Left & Right)
        hpf1stL.setup(180.0f, sr);
        hpf1stR.setup(180.0f, sr);
        hpf2ndL.setupHighPass(180.0f, 1.0f, sr); // Q=1.0 for 3rd-order Butterworth pair
        hpf2ndR.setupHighPass(180.0f, 1.0f, sr);

        // 3.2 kHz 12 dB/oct Butterworth LPF (Left & Right) - Classic Abbey Road Reverb Trick
        lpfL.setupLowPass(3200.0f, 0.7071f, sr);
        lpfR.setupLowPass(3200.0f, 0.7071f, sr);

        // Side HPF at 150 Hz (Mono Maker)
        sideHpf.setupHighPass(150.0f, 0.7071f, sr);

        reset();
    }

    void reset() noexcept
    {
        hpf1stL.reset();
        hpf1stR.reset();
        hpf2ndL.reset();
        hpf2ndR.reset();
        lpfL.reset();
        lpfR.reset();
        sideHpf.reset();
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

            // 1. High-Pass Filter: 180 Hz (18 dB/octave)
            l = hpf1stL.process(l);
            l = hpf2ndL.process(l);

            r = hpf1stR.process(r);
            r = hpf2ndR.process(r);

            // 2. Low-Pass Filter: 3.2 kHz (12 dB/octave)
            l = lpfL.process(l);
            r = lpfR.process(r);

            // 3. Side HPF (Mono Lows below 150 Hz)
            if (rData != nullptr)
            {
                float mid = 0.5f * (l + r);
                float side = 0.5f * (l - r);

                // High-pass the side channel at 150 Hz
                float sideFlt = sideHpf.process(side);

                // Reconstruct stereo
                l = mid + sideFlt;
                r = mid - sideFlt;
            }

            lData[i] = (std::isnan(l) || std::isinf(l)) ? 0.0f : std::clamp(l, -2.0f, 2.0f);
            if (rData != nullptr)
                rData[i] = (std::isnan(r) || std::isinf(r)) ? 0.0f : std::clamp(r, -2.0f, 2.0f);
        }
    }

private:
    float sr { 44100.0f };

    FirstOrderHPF hpf1stL;
    FirstOrderHPF hpf1stR;
    Biquad hpf2ndL;
    Biquad hpf2ndR;

    Biquad lpfL;
    Biquad lpfR;

    Biquad sideHpf;
};

/**
 * VocalReverbBandpassFilter:
 * Dedicated conditioning filter for incoming Vocal Reverb send into Long Plate:
 *  1. High-Pass Filter: 250 Hz, 18 dB/oct (3rd-order Butterworth: 1st order + 2nd order Q=1.0)
 *  2. Low-Pass Filter:  6.5 kHz, 12 dB/oct (2nd-order Butterworth, Q=0.7071)
 */
class VocalReverbBandpassFilter
{
public:
    VocalReverbBandpassFilter() = default;

    void prepare(double sampleRate) noexcept
    {
        sr = (sampleRate > 8000.0) ? (float)sampleRate : 44100.0f;

        // 250 Hz 18 dB/oct Butterworth HPF (Left & Right)
        hpf1stL.setup(250.0f, sr);
        hpf1stR.setup(250.0f, sr);
        hpf2ndL.setupHighPass(250.0f, 1.0f, sr); // Q=1.0 for 3rd-order Butterworth pair
        hpf2ndR.setupHighPass(250.0f, 1.0f, sr);

        // 6.5 kHz 12 dB/oct Butterworth LPF (Left & Right)
        lpfL.setupLowPass(6500.0f, 0.7071f, sr);
        lpfR.setupLowPass(6500.0f, 0.7071f, sr);

        reset();
    }

    void reset() noexcept
    {
        hpf1stL.reset();
        hpf1stR.reset();
        hpf2ndL.reset();
        hpf2ndR.reset();
        lpfL.reset();
        lpfR.reset();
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

            // 1. HPF 250 Hz (18 dB/oct)
            l = hpf1stL.process(l);
            l = hpf2ndL.process(l);

            r = hpf1stR.process(r);
            r = hpf2ndR.process(r);

            // 2. LPF 6.5 kHz (12 dB/oct)
            l = lpfL.process(l);
            r = lpfR.process(r);

            lData[i] = (std::isnan(l) || std::isinf(l)) ? 0.0f : std::clamp(l, -2.0f, 2.0f);
            if (rData != nullptr)
                rData[i] = (std::isnan(r) || std::isinf(r)) ? 0.0f : std::clamp(r, -2.0f, 2.0f);
        }
    }

private:
    float sr { 44100.0f };
    FirstOrderHPF hpf1stL;
    FirstOrderHPF hpf1stR;
    Biquad hpf2ndL;
    Biquad hpf2ndR;
    Biquad lpfL;
    Biquad lpfR;
};

} // namespace MasterFixDSP
