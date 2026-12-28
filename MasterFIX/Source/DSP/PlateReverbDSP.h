#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <algorithm>

namespace MasterFixDSP
{

/**
 * DelayLine: Simple pre-allocated circular delay line with zero heap allocation in process()
 */
class DelayLine
{
public:
    void setMaxDelay(int maxSamples)
    {
        buffer.assign((size_t)std::max(16, maxSamples + 4), 0.0f);
        mask = (int)buffer.size();
        writePos = 0;
    }

    void reset() noexcept
    {
        std::fill(buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
    }

    inline void write(float val) noexcept
    {
        buffer[(size_t)writePos] = val;
        writePos++;
        if (writePos >= mask)
            writePos = 0;
    }

    inline float read(int delaySamples) const noexcept
    {
        int readPos = writePos - delaySamples;
        if (readPos < 0)
            readPos += mask;
        return buffer[(size_t)readPos];
    }

    inline float readTap(int tapOffsetFromWrite) const noexcept
    {
        return read(tapOffsetFromWrite);
    }

private:
    std::vector<float> buffer;
    int mask { 0 };
    int writePos { 0 };
};

/**
 * AllpassDelay: Schroeder / Dattorro allpass diffuser section
 * y[n] = -g * x[n] + x[n - D] + g * y[n - D]
 */
class AllpassDelay
{
public:
    void setDelayAndCoeff(int delaySamples, float gainCoeff)
    {
        delay.setMaxDelay(delaySamples);
        delayLen = std::max(1, delaySamples);
        coeff = gainCoeff;
    }

    void reset() noexcept
    {
        delay.reset();
    }

    inline float process(float in) noexcept
    {
        float delayed = delay.read(delayLen);
        float v = in + coeff * delayed;
        float out = delayed - coeff * v;
        delay.write(v);
        return out;
    }

    inline float readTap(int tapSamples) const noexcept
    {
        return delay.read(tapSamples);
    }

private:
    DelayLine delay;
    int delayLen { 1 };
    float coeff { 0.7f };
};

/**
 * PlateReverbEngine:
 * High-definition parallel plate reverberator based on the classic Dattorro Plate topology
 * with input diffusion, dual cross-coupled figure-eight tank loops, high frequency damping,
 * pre-delay, and dynamic RT60 decay scaling.
 */
class PlateReverbEngine
{
public:
    PlateReverbEngine() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        sr = (sampleRate > 8000.0) ? sampleRate : 44100.0;
        const float scale = (float)(sr / 44100.0);

        // Pre-delay (up to 150 ms)
        preDelayL.setMaxDelay((int)(0.150 * sr) + 16);
        preDelayR.setMaxDelay((int)(0.150 * sr) + 16);

        // Input diffusers (4 allpasses)
        diffuser1.setDelayAndCoeff(std::max(1, (int)(142 * scale)), 0.75f);
        diffuser2.setDelayAndCoeff(std::max(1, (int)(107 * scale)), 0.75f);
        diffuser3.setDelayAndCoeff(std::max(1, (int)(379 * scale)), 0.625f);
        diffuser4.setDelayAndCoeff(std::max(1, (int)(277 * scale)), 0.625f);

        // Tank loop components - Left branch
        del1L.setMaxDelay((int)(672 * scale) + 16);
        lenDel1L = std::max(1, (int)(672 * scale));

        ap1L.setDelayAndCoeff(std::max(1, (int)(1800 * scale)), -0.70f);
        lenAp1L = std::max(1, (int)(1800 * scale));

        del2L.setMaxDelay((int)(4453 * scale) + 16);
        lenDel2L = std::max(1, (int)(4453 * scale));

        // Tank loop components - Right branch
        del1R.setMaxDelay((int)(908 * scale) + 16);
        lenDel1R = std::max(1, (int)(908 * scale));

