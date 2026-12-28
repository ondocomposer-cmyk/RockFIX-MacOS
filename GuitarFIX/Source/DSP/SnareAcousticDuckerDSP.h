#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>
#include "../Common/InterPluginSnareHitBus.h"

namespace GuitarFixDSP
{

/**
 * SnareAcousticDuckerDSP:
 * Zero-UI Transient-Ducking De-Bleeder for Acoustic Guitars.
 * 
 * Automatically polls InterPluginSnareHitBus lock-free singleton.
 * Upon snare transient onset (rimshot / stick hit), ducks 3.2–4.2 kHz band
 * by -3.0 dB for 20 ms, then smoothly recovers over 40 ms.
 * Ensures the snare punch cuts through the mix cleanly without acoustic strumming clashing.
 */
class SnareAcousticDuckerDSP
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

    SnareAcousticDuckerDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = sampleRate > 1000.0 ? sampleRate : 44100.0;

        // Attack: 0.5 ms ultra-fast transient onset
        attackCoeff = 1.0f - std::exp(-1.0f / (float)(currentSampleRate * 0.0005));

        // Release: 40 ms fast recovery
        releaseCoeff = 1.0f - std::exp(-1.0f / (float)(currentSampleRate * 0.040));

        // 20 ms hold window
        holdWindowSamples = (int)(0.020 * currentSampleRate);

        reset();
    }

    void reset()
    {
        filterStateL.reset();
        filterStateR.reset();
        currentDuckAmount = 0.0f;
        targetDuckAmount = 0.0f;
        holdSampleCounter = 0;
        lastSeenCounter = 0;
        currentGrDb = 0.0f;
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
        return false;
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples) noexcept
    {
        if (numSamples <= 0)
            return;

        auto& snareBus = AsanovSound::InterPluginSnareHitBus::getInstance();

        float hitVel = 0.0f;
        if (snareBus.consumeHitIfUpdated(lastSeenCounter, hitVel))
        {
            // Velocity scales ducking target
            float depth = std::max(0.4f, hitVel);
            targetDuckAmount = depth * (duckPercent * 0.01f);
            holdSampleCounter = holdWindowSamples;
        }

        const int numChannels = buffer.getNumChannels();
        float* chL = buffer.getWritePointer(0);
        float* chR = (numChannels > 1) ? buffer.getWritePointer(1) : chL;

        const float maxCutDb = -6.0f; // Max -6.0 dB dip at 100% duck depth
        constexpr float kCenterFreq = 3800.0f; // 3.8 kHz collision center
        constexpr float kQ = 1.8f;

        for (int i = 0; i < numSamples; ++i)
        {
            if (holdSampleCounter > 0)
            {
                --holdSampleCounter;
                // Attack phase towards target
                currentDuckAmount += attackCoeff * (targetDuckAmount - currentDuckAmount);
            }
            else
            {
                // Release phase back to 0.0
                currentDuckAmount += releaseCoeff * (0.0f - currentDuckAmount);
            }

            const float activeCutDb = currentDuckAmount * maxCutDb;
            currentGrDb = -activeCutDb;

            if (std::abs(activeCutDb) > 0.05f)
            {
                auto coeffs = BiquadCoeffs::makePeak(currentSampleRate, kCenterFreq, kQ, activeCutDb);
                chL[i] = filterStateL.process(coeffs, chL[i]);
                if (numChannels > 1)
                    chR[i] = filterStateR.process(coeffs, chR[i]);
            }
            else
            {
                filterStateL.reset();
                filterStateR.reset();
            }
        }
    }

    float getCurrentGainReductionDb() const noexcept { return currentGrDb; }

private:
    double currentSampleRate = 44100.0;
    float attackCoeff = 0.1f;
    float releaseCoeff = 0.01f;
    int holdWindowSamples = 882; // 20 ms @ 44.1 kHz
    int holdSampleCounter = 0;

    float duckPercent = 50.0f;
    uint64_t lastSeenCounter = 0;
    float currentDuckAmount = 0.0f;
    float targetDuckAmount = 0.0f;
    float currentGrDb = 0.0f;

    FilterState filterStateL;
    FilterState filterStateR;
};

} // namespace GuitarFixDSP
