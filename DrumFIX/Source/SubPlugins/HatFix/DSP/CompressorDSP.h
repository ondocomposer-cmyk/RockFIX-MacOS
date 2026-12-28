#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace HatFix
{

/**
 * CompressorDSP: Musical Color Compressor (Cascade 2)
 *
 * Characteristics:
 * 1. Fixed 4:1 Ratio: Smooth musical compression curve
 * 2. Fixed 10.0 ms Attack: DOES NOT blur the stick transient; preserves punch without high-mid grit/fizz
 * 3. Fixed 60.0 ms Release: Musical groove bounce and pumping in tempo with the rhythm
 * 4. Compression Range: Strictly 0.0 dB to 6.0 dB Gain Reduction
 * 5. Analog Color / Saturation: Progressive FET/Console saturation adding pleasant harmonics as GR increases
 * 6. True Loudness Auto-Makeup: Automatically compensates for loudness drop based on integrated RMS/envelope
 */
class CompressorDSP
{
public:
    CompressorDSP() = default;

    void prepare(double sr, int /*samplesPerBlock*/)
    {
        sampleRate = sr > 0.0 ? sr : 44100.0;

        // 1. Fast Attack (1.0 ms) - instant transient capture
        attackCoeff = 1.0f - std::exp(-1.0f / (0.0010f * (float)sampleRate));

        // 2. Fast Release (45.0 ms) - quick recovery without suffocating cymbals
        releaseCoeff = 1.0f - std::exp(-1.0f / (0.0450f * (float)sampleRate));

        // Peak tracker decay rates
        hatPeakDecay = std::exp(-1.0f / (1.20f * (float)sampleRate));

        // Sidechain HPF (150 Hz 1-pole filter)
        scHpfCoeff = std::exp(-2.0f * juce::MathConstants<float>::pi * 150.0f / (float)sampleRate);

        // Loudness auto-makeup energy tracker coefficients
        loudnessAttCoeff = 1.0f - std::exp(-1.0f / (0.005f * (float)sampleRate));
        loudnessRelCoeff = std::exp(-1.0f / (0.250f * (float)sampleRate));

        // 15 ms parameter smoothing
        smoothRatio.reset(sampleRate, 0.015);
        smoothAttackMs.reset(sampleRate, 0.015);
        smoothReleaseMs.reset(sampleRate, 0.015);
        smoothTargetGR.reset(sampleRate, 0.015);
        smoothDrive.reset(sampleRate, 0.015);

        setStyle(1); // Default: CRISP
        smoothRatio.setCurrentAndTargetValue(targetRatio);
        smoothAttackMs.setCurrentAndTargetValue(targetAttackMs);
        smoothReleaseMs.setCurrentAndTargetValue(targetReleaseMs);
        smoothTargetGR.setCurrentAndTargetValue(targetGRDbValue);
        smoothDrive.setCurrentAndTargetValue(targetDrive);

        reset();
    }

    void reset()
    {
        currentEnvelopeDb = -100.0f;
        scHpfState[0] = scHpfState[1] = 0.0f;

        hatPeakTracker = 0.05f;
        smoothedHatPeakDb = -26.0f;
        actualHitMaxGR = 0.0f;
        adaptiveTrimDb = 0.0f;

        slowInEnv = 0.01f;
        slowOutEnv = 0.01f;
        currentMakeupGain = 1.0f;

        currentGRDbSmooth = 0.0f;
        gainReductionDbMeter.store(0.0f, std::memory_order_relaxed);
        compActivityMeter.store(0.0f, std::memory_order_relaxed);
    }

    void setStyle(int styleIdx)
    {
        currentStyleIdx = std::clamp(styleIdx, 0, 2);
        switch (currentStyleIdx)
        {
            case 0: // SMOOTH: Ratio 2:1, Attack 20 ms, Release 100 ms, Target GR ~2.0 dB, Silk 0.10
                targetRatio = 2.0f;
                targetAttackMs = 20.0f;
                targetReleaseMs = 100.0f;
                targetGRDbValue = 2.0f;
                targetDrive = 0.10f;
                break;
            case 1: // CRISP: Ratio 4:1, Attack 12 ms, Release 50 ms, Target GR ~3.5 dB, Silk 0.20
                targetRatio = 4.0f;
                targetAttackMs = 12.0f;
                targetReleaseMs = 50.0f;
                targetGRDbValue = 3.5f;
                targetDrive = 0.20f;
                break;
            case 2: // LOCKED: Ratio 6:1, Attack 5 ms, Release 35 ms, Target GR ~5.0 dB, Silk 0.30
                targetRatio = 6.0f;
                targetAttackMs = 5.0f;
                targetReleaseMs = 35.0f;
                targetGRDbValue = 5.0f;
                targetDrive = 0.30f;
                break;
        }
        smoothRatio.setTargetValue(targetRatio);
        smoothAttackMs.setTargetValue(targetAttackMs);
        smoothReleaseMs.setTargetValue(targetReleaseMs);
        smoothTargetGR.setTargetValue(targetGRDbValue);
        smoothDrive.setTargetValue(targetDrive);
        useStyleMode = true;
    }

    void setParameters(float amountNorm, bool bypassOn)
    {
        targetAmount = std::clamp(amountNorm, 0.0f, 1.0f);
        bypassActive.store(bypassOn, std::memory_order_relaxed);
        useStyleMode = false;
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        if (bypassActive.load(std::memory_order_relaxed))
        {
            gainReductionDbMeter.store(0.0f, std::memory_order_relaxed);
            compActivityMeter.store(0.0f, std::memory_order_relaxed);
            return;
        }

        // Dynamic Style vs Manual Parameters
        float targetGR = 0.0f;
        float ratio = 4.0f;
        float satDrive = 0.0f;

        if (useStyleMode)
        {
            ratio = smoothRatio.getNextValue();
            float attMs = smoothAttackMs.getNextValue();
            float relMs = smoothReleaseMs.getNextValue();
            targetGR = smoothTargetGR.getNextValue();
            satDrive = smoothDrive.getNextValue();

            attackCoeff = 1.0f - std::exp(-1.0f / (std::max(0.0005f, attMs * 0.001f) * (float)sampleRate));
            releaseCoeff = 1.0f - std::exp(-1.0f / (std::max(0.010f, relMs * 0.001f) * (float)sampleRate));
        }
        else
        {
            currentAmount = currentAmount * 0.85f + targetAmount * 0.15f;
            targetGR = 6.0f * currentAmount;
            satDrive = 0.18f * (targetGR / 6.0f);

            if (targetGR < 0.05f)
            {
                float blockSec = (float)numSamples / (float)sampleRate;
                float decayFactor = std::exp(-blockSec / 0.10f);
                currentGRDbSmooth *= decayFactor;
                gainReductionDbMeter.store(currentGRDbSmooth, std::memory_order_relaxed);
                compActivityMeter.store(0.0f, std::memory_order_relaxed);
                currentEnvelopeDb = -100.0f;
                return;
            }

            attackCoeff = 1.0f - std::exp(-1.0f / (0.010f * (float)sampleRate));
            releaseCoeff = 1.0f - std::exp(-1.0f / (0.060f * (float)sampleRate));
        }

        const float* inL = buffer.getReadPointer(0);
        const float* inR = numChannels > 1 ? buffer.getReadPointer(1) : inL;
        float* outL = buffer.getWritePointer(0);
        float* outR = numChannels > 1 ? buffer.getWritePointer(1) : outL;

        // Peak tracking
        float blockMaxIn = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            float peak = std::max(std::abs(inL[i]), std::abs(inR[i]));
            if (peak > blockMaxIn)
                blockMaxIn = peak;
        }

        if (blockMaxIn > hatPeakTracker)
            hatPeakTracker = blockMaxIn;
        else
            hatPeakTracker = hatPeakTracker * std::pow(hatPeakDecay, (float)numSamples);

        hatPeakTracker = std::max(0.001f, hatPeakTracker);
        float instantPeakDb = juce::Decibels::gainToDecibels(hatPeakTracker, -60.0f);
        smoothedHatPeakDb = smoothedHatPeakDb * 0.95f + instantPeakDb * 0.05f;

        const float ratioSlope = 1.0f - (1.0f / std::max(1.1f, ratio));
        float baseThresholdDb = smoothedHatPeakDb - (targetGR / ratioSlope) - 1.0f;
        baseThresholdDb = std::clamp(baseThresholdDb, -60.0f, -4.0f);

        float effectiveThresholdDb = baseThresholdDb - adaptiveTrimDb;

        float maxGRInBlock = 0.0f;
        float sumCompActive = 0.0f;

        constexpr float kneeWidthDb = 4.0f;
        constexpr float halfKnee = kneeWidthDb * 0.5f;

        for (int i = 0; i < numSamples; ++i)
        {
            float scIn = std::max(std::abs(inL[i]), std::abs(inR[i]));

            // Sidechain 150 Hz HPF
            scHpfState[0] = scHpfCoeff * scHpfState[0] + (1.0f - scHpfCoeff) * scIn;
            float scFiltered = std::abs(scIn - scHpfState[0]);
            float scDb = juce::Decibels::gainToDecibels(std::max(1e-5f, scFiltered), -100.0f);

            // Ballistics: Attack 10.0 ms, Release 60.0 ms
            if (scDb > currentEnvelopeDb)
                currentEnvelopeDb += (scDb - currentEnvelopeDb) * attackCoeff;
            else
                currentEnvelopeDb += (scDb - currentEnvelopeDb) * releaseCoeff;

            float overDb = currentEnvelopeDb - effectiveThresholdDb;
            float grDb = 0.0f;

            if (overDb > halfKnee)
            {
                grDb = ratioSlope * overDb;
            }
            else if (overDb > -halfKnee)
            {
                float x = overDb + halfKnee;
                grDb = ratioSlope * (x * x / (2.0f * kneeWidthDb));
            }

            grDb = std::clamp(grDb, 0.0f, 6.0f); // Strictly capped at 6.0 dB GR

            if (grDb > maxGRInBlock)
                maxGRInBlock = grDb;

            if (grDb > 0.5f)
                sumCompActive += 1.0f;

            float compGainLin = juce::Decibels::decibelsToGain(-grDb);

            float cL = inL[i] * compGainLin;
            float cR = inR[i] * compGainLin;

            // Musical Analog Harmonic Saturation (adds pleasant thickness as compression engages)
            if (satDrive > 0.005f)
            {
                cL = std::tanh(cL * (1.0f + satDrive)) / (1.0f + satDrive * 0.7f);
                cR = std::tanh(cR * (1.0f + satDrive)) / (1.0f + satDrive * 0.7f);
            }

            // Dynamic True Loudness Auto-Makeup Matcher
            float inAmp  = std::abs(inL[i]) + std::abs(inR[i]);
            float outAmp = std::abs(cL)     + std::abs(cR);

            slowInEnv  += (inAmp  - slowInEnv)  * (inAmp  > slowInEnv  ? loudnessAttCoeff : (1.0f - loudnessRelCoeff));
            slowOutEnv += (outAmp - slowOutEnv) * (outAmp > slowOutEnv ? loudnessAttCoeff : (1.0f - loudnessRelCoeff));

            float idealMakeup = (slowInEnv + 1e-4f) / (slowOutEnv + 1e-4f);
            idealMakeup = std::clamp(idealMakeup, 1.0f, 2.0f); // up to +6.0 dB

            currentMakeupGain = currentMakeupGain * 0.999f + idealMakeup * 0.001f;

            outL[i] = cL * currentMakeupGain;
            if (numChannels > 1)
                outR[i] = cR * currentMakeupGain;
        }

        // Closed-loop trim convergence
        if (maxGRInBlock > actualHitMaxGR)
            actualHitMaxGR = maxGRInBlock;
        else
            actualHitMaxGR = actualHitMaxGR * 0.99f;

        float grError = targetGR - actualHitMaxGR;
        adaptiveTrimDb += std::clamp(grError * 0.02f, -0.2f, 0.2f);
        adaptiveTrimDb = std::clamp(adaptiveTrimDb, -6.0f, 6.0f);

        currentGRDbSmooth = currentGRDbSmooth * 0.75f + maxGRInBlock * 0.25f;
        gainReductionDbMeter.store(currentGRDbSmooth, std::memory_order_relaxed);

        float activity = sumCompActive / (float)numSamples;
        compActivityMeter.store(activity, std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept { return gainReductionDbMeter.load(std::memory_order_relaxed); }
    float getCompActivity() const noexcept { return compActivityMeter.load(std::memory_order_relaxed); }
    float getMakeupGainDb() const noexcept
    {
        return juce::Decibels::gainToDecibels(std::max(0.001f, currentMakeupGain), -60.0f);
    }

private:
    double sampleRate = 44100.0;

    float attackCoeff = 0.05f;
    float releaseCoeff = 0.001f;
    float hatPeakDecay = 0.999f;
    float scHpfCoeff = 0.98f;
    float scHpfState[2] = { 0.0f, 0.0f };

    float loudnessAttCoeff = 0.05f;
    float loudnessRelCoeff = 0.999f;
    float slowInEnv = 0.01f;
    float slowOutEnv = 0.01f;
    float currentMakeupGain = 1.0f;

    float targetAmount = 0.0f;
    float currentAmount = 0.0f;

    float currentEnvelopeDb = -100.0f;
    float hatPeakTracker = 0.05f;
    float smoothedHatPeakDb = -26.0f;
    float actualHitMaxGR = 0.0f;
    float adaptiveTrimDb = 0.0f;

    // Style Parameters (Zero-Guesswork)
    bool useStyleMode = true;
    int currentStyleIdx = 1;
    float targetRatio = 4.0f;
    float targetAttackMs = 12.0f;
    float targetReleaseMs = 50.0f;
    float targetGRDbValue = 3.5f;
    float targetDrive = 0.20f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothRatio;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothAttackMs;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothReleaseMs;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothTargetGR;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothDrive;

    float currentGRDbSmooth = 0.0f;
    std::atomic<float> gainReductionDbMeter { 0.0f };
    std::atomic<float> compActivityMeter { 0.0f };
    std::atomic<bool>  bypassActive { false };
};

} // namespace HatFix