        ap1R.setDelayAndCoeff(std::max(1, (int)(2656 * scale)), -0.70f);
        lenAp1R = std::max(1, (int)(2656 * scale));

        del2R.setMaxDelay((int)(3720 * scale) + 16);
        lenDel2R = std::max(1, (int)(3720 * scale));

        // Pre-calculated tap positions
        tap1_del2L = std::max(1, (int)(266 * scale));
        tap2_del2L = std::max(1, (int)(2974 * scale));
        tap1_ap1R  = std::max(1, (int)(1913 * scale));
        tap1_del2R = std::max(1, (int)(1996 * scale));
        tap1_del1L = std::max(1, (int)(353 * scale));

        tap1_del2R_b = std::max(1, (int)(353 * scale));
        tap2_del2R_b = std::max(1, (int)(3627 * scale));
        tap1_ap1L_b  = std::max(1, (int)(1228 * scale));
        tap1_del2L_b = std::max(1, (int)(2673 * scale));
        tap1_del1R_b = std::max(1, (int)(440 * scale));

        decaySmoothed.reset(sr, 0.05); // 50 ms smoothing for decay changes
        targetDecay = 1.0f;
        currentPreDelay = 1.0f;
        currentDamping = 0.28f;
        updateDecayFactor();

        reset();
    }

    void reset() noexcept
    {
        preDelayL.reset();
        preDelayR.reset();
        diffuser1.reset();
        diffuser2.reset();
        diffuser3.reset();
        diffuser4.reset();
        del1L.reset();
        ap1L.reset();
        del2L.reset();
        del1R.reset();
        ap1R.reset();
        del2R.reset();
        lpL = 0.0f;
        lpR = 0.0f;
    }

    void setParameters(float decayTimeSeconds, float preDelayMs, float dampingCoeff = 0.28f) noexcept
    {
        targetDecay = std::clamp(decayTimeSeconds, 0.25f, 6.0f);
        targetDamping = std::clamp(dampingCoeff, 0.05f, 0.60f);
        updateDecayFactor();

        int pSamples = (int)(std::clamp(preDelayMs, 0.0f, 100.0f) * 0.001f * (float)sr);
        preDelaySamples = std::max(1, pSamples);
    }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        if (numSamples <= 0 || numChannels <= 0) return;

        float* lData = buffer.getWritePointer(0);
        float* rData = (numChannels > 1) ? buffer.getWritePointer(1) : lData;

