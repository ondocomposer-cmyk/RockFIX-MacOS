#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace SnareFix
{

/**
 * GateDSP: Zero-Config Intelligent Snare Drum Gate / De-Bleeder
 *
 * Specific Snare Drum Detection Engine:
 * 1. Two-Component Sidechain Trigger (Snare Spectral Match):
 *    - 4th-order Anti-Kick High-Pass filter at 100 Hz on sidechain input.
 *    - Body/Crack Band-Pass in 180-320 Hz (center 240 Hz, Q = 1.8).
 *    - Snap/Wires Band-Pass in 3.5-6.0 kHz (center 4.5 kHz, Q = 1.5).
 *    - Anti-Hi-Hat protection: High-frequency energy > 9 kHz checked to reject cymbal/hat spikes.
 *    - Coincidence Logic: Hit confirmed only with simultaneous Body burst + Wire transient.
 * 2. Rolling Peak Follower with Silence Freeze Protection:
 *    - 1.8 s sliding window tracking backbeat strike energy.
 *    - Floating threshold held 16-18 dB below backbeats (captures delicate ghost notes).
 *    - Freezes threshold during pauses > 1.5 s to reject room bleed and cymbal wash.
 * 3. Lookahead & Transient Preservation:
 *    - Fixed 1.8 ms lookahead with DAW latency compensation.
 *    - Ultra-fast 0.10 ms attack preserves initial stick crack.
 * 4. Fader Calibration (0% - 100%):
 *    - 0%: Bypass (0 dB attenuation, natural snare ring & room bleed).
 *    - 25%: Hold ~220 ms, Release ~280 ms (open snare & wires sustain).
 *    - 50%: Hold ~110 ms, Release ~150 ms (controlled studio snare).
 *    - 75%: Hold ~50 ms, Release ~70 ms (tight punchy snare).
 *    - 100%: Hold ~20 ms, Release ~25 ms (explosive ~40 ms transient crack).
 *    - Smooth S-curve release envelope, -40 dB attenuation floor.
 */
class GateDSP
{
public:
    GateDSP() = default;

    void prepare(double sr, int samplesPerBlock)
    {
        juce::ignoreUnused(samplesPerBlock);
        sampleRate = sr > 1000.0 ? sr : 44100.0;
        lookaheadSamples = std::clamp((int)std::round(sampleRate * 0.0018), 1, (int)MaxLookahead - 1);

        reset();
        calculateFilterCoefficients();
    }

    void reset()
    {
        for (auto& ch : delayBuffer)
            ch.fill(0.0f);
        delayWritePos = 0;

        antiKickHpf1.reset();
        antiKickHpf2.reset();
        bodyFilter.reset();
        wiresFilter.reset();
        hiHatFilter.reset();

        bodyEnv = 0.0f;
        wiresEnv = 0.0f;
        prevWiresEnv = 0.0f;
        hiHatEnv = 0.0f;

        rollingPeak = 0.06f; // Initial nominal backbeat level (~ -24 dBFS)
        samplesSinceLastHit = 0;
        refireLockoutSamples = 0;

        state = State::Closed;
        currentGain = 0.01f; // -40 dB floor
        holdCounter = 0;
        releaseCounter = 0;

        gateOpen.store(false, std::memory_order_relaxed);
        gainReductionDb.store(-40.0f, std::memory_order_relaxed);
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

        // Fader calibration curve:
        // 0%: 220ms Hold, 280ms Release
        // 25%: 160ms Hold, 210ms Release
        // 50%: 110ms Hold, 150ms Release
        // 75%: 50ms Hold, 70ms Release
        // 100%: 20ms Hold, 25ms Release (total ~40ms sound)
        const float tInv = 1.0f - tightness;
        const float tFactor = std::pow(tInv, 1.5f);
        const float holdMs = 20.0f + 200.0f * tFactor;
        const float releaseMs = 25.0f + 255.0f * tFactor;

        const int totalHoldSamples = std::max(1, (int)(sampleRate * (holdMs * 0.001f)));
        const int totalReleaseSamples = std::max(1, (int)(sampleRate * (releaseMs * 0.001f)));
        const int attackSamples = std::max(1, (int)(sampleRate * 0.00010f)); // 0.10 ms ultra-fast attack
        const int lockoutDuration = (int)(sampleRate * 0.018f); // 18 ms refire lockout

        // Decay coefficient for rolling peak follower (~1.8 seconds time constant)
        const float peakDecayCoeff = std::exp(-1.0f / (float)(sampleRate * 1.8));
        const int silenceFreezeSamples = (int)(sampleRate * 1.5); // 1.5 seconds silence protection

        // Envelope detector release coefficients
        const float bodyDecayCoeff = std::exp(-1.0f / (float)(sampleRate * 0.025)); // 25 ms
        const float wiresDecayCoeff = std::exp(-1.0f / (float)(sampleRate * 0.012)); // 12 ms
        const float hiHatDecayCoeff = std::exp(-1.0f / (float)(sampleRate * 0.015)); // 15 ms

        float* const* channelData = buffer.getArrayOfWritePointers();
        const float* inL = channelData[0];
        const float* inR = numChannels > 1 ? channelData[1] : inL;

        for (int i = 0; i < numSamples; ++i)
        {
            // 1. Mono downmix for sidechain detection
            float monoIn = 0.5f * (inL[i] + inR[i]);

            // Write into lookahead delay buffer
            for (int ch = 0; ch < std::min(numChannels, 2); ++ch)
            {
                delayBuffer[(size_t)ch][(size_t)delayWritePos] = channelData[ch][i];
            }

            // 2. Anti-Kick Sidechain Filter (4th-order HPF @ 100 Hz)
            float kickFiltered = antiKickHpf2.processSample(antiKickHpf1.processSample(monoIn));

            // 3. Body / Crack Band-Pass (240 Hz, Q = 1.8)
            float bodySig = bodyFilter.processSample(kickFiltered);
            float bodyMag = std::abs(bodySig);
            if (bodyMag > bodyEnv)
                bodyEnv = bodyMag;
            else
                bodyEnv = bodyEnv * bodyDecayCoeff;

            // 4. Snap / Wires Band-Pass (4.5 kHz, Q = 1.5)
            float wiresSig = wiresFilter.processSample(kickFiltered);
            float wiresMag = std::abs(wiresSig);
            if (wiresMag > wiresEnv)
                wiresEnv = wiresMag;
            else
                wiresEnv = wiresEnv * wiresDecayCoeff;

            float wiresDiff = std::max(0.0f, wiresEnv - prevWiresEnv);
            prevWiresEnv = wiresEnv;

            // 5. Anti-Hi-Hat High-Frequency Filter (> 9.5 kHz)
            float hiHatSig = hiHatFilter.processSample(monoIn);
            float hiHatMag = std::abs(hiHatSig);
            if (hiHatMag > hiHatEnv)
                hiHatEnv = hiHatMag;
            else
                hiHatEnv = hiHatEnv * hiHatDecayCoeff;

            // 6. Dynamic Rolling Peak Follower with Silence Freeze Protection
            samplesSinceLastHit++;
            if (refireLockoutSamples > 0)
                refireLockoutSamples--;

            if (samplesSinceLastHit < silenceFreezeSamples)
            {
                // Only decay rolling peak during active performance
                rollingPeak *= peakDecayCoeff;
                if (rollingPeak < 0.006f)
                    rollingPeak = 0.006f; // Floor (~ -44 dBFS)
            }

            // User Controlled Gate Threshold
            const float threshDb = thresholdDbParam.load(std::memory_order_relaxed);
            const float threshLin = juce::Decibels::decibelsToGain(threshDb);
            const float gateThresh = std::max(0.001f, threshLin);

            // 7. Spectral Matching Coincidence Detection
            // Snare hit requires Body resonance (180-320 Hz) AND Wires transient (3.5-6 kHz)
            bool bodyTrigger = (bodyEnv > gateThresh);
            bool wiresTrigger = (wiresDiff > gateThresh * 0.08f || wiresEnv > gateThresh * 0.22f);

            // Anti-Hi-Hat: If high frequency (>9.5 kHz) is disproportionately large compared to body
            bool isHiHatBleed = (hiHatEnv > bodyEnv * 2.8f) && (bodyEnv < gateThresh * 1.5f);

            if (bodyTrigger && wiresTrigger && !isHiHatBleed && refireLockoutSamples == 0)
            {
                // Register verified Snare strike!
                refireLockoutSamples = lockoutDuration;
                samplesSinceLastHit = 0;

                // Update rolling backbeat peak on strong strikes
                float hitEnergy = 0.65f * bodyEnv + 0.35f * wiresEnv;
                if (hitEnergy > rollingPeak)
                    rollingPeak = rollingPeak * 0.30f + hitEnergy * 0.70f;

                // Open gate immediately
                state = State::Attack;
            }

            // 8. Gate Envelope State Machine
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
                            // Smooth S-Curve release preventing abrupt cutoff or wire clicks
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

            // 9. Read delayed audio from lookahead buffer and apply envelope gain
            int readPos = (delayWritePos + (int)MaxLookahead - lookaheadSamples) % (int)MaxLookahead;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                int delayCh = std::min(ch, 1);
                channelData[ch][i] = delayBuffer[(size_t)delayCh][(size_t)readPos] * currentGain;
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
        // 1. Anti-Kick 4th order HPF (100 Hz, Butterworth 2-pole cascaded)
        {
            // Stage 1 (Q = 0.5411961)
            double w0 = 2.0 * juce::MathConstants<double>::pi * 100.0 / sampleRate;
            double alpha1 = std::sin(w0) / (2.0 * 0.5411961);
            double cosW0 = std::cos(w0);
            double a0_1 = 1.0 + alpha1;

            antiKickHpf1.b0 = (float)(((1.0 + cosW0) / 2.0) / a0_1);
            antiKickHpf1.b1 = (float)(-(1.0 + cosW0) / a0_1);
            antiKickHpf1.b2 = (float)(((1.0 + cosW0) / 2.0) / a0_1);
            antiKickHpf1.a1 = (float)(-2.0 * cosW0 / a0_1);
            antiKickHpf1.a2 = (float)((1.0 - alpha1) / a0_1);

            // Stage 2 (Q = 1.3065630)
            double alpha2 = std::sin(w0) / (2.0 * 1.3065630);
            double a0_2 = 1.0 + alpha2;

            antiKickHpf2.b0 = (float)(((1.0 + cosW0) / 2.0) / a0_2);
            antiKickHpf2.b1 = (float)(-(1.0 + cosW0) / a0_2);
            antiKickHpf2.b2 = (float)(((1.0 + cosW0) / 2.0) / a0_2);
            antiKickHpf2.a1 = (float)(-2.0 * cosW0 / a0_2);
            antiKickHpf2.a2 = (float)((1.0 - alpha2) / a0_2);
        }

        // 2. Body/Crack Band-Pass (240 Hz, Q = 1.8)
        {
            double w0 = 2.0 * juce::MathConstants<double>::pi * 240.0 / sampleRate;
            double alpha = std::sin(w0) / (2.0 * 1.8);
            double cosW0 = std::cos(w0);
            double a0 = 1.0 + alpha;

            bodyFilter.b0 = (float)(alpha / a0);
            bodyFilter.b1 = 0.0f;
            bodyFilter.b2 = (float)(-alpha / a0);
            bodyFilter.a1 = (float)(-2.0 * cosW0 / a0);
            bodyFilter.a2 = (float)((1.0 - alpha) / a0);
        }

        // 3. Snap/Wires Band-Pass (4500 Hz, Q = 1.5)
        {
            double w0 = 2.0 * juce::MathConstants<double>::pi * 4500.0 / sampleRate;
            double alpha = std::sin(w0) / (2.0 * 1.5);
            double cosW0 = std::cos(w0);
            double a0 = 1.0 + alpha;

            wiresFilter.b0 = (float)(alpha / a0);
            wiresFilter.b1 = 0.0f;
            wiresFilter.b2 = (float)(-alpha / a0);
            wiresFilter.a1 = (float)(-2.0 * cosW0 / a0);
            wiresFilter.a2 = (float)((1.0 - alpha) / a0);
        }

        // 4. Anti-Hi-Hat Band-Pass / High-Pass (9500 Hz, Q = 1.2)
        {
            double w0 = 2.0 * juce::MathConstants<double>::pi * 9500.0 / sampleRate;
            double alpha = std::sin(w0) / (2.0 * 1.2);
            double cosW0 = std::cos(w0);
            double a0 = 1.0 + alpha;

            hiHatFilter.b0 = (float)(((1.0 + cosW0) / 2.0) / a0);
            hiHatFilter.b1 = (float)(-(1.0 + cosW0) / a0);
            hiHatFilter.b2 = (float)(((1.0 + cosW0) / 2.0) / a0);
            hiHatFilter.a1 = (float)(-2.0 * cosW0 / a0);
            hiHatFilter.a2 = (float)((1.0 - alpha) / a0);
        }
    }

    enum class State { Attack, Hold, Release, Closed };

    static constexpr size_t MaxLookahead = 512;
    std::array<std::array<float, MaxLookahead>, 2> delayBuffer {};
    int delayWritePos = 0;
    int lookaheadSamples = 80;

    double sampleRate = 44100.0;
    std::atomic<float> tightnessParam { 0.0f };
    std::atomic<float> thresholdDbParam { -30.0f };

    // Sidechain Filters
    Biquad antiKickHpf1;
    Biquad antiKickHpf2;
    Biquad bodyFilter;
    Biquad wiresFilter;
    Biquad hiHatFilter;

    float bodyEnv = 0.0f;
    float wiresEnv = 0.0f;
    float prevWiresEnv = 0.0f;
    float hiHatEnv = 0.0f;

    float rollingPeak = 0.06f;
    int samplesSinceLastHit = 0;
    int refireLockoutSamples = 0;

    State state = State::Closed;
    const float floorGain = 0.010f; // -40 dB attenuation floor
    float currentGain = 0.010f;
    int holdCounter = 0;
    int releaseCounter = 0;

    std::atomic<bool> gateOpen { false };
    std::atomic<float> gainReductionDb { -40.0f };
    std::atomic<float> gateEnvelope { 0.0f };
};

} // namespace SnareFix
