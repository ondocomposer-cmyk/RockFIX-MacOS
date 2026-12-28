#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * AcousticEqualizerDSP:
 * 5 Studio-Grade Bands tailored for Acoustic Guitars:
 * - Locked Sub HPF under the hood: 18 dB/oct Butterworth HPF fixed at 90 Hz.
 * 1. BODY WARMTH: Soundboard warmth bell @ 140 Hz (Q=1.3, 0.0 to +3.5 dB)
 * 2. BODY NOTCH: Narrow notch @ 190 Hz (Q=3.8, 0.0 to -5.0 dB)
 * 3. DE-BOX: Musical bell @ 420 Hz (Q=1.4, 0.0 to -4.0 dB)
 * 4. BARK / STRUM: Pick attack bell @ 3.5 kHz (Q=1.6, 0.0 to +3.5 dB)
 * 5. SPARKLE / AIR: Silvery High Shelf @ 10.5 kHz (Q=0.75, 0.0 to +4.0 dB)
 * - Hardcoded: 19.5 kHz 12 dB/oct Ultrasonic LPF protection.
 */
class AcousticEqualizerDSP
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
            c.b0 = (float)(A * ((A + 1.0) + (A - 1.0) * cosw0 + twoSqrtA_alpha) / a0);
            c.b1 = (float)(-2.0 * A * ((A - 1.0) + (A + 1.0) * cosw0) / a0);
            c.b2 = (float)(A * ((A + 1.0) + (A - 1.0) * cosw0 - twoSqrtA_alpha) / a0);
            c.a1 = (float)(2.0 * ((A - 1.0) - (A + 1.0) * cosw0) / a0);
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

    struct FirstOrderHPF
    {
        float b0 = 1.0f, b1 = -1.0f, a1 = 0.0f;
        float s = 0.0f;
        void reset() { s = 0.0f; }

        void prepare(double fs, float f0)
        {
            const double safeF0 = std::clamp((double)f0, 20.0, fs * 0.49);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * safeF0 / fs;
            const double gamma = std::cos(w0) / (1.0 + std::sin(w0));
            b0 = (float)((1.0 + gamma) * 0.5);
            b1 = (float)(-(1.0 + gamma) * 0.5);
            a1 = (float)(-gamma);
        }

        inline float process(float x) noexcept
        {
            const float y = b0 * x + s;
            s = b1 * x - a1 * y;
            return y;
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

    AcousticEqualizerDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;

        // Hardcoded Sub HPF 18 dB/oct @ 90.0 Hz (Butterworth: 2nd order Q=1.0 + 1st order)
        constexpr float fCut = 90.0f;
        hpf2ndCoeffs = BiquadCoeffs::makeHPF(currentSampleRate, fCut, 1.0f);
        hpf1stL.prepare(currentSampleRate, fCut);
        hpf1stR.prepare(currentSampleRate, fCut);

        // Hardcoded 19.5 kHz 12 dB/oct Ultrasonic LPF
        lpfCoeffs = BiquadCoeffs::makeLPF(currentSampleRate, 19500.0f, 0.7071f);

        reset();
    }

    void reset()
    {
        hpf2ndL.reset(); hpf2ndR.reset();
        hpf1stL.reset(); hpf1stR.reset();
        warmthL.reset(); warmthR.reset();
        notchL.reset();  notchR.reset();
        deboxL.reset();  deboxR.reset();
        strumL.reset();  strumR.reset();
        sparkleL.reset(); sparkleR.reset();
        lpfL.reset();    lpfR.reset();

        lastWarmth = -1.0f;
        lastNotch = -1.0f;
        lastDebox = -1.0f;
        lastStrum = -1.0f;
        lastSparkle = -1.0f;

        recomputeFilters(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
    }

    void setParameters(float warmthPercent, float bodyNotchPercent,
                       float deboxPercent, float strumPercent, float sparklePercent) noexcept
    {
        recomputeFilters(warmthPercent, bodyNotchPercent, deboxPercent, strumPercent, sparklePercent);
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples) noexcept
    {
        if (numSamples <= 0)
            return;

        const int numChannels = buffer.getNumChannels();
        float* chL = buffer.getWritePointer(0);
        float* chR = (numChannels > 1) ? buffer.getWritePointer(1) : chL;

        for (int i = 0; i < numSamples; ++i)
        {
            float sL = chL[i];
            float sR = chR[i];

            // 1. Hardcoded 18 dB/oct HPF @ 90.0 Hz
            sL = hpf2ndL.process(hpf2ndCoeffs, sL);
            sL = hpf1stL.process(sL);
            sR = hpf2ndR.process(hpf2ndCoeffs, sR);
            sR = hpf1stR.process(sR);

            // 2. BODY WARMTH (140 Hz soundboard warmth bell)
            if (hasBodyWarmth)
            {
                sL = warmthL.process(warmthCoeffs, sL);
                sR = warmthR.process(warmthCoeffs, sR);
            }

            // 3. BODY NOTCH (190 Hz resonance cut)
            if (hasBodyNotch)
            {
                sL = notchL.process(notchCoeffs, sL);
                sR = notchR.process(notchCoeffs, sR);
            }

            // 4. DE-BOX (420 Hz woody box dip)
            if (hasDebox)
            {
                sL = deboxL.process(deboxCoeffs, sL);
                sR = deboxR.process(deboxCoeffs, sR);
            }

            // 5. BARK / STRUM (3.5 kHz pick attack)
            if (hasStrum)
            {
                sL = strumL.process(strumCoeffs, sL);
                sR = strumR.process(strumCoeffs, sR);
            }

            // 6. SPARKLE / AIR (10.5 kHz high shelf)
            if (hasSparkle)
            {
                sL = sparkleL.process(sparkleCoeffs, sL);
                sR = sparkleR.process(sparkleCoeffs, sR);
            }

            // 7. Hardcoded Ultrasonic LPF (19.5 kHz 12 dB/oct)
            sL = lpfL.process(lpfCoeffs, sL);
            sR = lpfR.process(lpfCoeffs, sR);

            chL[i] = sL;
            if (numChannels > 1)
                chR[i] = sR;
        }
    }

private:
    double currentSampleRate = 44100.0;

    BiquadCoeffs hpf2ndCoeffs;
    FirstOrderHPF hpf1stL, hpf1stR;
    BiquadCoeffs warmthCoeffs;
    BiquadCoeffs notchCoeffs;
    BiquadCoeffs deboxCoeffs;
    BiquadCoeffs strumCoeffs;
    BiquadCoeffs sparkleCoeffs;
    BiquadCoeffs lpfCoeffs;

    FilterState hpf2ndL, hpf2ndR;
    FilterState warmthL, warmthR;
    FilterState notchL,  notchR;
    FilterState deboxL,  deboxR;
    FilterState strumL,  strumR;
    FilterState sparkleL, sparkleR;
    FilterState lpfL,    lpfR;

    bool hasBodyWarmth = false;
    bool hasBodyNotch = false;
    bool hasDebox = false;
    bool hasStrum = false;
    bool hasSparkle = false;

    float lastWarmth = -1.0f;
    float lastNotch = -1.0f;
    float lastDebox = -1.0f;
    float lastStrum = -1.0f;
    float lastSparkle = -1.0f;

    void recomputeFilters(float warmthPct, float notchPct, float deboxPct, float strumPct, float sparklePct)
    {
        if (std::abs(warmthPct - lastWarmth) > 0.001f)
        {
            lastWarmth = warmthPct;
            // 0% = 0 dB, 100% = +3.5 dB @ 140 Hz (Q=1.3)
            const float gainDb = +(warmthPct * 0.01f) * 3.5f;
            hasBodyWarmth = (std::abs(gainDb) >= 0.05f);
            warmthCoeffs = BiquadCoeffs::makePeak(currentSampleRate, 140.0f, 1.3f, gainDb);
        }

        if (std::abs(notchPct - lastNotch) > 0.001f)
        {
            lastNotch = notchPct;
            // 0% = 0 dB, 100% = -5.0 dB @ 190 Hz (Q=3.8)
            const float gainDb = -(notchPct * 0.01f) * 5.0f;
            hasBodyNotch = (std::abs(gainDb) >= 0.05f);
            notchCoeffs = BiquadCoeffs::makePeak(currentSampleRate, 190.0f, 3.8f, gainDb);
        }

        if (std::abs(deboxPct - lastDebox) > 0.001f)
        {
            lastDebox = deboxPct;
            // 0% = 0 dB, 100% = -4.0 dB @ 420 Hz (Q=1.4)
            const float gainDb = -(deboxPct * 0.01f) * 4.0f;
            hasDebox = (std::abs(gainDb) >= 0.05f);
            deboxCoeffs = BiquadCoeffs::makePeak(currentSampleRate, 420.0f, 1.4f, gainDb);
        }

        if (std::abs(strumPct - lastStrum) > 0.001f)
        {
            lastStrum = strumPct;
            // 0% = 0 dB, 100% = +3.5 dB @ 3.5 kHz (Q=1.6)
            const float gainDb = +(strumPct * 0.01f) * 3.5f;
            hasStrum = (std::abs(gainDb) >= 0.05f);
            strumCoeffs = BiquadCoeffs::makePeak(currentSampleRate, 3500.0f, 1.6f, gainDb);
        }

        if (std::abs(sparklePct - lastSparkle) > 0.001f)
        {
            lastSparkle = sparklePct;
            // 0% = 0 dB, 100% = +4.0 dB @ 10.5 kHz High Shelf (Q=0.75)
            const float gainDb = +(sparklePct * 0.01f) * 4.0f;
            hasSparkle = (std::abs(gainDb) >= 0.05f);
            sparkleCoeffs = BiquadCoeffs::makeHighShelf(currentSampleRate, 10500.0f, 0.75f, gainDb);
        }
    }
};

} // namespace GuitarFixDSP