        for (int i = 0; i < numSamples; ++i)
        {
            float inL = lData[i];
            float inR = rData[i];

            // Slew pre-delay and damping gently to eliminate live parameter switching artifacts
            currentPreDelay += (static_cast<float>(preDelaySamples) - currentPreDelay) * 0.005f;
            currentDamping += (targetDamping - currentDamping) * 0.005f;

            const int readPreDelay = std::max(1, static_cast<int>(currentPreDelay));

            // 1. Pre-delay
            preDelayL.write(inL);
            preDelayR.write(inR);
            float delayedL = preDelayL.read(readPreDelay);
            float delayedR = preDelayR.read(readPreDelay);

            // Sum to mono for input diffusion
            float monoIn = 0.5f * (delayedL + delayedR);

            // 2. Input Diffusers (4 Allpasses in series)
            float d = diffuser1.process(monoIn);
            d = diffuser2.process(d);
            d = diffuser3.process(d);
            d = diffuser4.process(d);

            // Current smoothed decay feedback coefficient
            float decayFactor = decaySmoothed.getNextValue();

            // 3. Tank Figure-Eight Loop with unconditional safety limiting
            // Left Branch: feed from Right branch loop output
            float tankInL = std::clamp(d + lpR * decayFactor, -1.5f, 1.5f);
            del1L.write(tankInL);
            float d1L = del1L.read(lenDel1L);
            float apOutL = ap1L.process(d1L);
            del2L.write(apOutL);
            float d2L = del2L.read(lenDel2L);

            // Damping single-pole low-pass on Left (gently rolls off high frequencies)
            lpL = (1.0f - currentDamping) * d2L + currentDamping * lpL;
            if (std::isnan(lpL) || std::isinf(lpL)) lpL = 0.0f;

            // Right Branch: feed from Left branch loop output
            float tankInR = std::clamp(d + lpL * decayFactor, -1.5f, 1.5f);
            del1R.write(tankInR);
            float d1R = del1R.read(lenDel1R);
            float apOutR = ap1R.process(d1R);
            del2R.write(apOutR);
            float d2R = del2R.read(lenDel2R);

            // Damping single-pole low-pass on Right
            lpR = (1.0f - currentDamping) * d2R + currentDamping * lpR;
            if (std::isnan(lpR) || std::isinf(lpR)) lpR = 0.0f;

            // 4. Decorrelated Multi-Tap Stereo Output
            // Left output taps
            float outL = del2L.readTap(tap1_del2L)
                       + del2L.readTap(tap2_del2L)
                       - ap1R.readTap(tap1_ap1R)
                       + del2R.readTap(tap1_del2R)
                       - del1L.readTap(tap1_del1L);

            // Right output taps
            float outR = del2R.readTap(tap1_del2R_b)
                       + del2R.readTap(tap2_del2R_b)
                       - ap1L.readTap(tap1_ap1L_b)
                       + del2L.readTap(tap1_del2L_b)
                       - del1R.readTap(tap1_del1R_b);

            // Normalization scaling with True-Peak safety clamp
            constexpr float kPlateScale = 0.45f;
            float scaledL = outL * kPlateScale;
            float scaledR = outR * kPlateScale;
            lData[i] = (std::isnan(scaledL) || std::isinf(scaledL)) ? 0.0f : std::clamp(scaledL, -2.0f, 2.0f);
            rData[i] = (std::isnan(scaledR) || std::isinf(scaledR)) ? 0.0f : std::clamp(scaledR, -2.0f, 2.0f);
        }
    }

private:
    void updateDecayFactor() noexcept
    {
        // Half-loop delay is approximately 0.16 seconds
        // Feedback gain per loop for target RT60:
        // g = 10^(-3 * 0.16 / RT60) = 10^(-0.48 / RT60)
        float decayGain = std::pow(10.0f, -0.48f / targetDecay);
        decayGain = std::clamp(decayGain, 0.05f, 0.94f);
        decaySmoothed.setTargetValue(decayGain);
    }

    double sr { 44100.0 };
    float targetDecay { 1.0f };
    float targetDamping { 0.28f };
    float currentDamping { 0.28f };
    int preDelaySamples { 1 };
    float currentPreDelay { 1.0f };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> decaySmoothed;

    // Pre-delay lines
    DelayLine preDelayL;
    DelayLine preDelayR;

    // Diffusers
    AllpassDelay diffuser1;
    AllpassDelay diffuser2;
    AllpassDelay diffuser3;
    AllpassDelay diffuser4;

    // Tank Left
    DelayLine del1L;
    AllpassDelay ap1L;
    DelayLine del2L;
    int lenDel1L { 1 };
    int lenAp1L { 1 };
    int lenDel2L { 1 };
    float lpL { 0.0f };

    // Tank Right
    DelayLine del1R;
    AllpassDelay ap1R;
    DelayLine del2R;
    int lenDel1R { 1 };
    int lenAp1R { 1 };
    int lenDel2R { 1 };
    float lpR { 0.0f };

    // Taps
    int tap1_del2L { 1 }, tap2_del2L { 1 }, tap1_ap1R { 1 }, tap1_del2R { 1 }, tap1_del1L { 1 };
    int tap1_del2R_b { 1 }, tap2_del2R_b { 1 }, tap1_ap1L_b { 1 }, tap1_del2L_b { 1 }, tap1_del1R_b { 1 };
};

} // namespace MasterFixDSP
