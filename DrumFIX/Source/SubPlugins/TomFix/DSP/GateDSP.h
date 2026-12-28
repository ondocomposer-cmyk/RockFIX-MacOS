#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace TomFix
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

        tomResonanceFilter.reset();
        hfCut1.reset();
        hfCut2.reset();

        detectorEnv = 0.0f;
        prevDetectorEnv = 0.0f;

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

    void setDetectorFreq(float freqHz) noexcept
    {
        float clamped = std::clamp(freqHz, 70.0f, 250.0f);
        if (std::abs(clamped - currentDetectorFreq) > 0.5f)
        {
            currentDetectorFreq = clamped;
            calculateFilterCoefficients();
        }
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

        // Dynamic Hold & Long Release times for Toms (250 ms to 700 ms)
        // Tightness 0%: 220ms Hold, 700ms Release
        // Tightness 50%: 100ms Hold, 450ms Release
        // Tightness 100%: 30ms Hold, 250ms Release
        const float tInv = 1.0f - tightness;
        const float holdMs = 30.0f + 190.0f * tInv;
        const float releaseMs = 250.0f + 450.0f * tInv;

        const int totalHoldSamples = std::max(1, (int)(sampleRate * (holdMs * 0.001f)));
        const int totalReleaseSamples = std::max(1, (int)(sampleRate * (releaseMs * 0.001f)));
        const int attackSamples = std::max(1, (int)(sampleRate * 0.00025f)); // 0.25 ms smooth attack
        const int lockoutDuration = (int)(sampleRate * 0.035f); // 35 ms refire lockout for tom resonance

        // Decay coefficient for rolling peak follower (~2.5 seconds time constant)
        const float peakDecayCoeff = std::exp(-1.0f / (float)(sampleRate * 2.5));
        const int silenceFreezeSamples = (int)(sampleRate * 2.0); // 2 seconds silence protection

        // Envelope follower release coefficient (~35 ms)
        const float envDecayCoeff = std::exp(-1.0f / (float)(sampleRate * 0.035));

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

            // 2. Tom Sidechain Filtering:
            // A) Narrow tunable tom resonance bandpass (70-250 Hz, Q = 4.0)
            float resFiltered = tomResonanceFilter.processSample(monoIn);

            // B) Steep High-Frequency Suppression (4th-order LPF at 350 Hz to reject cymbals/snare bleed)
            float hfSuppressed = hfCut2.processSample(hfCut1.processSample(resFiltered));

            // Envelope detection
            float mag = std::abs(hfSuppressed);
            if (mag > detectorEnv)
                detectorEnv = mag;
            else
                detectorEnv = detectorEnv * envDecayCoeff;

            float onsetDiff = std::max(0.0f, detectorEnv - prevDetectorEnv);
            prevDetectorEnv = detectorEnv;

            // 3. Rolling Peak Follower with Silence Freeze Protection
            samplesSinceLastHit++;
            if (refireLockoutSamples > 0)
                refireLockoutSamples--;

            if (samplesSinceLastHit < silenceFreezeSamples)
            {
                // Only decay rolling peak if recent toms occurred
                rollingPeak *= peakDecayCoeff;
                if (rollingPeak < 0.004f)
                    rollingPeak = 0.004f; // Absolute floor (~ -48 dB)
            }

            // User Controlled Gate Threshold
            const float threshDb = thresholdDbParam.load(std::memory_order_relaxed);
            const float threshLin = juce::Decibels::decibelsToGain(threshDb);
            const float gateThresh = std::max(0.001f, threshLin);

            // 4. Trigger Registration
            // Tuned tom fundamental resonance burst + positive onset transient
            bool energyTrigger = (detectorEnv > gateThresh);
            bool onsetTrigger  = (onsetDiff > gateThresh * 0.06f || detectorEnv > gateThresh * 1.5f);

            if (energyTrigger && onsetTrigger && refireLockoutSamples == 0)
            {
                // Register Tom Strike!
                refireLockoutSamples = lockoutDuration;
                samplesSinceLastHit = 0;

                // Update rolling peak on clean strikes
                if (detectorEnv > rollingPeak)
                    rollingPeak = rollingPeak * 0.35f + detectorEnv * 0.65f;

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
                            // Smooth S-Curve release to prevent DC thump and LF distortion on tom tail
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
        if (sampleRate <= 0.0)
            return;

        // 1. Tunable Tom Fundamental Resonance: 70-250 Hz, narrow Q = 4.0
        {
            double freq = (double)currentDetectorFreq;
            double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sampleRate;
            double alpha = std::sin(w0) / (2.0 * 4.0); // Q = 4.0
            double cosW0 = std::cos(w0);
            double a0 = 1.0 + alpha;

            tomResonanceFilter.b0 = (float)(alpha / a0);
            tomResonanceFilter.b1 = 0.0f;
            tomResonanceFilter.b2 = (float)(-alpha / a0);
            tomResonanceFilter.a1 = (float)(-2.0 * cosW0 / a0);
            tomResonanceFilter.a2 = (float)((1.0 - alpha) / a0);
        }

        // 2. High-Frequency Suppression: 4th-order Butterworth Lowpass at 350 Hz
        // Eliminates cymbal and snare bleed into tom detector
        {
            double cutoff = std::min(350.0, sampleRate * 0.45);
            double w0 = 2.0 * juce::MathConstants<double>::pi * cutoff / sampleRate;
            double sinW0 = std::sin(w0);
            double cosW0 = std::cos(w0);

            // Biquad 1: Q = 0.54119610
            {
                double q1 = 0.54119610;
                double alpha1 = sinW0 / (2.0 * q1);
                double a0 = 1.0 + alpha1;
                hfCut1.b0 = (float)(((1.0 - cosW0) / 2.0) / a0);
                hfCut1.b1 = (float)((1.0 - cosW0) / a0);
                hfCut1.b2 = (float)(((1.0 - cosW0) / 2.0) / a0);
                hfCut1.a1 = (float)(-2.0 * cosW0 / a0);
                hfCut1.a2 = (float)((1.0 - alpha1) / a0);
            }

            // Biquad 2: Q = 1.3065630
            {
                double q2 = 1.3065630;
                double alpha2 = sinW0 / (2.0 * q2);
                double a0 = 1.0 + alpha2;
                hfCut2.b0 = (float)(((1.0 - cosW0) / 2.0) / a0);
                hfCut2.b1 = (float)((1.0 - cosW0) / a0);
                hfCut2.b2 = (float)(((1.0 - cosW0) / 2.0) / a0);
                hfCut2.a1 = (float)(-2.0 * cosW0 / a0);
                hfCut2.a2 = (float)((1.0 - alpha2) / a0);
            }
        }
    }

    enum class State { Closed, Attack, Hold, Release };

    static constexpr size_t MaxLookahead = 2048;
    std::array<std::array<float, MaxLookahead>, 2> delayBuffer {};
    int delayWritePos = 0;
    int lookaheadSamples = 66; // 1.5 ms at 44.1 kHz

    double sampleRate = 44100.0;
    std::atomic<float> tightnessParam { 0.0f }; // 0.0 to 1.0
    std::atomic<float> thresholdDbParam { -30.0f };
    float currentDetectorFreq = 120.0f; // 70 to 250 Hz

    // Sidechain Filters
    Biquad tomResonanceFilter;
    Biquad hfCut1;
    Biquad hfCut2;

    float detectorEnv = 0.0f;
    float prevDetectorEnv = 0.0f;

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

} // namespace TomFix
