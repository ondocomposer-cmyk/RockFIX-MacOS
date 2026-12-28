#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include "InterPluginSnareBus.h"
#include "InterPluginSnareHitBus.h"

namespace GuitarFixDSP
{

/**
 * SnareGuitarDuckerDSP: Dynamic 3.9 kHz Sidechain Conflict Ducker for Rhythm Guitars.
 * 
 * Automatically communicates with DrumFIX Snare module via InterPluginSnareBus.
 * When snare transient is detected:
 * - Carves a surgical 3.9 kHz pocket (-4.5 dB max) + transparent -2.0 dB wideband dip.
 * - Ducking duration: strictly hardcoded 20 ms window.
 * - Recovery: ultra-fast 40 ms release, instantly restoring guitar bite without level drop.
 * - Controlled via DUCK fader (0% = disabled, 100% = full -4.5 dB pocket).
 */
class SnareGuitarDuckerDSP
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

    SnareGuitarDuckerDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = sampleRate > 1000.0 ? sampleRate : 44100.0;

        // Attack: 0.5 ms ultra-fast transient onset
        attackCoeff = 1.0f - std::exp(-1.0f / (float)(currentSampleRate * 0.0005));

        // Release: 40 ms fast recovery
        releaseCoeff = 1.0f - std::exp(-1.0f / (float)(currentSampleRate * 0.040));

        // 20 ms hardcoded hold window
        holdWindowSamples = (int)(0.020 * currentSampleRate);

        reset();
    }

    void reset() noexcept
    {
        filterState[0].reset();
        filterState[1].reset();
        currentGrDb = 0.0f;
        currentWidebandGrDb = 0.0f;
        targetGrDb = 0.0f;
        targetWidebandGrDb = 0.0f;
        holdCounter = 0;
        lastSeenHitCounter = 0;
        smoothedGainReductionDb.store(0.0f, std::memory_order_relaxed);
    }

    void setDuckDepthPercent(float percent) noexcept
    {
        duckPercent = std::clamp(percent, 0.0f, 100.0f);
    }

    float getDuckDepthPercent() const noexcept { return duckPercent; }

    bool isSnareConnected() const noexcept
    {
        if (AsanovSound::InterPluginSnareHitBus::getInstance().getHitCount() > 0)
            return true;
        if (snareConnectedFlag.load(std::memory_order_relaxed))
            return true;
        return AsanovSound::InterPluginSnareBus::getInstance().isSnareActive();
    }

    float getCurrentGainReductionDb() const noexcept
    {
        return smoothedGainReductionDb.load(std::memory_order_relaxed);
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        const int numChannels = buffer.getNumChannels();
        if (numSamples == 0 || numChannels == 0)
            return;

        // 1. Pull trigger event from InterPluginSnareHitBus (Zero-Contention Multi-Receiver)
        auto& hitBus = AsanovSound::InterPluginSnareHitBus::getInstance();
        auto& bus = AsanovSound::InterPluginSnareBus::getInstance();
        const bool active = isSnareConnected();
        snareConnectedFlag.store(active, std::memory_order_relaxed);

        float hitVel = 0.0f;
        bool hasHit = hitBus.consumeHitIfUpdated(lastSeenHitCounter, hitVel);

        AsanovSound::SnareTriggerEvent event;
        bus.pullSnareTrigger(event);
        const float peak = std::max(event.peakAmplitude, bus.getLatestPeak());

        if ((hasHit || event.isHit || peak > 0.03162f) && duckPercent > 0.5f)
        {
            float velFactor = hasHit ? std::max(0.4f, hitVel) : 1.0f;
            holdCounter = holdWindowSamples;
            const float depthFactor = (duckPercent * 0.01f) * velFactor;
            targetGrDb = -4.5f * depthFactor;          // Surgical 3.9 kHz notch up to -4.5 dB
            targetWidebandGrDb = -2.0f * depthFactor;  // Wideband soft dip up to -2.0 dB
        }

        // Check if ducking is completely inactive
        if (std::abs(currentGrDb) < 0.01f && holdCounter == 0 && std::abs(targetGrDb) < 0.01f)
        {
            smoothedGainReductionDb.store(0.0f, std::memory_order_relaxed);
            return;
        }

        // 2. Process audio with dynamic ducking envelope
        float maxGrThisBlock = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            if (holdCounter > 0)
            {
                --holdCounter;
                currentGrDb += attackCoeff * (targetGrDb - currentGrDb);
                currentWidebandGrDb += attackCoeff * (targetWidebandGrDb - currentWidebandGrDb);
            }
            else
            {
                currentGrDb += releaseCoeff * (0.0f - currentGrDb);
                currentWidebandGrDb += releaseCoeff * (0.0f - currentWidebandGrDb);
            }

            if (std::abs(currentGrDb) > maxGrThisBlock)
                maxGrThisBlock = std::abs(currentGrDb);

            // Recompute 3.9 kHz dynamic bell filter (updated every 8 samples for high performance)
            if ((i & 7) == 0)
            {
                dynamicBellCoeffs = BiquadCoeffs::makePeak(currentSampleRate, 3900.0f, 1.6f, currentGrDb);
            }

            const float widebandGainLin = std::pow(10.0f, currentWidebandGrDb / 20.0f);

            for (int ch = 0; ch < std::min(numChannels, 2); ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                float s = filterState[ch].process(dynamicBellCoeffs, data[i]);
                data[i] = s * widebandGainLin;
            }
        }

        smoothedGainReductionDb.store(maxGrThisBlock, std::memory_order_relaxed);
    }

private:
    double currentSampleRate = 44100.0;
    float duckPercent = 50.0f; // 0 to 100%

    float attackCoeff = 0.05f;
    float releaseCoeff = 0.005f;
    int holdWindowSamples = 882; // 20 ms at 44.1 kHz
    int holdCounter = 0;

    float currentGrDb = 0.0f;
    float currentWidebandGrDb = 0.0f;
    float targetGrDb = 0.0f;
    float targetWidebandGrDb = 0.0f;

    uint64_t lastSeenHitCounter { 0 };
    BiquadCoeffs dynamicBellCoeffs;
    FilterState filterState[2];

    std::atomic<bool> snareConnectedFlag { false };
    std::atomic<float> smoothedGainReductionDb { 0.0f };

    JUCE_DECLARE_NON_COPYABLE(SnareGuitarDuckerDSP)
};

} // namespace GuitarFixDSP
