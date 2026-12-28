#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace KickFixer
{

class GateDSP
{
public:
    GateDSP() = default;

    void prepare(double sr, int samplesPerBlock)
    {
        sampleRate = sr > 1000.0 ? sr : 44100.0;
        lookaheadSamples = std::clamp((int)std::round(sampleRate * 0.0015), 1, (int)MaxLookahead - 1);

        reset();
        calculateFilterCoefficients();
    }

    void reset()
    {
        for (auto& ch : delayBuffer)
            ch.fill(0.0f);
        delayWritePos = 0;

        subFilter.reset();
        clickFilter.reset();

        subEnv = 0.0f;
        clickEnv = 0.0f;
        prevClickEnv = 0.0f;

        rollingPeak = 0.05f; // Initial nominal level (~ -26 dB)
        samplesSinceLastHit = 0;
        refireLockoutSamples = 0;

        state = State::Closed;
        currentGain = 0.001f; // -60 dB floor
        holdCounter = 0;
        releaseCounter = 0;

        gateOpen.store(false, std::memory_order_relaxed);
        gainReductionDb.store(-60.0f, std::memory_order_relaxed);
        gateEnvelope.store(0.0f, std::memory_order_relaxed);
    }

    int getLatencySamples() const noexcept
    {
        return lookaheadSamples;
    }

    void setTightness(float t) noexcept
    {
        tightnessParam.store(std::clamp(t, 0.0f, 1.0f), std::memory_order_relaxed);
    }

    void setThreshold(float threshDb) noexcept
    {
        thresholdDbParam.store(threshDb, std::memory_order_relaxed);
    }

    float getThreshold() const noexcept
    {
        return thresholdDbParam.load(std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept
    {
        return gainReductionDb.load(std::memory_order_relaxed);
    }

    bool isGateOpen() const noexcept
    {
        return gateOpen.load(std::memory_order_relaxed);
    }

    float getGateEnvelope() const noexcept
    {
        return gateEnvelope.load(std::memory_order_relaxed);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();

        if (numSamples <= 0 || numChannels <= 0)
            return;

        const float tightness = tightnessParam.load(std::memory_order_relaxed);

        // 0% Tightness is full Bypass: gate stays 100% open
        const bool isBypassed = (tightness <= 0.001f);

        // Dynamic Hold & Release times interpolated as per specification:
        // 0%: 215ms Hold, 275ms Release
        // 25%: 140ms Hold, 180ms Release
        // 50%: 80ms Hold, 100ms Release
        // 75%: 37ms Hold, 50ms Release
        // 100%: 15ms Hold, 25ms Release (total ~40ms sound)
        const float tInv = 1.0f - tightness;
        const float tFactor = std::pow(tInv, 1.6f);
        const float holdMs = 15.0f + 200.0f * tFactor;
        const float releaseMs = 25.0f + 250.0f * tFactor;

        const int totalHoldSamples = (int)(sampleRate * (holdMs * 0.001f));
        const int totalReleaseSamples = std::max(1, (int)(sampleRate * (releaseMs * 0.001f)));
        const int attackSamples = std::max(1, (int)(sampleRate * 0.00025f)); // 0.25 ms smooth attack
        const int lockoutDuration = (int)(sampleRate * 0.015f); // 15 ms refire lockout

        // Decay coefficient for rolling peak follower (~2.0 seconds time constant)
        const float peakDecayCoeff = std::exp(-1.0f / (float)(sampleRate * 2.0));
        const int silenceFreezeSamples = (int)(sampleRate * 2.0); // 2 seconds silence protection

        // Sub envelope & click envelope release filter coefficients
        const float subDecayCoeff = std::exp(-1.0f / (float)(sampleRate * 0.020)); // 20 ms
        const float clickDecayCoeff = std::exp(-1.0f / (float)(sampleRate * 0.008)); // 8 ms

        float* const* channelData = buffer.getArrayOfWritePointers();
        const float* inL = channelData[0];
        const float* inR = numChannels > 1 ? channelData[1] : inL;

        for (int i = 0; i < numSamples; ++i)
        {
            // 1. Mono downmix for sidechain detection
            float monoIn = 0.5f * (inL[i] + inR[i]);

            // Write into lookahead delay line
            for (int ch = 0; ch < std::min(numChannels, 2); ++ch)
            {
                delayBuffer[ch][delayWritePos] = channelData[ch][i];
            }

            // 2. Dual-Component Sidechain Filter
            // A) Fundamental Sub Band-Pass (60 Hz, Q = 2.0)
            float subFiltered = subFilter.processSample(monoIn);
            float subMag = std::abs(subFiltered);
            if (subMag > subEnv)
                subEnv = subMag;
            else
                subEnv = subEnv * subDecayCoeff;

            // B) Beater Click High-Pass (3500 Hz, Q = 1.2)
            float clickFiltered = clickFilter.processSample(monoIn);
            float clickMag = std::abs(clickFiltered);
            if (clickMag > clickEnv)
                clickEnv = clickMag;
            else
                clickEnv = clickEnv * clickDecayCoeff;

            float clickDiff = std::max(0.0f, clickEnv - prevClickEnv);
            prevClickEnv = clickEnv;

            // 3. Rolling Peak Follower with Silence Freeze Protection
            samplesSinceLastHit++;
            if (refireLockoutSamples > 0)
                refireLockoutSamples--;

            if (samplesSinceLastHit < silenceFreezeSamples)
            {
                // Only decay rolling peak if recent kicks occurred (active playing)
                rollingPeak *= peakDecayCoeff;
                if (rollingPeak < 0.005f)
                    rollingPeak = 0.005f; // Absolute floor (~ -46 dB)
            }

            // User Controlled Gate Threshold
            const float threshDb = thresholdDbParam.load(std::memory_order_relaxed);
            const float threshLin = juce::Decibels::decibelsToGain(threshDb);
            const float gateThresh = std::max(0.001f, threshLin);

            // 4. Trigger Registration (Dual-condition match)
            // Simultaneous low-end sub burst + beater click transient
            bool subTrigger = (subEnv > gateThresh);
            bool clickTrigger = (clickDiff > gateThresh * 0.08f || clickEnv > gateThresh * 0.20f);

            if (subTrigger && clickTrigger && refireLockoutSamples == 0)
            {
                // Register Kick Strike!
                refireLockoutSamples = lockoutDuration;
                samplesSinceLastHit = 0;

                // Update rolling peak on clean strikes
                if (subEnv > rollingPeak)
                    rollingPeak = rollingPeak * 0.3f + subEnv * 0.7f;

                // Open gate!
                state = State::Attack;
            }

            // 5. Envelope State Machine
            if (isBypassed)
            {
                currentGain = 1.0f;
                state = State::Hold;
            }
            else
            {
                switch (state)
                {
                    case State::Attack:
                    {
                        currentGain += (1.0f - floorGain) / (float)attackSamples;
                        if (currentGain >= 1.0f)
                        {
                            currentGain = 1.0f;
                            state = State::Hold;
                            holdCounter = totalHoldSamples;
                        }
                        break;
                    }
                    case State::Hold:
                    {
                        currentGain = 1.0f;
                        if (--holdCounter <= 0)
                        {
                            state = State::Release;
                            releaseCounter = 0;
                        }
                        break;
                    }
                    case State::Release:
                    {
                        releaseCounter++;
                        if (releaseCounter >= totalReleaseSamples)
                        {
                            currentGain = floorGain;
                            state = State::Closed;
                        }
                        else
                        {
                            // Smooth S-Curve release to prevent DC thump and LF distortion
                            float t = (float)releaseCounter / (float)totalReleaseSamples;
                            float sCurve = 0.5f * (1.0f + std::cos(juce::MathConstants<float>::pi * t));
                            currentGain = floorGain + (1.0f - floorGain) * sCurve;
                        }
                        break;
                    }
                    case State::Closed:
                    default:
                    {
                        currentGain = floorGain;
                        break;
                    }
                }
            }

            // 6. Read delayed audio from lookahead buffer and apply gain
            int readPos = (delayWritePos + (int)MaxLookahead - lookaheadSamples) % (int)MaxLookahead;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                int delayCh = std::min(ch, 1);
                channelData[ch][i] = delayBuffer[delayCh][readPos] * currentGain;
            }

            delayWritePos = (delayWritePos + 1) % (int)MaxLookahead;
        }

        // Export metrics to UI (atomic floats)
        bool open = isBypassed || (currentGain > 0.15f);
        float grDb = isBypassed ? 0.0f : juce::Decibels::gainToDecibels(std::max(0.0001f, currentGain));

        gateOpen.store(open, std::memory_order_relaxed);
        gainReductionDb.store(grDb, std::memory_order_relaxed);
        gateEnvelope.store(currentGain, std::memory_order_relaxed);
    }

private:
    struct Biquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;

        void reset() { z1 = 0.0f; z2 = 0.0f; }

        float processSample(float in) noexcept
        {
            float out = b0 * in + z1;
            z1 = b1 * in - a1 * out + z2;
            z2 = b2 * in - a2 * out;
            return out;
        }
    };

    void calculateFilterCoefficients()
    {
        // 1. Sub Bandpass: 60 Hz, Q = 2.0
        {
            double w0 = 2.0 * juce::MathConstants<double>::pi * 60.0 / sampleRate;
            double alpha = std::sin(w0) / (2.0 * 2.0);
            double cosW0 = std::cos(w0);
            double a0 = 1.0 + alpha;

            subFilter.b0 = (float)(alpha / a0);
            subFilter.b1 = 0.0f;
            subFilter.b2 = (float)(-alpha / a0);
            subFilter.a1 = (float)(-2.0 * cosW0 / a0);
            subFilter.a2 = (float)((1.0 - alpha) / a0);
        }

        // 2. Click Bandpass: 3500 Hz, Q = 1.2
        {
            double w0 = 2.0 * juce::MathConstants<double>::pi * 3500.0 / sampleRate;
            double alpha = std::sin(w0) / (2.0 * 1.2);
            double cosW0 = std::cos(w0);
            double a0 = 1.0 + alpha;

            clickFilter.b0 = (float)(alpha / a0);
            clickFilter.b1 = 0.0f;
            clickFilter.b2 = (float)(-alpha / a0);
            clickFilter.a1 = (float)(-2.0 * cosW0 / a0);
            clickFilter.a2 = (float)((1.0 - alpha) / a0);
        }
    }

    enum class State { Closed, Attack, Hold, Release };

    static constexpr size_t MaxLookahead = 1024;
    std::array<std::array<float, MaxLookahead>, 2> delayBuffer {};
    int delayWritePos = 0;
    int lookaheadSamples = 66; // 1.5 ms at 44.1 kHz

    double sampleRate = 44100.0;
    std::atomic<float> tightnessParam { 0.0f }; // 0.0 to 1.0
    std::atomic<float> thresholdDbParam { -30.0f };

    // Sidechain Filters
    Biquad subFilter;
    Biquad clickFilter;

    float subEnv = 0.0f;
    float clickEnv = 0.0f;
    float prevClickEnv = 0.0f;

    // Rolling Peak Follower
    float rollingPeak = 0.05f;
    int samplesSinceLastHit = 0;
    int refireLockoutSamples = 0;

    // Envelope Generator
    State state = State::Closed;
    const float floorGain = 0.001f; // -60 dB floor
    float currentGain = 0.001f;
    int holdCounter = 0;
    int releaseCounter = 0;

    // UI Metrics (Atomics)
    std::atomic<bool> gateOpen { false };
    std::atomic<float> gainReductionDb { -60.0f };
    std::atomic<float> gateEnvelope { 0.0f };
};

} // namespace KickFixer
