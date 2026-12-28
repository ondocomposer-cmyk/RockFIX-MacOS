#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace TomFix
{

/**
 * CompressorDSP: Vintage FET Tom Compressor (1176 Character tailored for Rack & Floor Toms)
 *
 * Characteristics:
 * - 15.0 ms Attack: Preserves both stick transient click AND the full 70-150 Hz tom fundamental
 *   body period (7-14 ms) intact before compression clamps down, keeping the tom huge and punchy.
 * - 90 Hz Sidechain HPF: 1-pole highpass filter preventing sub-resonance from pumping the compressor.
 * - PUNCH: Direct command of target Gain Reduction (0.0 dB to 6.0 dB GR).
 * - ENERGY: Continuous control of FET release time from 350 ms (natural resonant shell decay)
 *   down to 35 ms (aggressive tight punch).
 * - Closed-Loop Auto-Trim Tracking: Calibrates threshold dynamically to match drum dynamics.
 * - Dynamic True Loudness Auto-Makeup Matcher: Dual RMS envelope tracking maintains identical perceived
 *   loudness as PUNCH increases.
 */
class CompressorDSP
{
public:
    CompressorDSP() = default;

    void prepare(double sr, int /*samplesPerBlock*/)
    {
        sampleRate = sr > 0.0 ? sr : 44100.0;

        // Strictly 15.0 ms attack for toms: let the entire fundamental cycle pass through untouched
        attackCoeff = 1.0f - std::exp(-1.0f / (0.015f * (float)sampleRate));

        // Peak tracker decay rates
        tomPeakDecay = std::exp(-1.0f / (1.50f * (float)sampleRate));
        hitGrDecay   = std::exp(-1.0f / (1.00f * (float)sampleRate));

        // Sidechain HPF (90 Hz 1-pole highpass)
        scHpfCoeff = std::exp(-2.0f * juce::MathConstants<float>::pi * 90.0f / (float)sampleRate);

        // Loudness auto-makeup energy tracker coefficients
        loudnessAttCoeff = 1.0f - std::exp(-1.0f / (0.005f * (float)sampleRate));
        loudnessRelCoeff = std::exp(-1.0f / (0.350f * (float)sampleRate));

        // 15 ms parameter smoothing
        smoothRatio.reset(sampleRate, 0.015);
        smoothAttackMs.reset(sampleRate, 0.015);
        smoothReleaseMs.reset(sampleRate, 0.015);
        smoothTargetGR.reset(sampleRate, 0.015);
        smoothDrive.reset(sampleRate, 0.015);

        setStyle(1); // Default: PUNCHY
        smoothRatio.setCurrentAndTargetValue(targetRatio);
        smoothAttackMs.setCurrentAndTargetValue(targetAttackMs);
        smoothReleaseMs.setCurrentAndTargetValue(targetReleaseMs);
        smoothTargetGR.setCurrentAndTargetValue(targetGRDbValue);
        smoothDrive.setCurrentAndTargetValue(targetDrive);

        reset();
    }

    void reset()
    {
        currentEnvelopeDb = 0.0f;
        scHpfState[0] = scHpfState[1] = 0.0f;

        tomPeakTracker = 0.05f; // nominal start at -26 dBFS
        smoothedTomPeakDb = -26.0f;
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
        currentStyleIdx = std::clamp(styleIdx, 0, 3);
        switch (currentStyleIdx)
        {
            case 0: // NATURAL: Ratio 3:1, Attack 40 ms, Release 180 ms, Target GR ~2.5 dB, Sat 0.05
                targetRatio = 3.0f;
                targetAttackMs = 40.0f;
                targetReleaseMs = 180.0f;
                targetGRDbValue = 2.5f;
                targetDrive = 0.05f;
                break;
            case 1: // PUNCHY: Ratio 4:1, Attack 25 ms, Release 80 ms, Target GR ~4.5 dB, Sat 0.12
                targetRatio = 4.0f;
                targetAttackMs = 25.0f;
                targetReleaseMs = 80.0f;
                targetGRDbValue = 4.5f;
                targetDrive = 0.12f;
                break;
            case 2: // THUNDER: Ratio 4:1, Attack 18 ms, Release 130 ms, Target GR ~5.5 dB, Sat 0.20
                targetRatio = 4.0f;
                targetAttackMs = 18.0f;
                targetReleaseMs = 130.0f;
                targetGRDbValue = 5.5f;
                targetDrive = 0.20f;
                break;
            case 3: // TIGHT: Ratio 6:1, Attack 10 ms, Release 50 ms, Target GR ~6.0 dB, Sat 0.15
                targetRatio = 6.0f;
                targetAttackMs = 10.0f;
                targetReleaseMs = 50.0f;
                targetGRDbValue = 6.0f;
                targetDrive = 0.15f;
                break;
        }
        smoothRatio.setTargetValue(targetRatio);
        smoothAttackMs.setTargetValue(targetAttackMs);
        smoothReleaseMs.setTargetValue(targetReleaseMs);
        smoothTargetGR.setTargetValue(targetGRDbValue);
        smoothDrive.setTargetValue(targetDrive);
        useStyleMode = true;
    }

    void setParameters(float punchAmountNorm, float energyAmountNorm)
    {
        targetPunch  = juce::jlimit(0.0f, 1.0f, punchAmountNorm);
        targetEnergy = juce::jlimit(0.0f, 1.0f, energyAmountNorm);
        useStyleMode = false;
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        // Dynamic Style vs Manual Parameters
        float targetGR = 0.0f;
        float ratio = 4.0f;
        float currentDrive = 0.0f;

        if (useStyleMode)
        {
            ratio = smoothRatio.getNextValue();
            float attMs = smoothAttackMs.getNextValue();
            float relMs = smoothReleaseMs.getNextValue();
            targetGR = smoothTargetGR.getNextValue();
            currentDrive = smoothDrive.getNextValue();

            attackCoeff = 1.0f - std::exp(-1.0f / (std::max(0.0004f, attMs * 0.001f) * (float)sampleRate));
            releaseCoeff = 1.0f - std::exp(-1.0f / (std::max(0.010f, relMs * 0.001f) * (float)sampleRate));
        }
        else
        {
            currentPunch  = currentPunch  * 0.85f + targetPunch  * 0.15f;
            currentEnergy = currentEnergy * 0.85f + targetEnergy * 0.15f;
            targetGR = 6.0f * currentPunch;
            currentDrive = 0.06f * currentPunch;

            if (targetGR < 0.01f)
            {
                float blockSec = (float)numSamples / (float)sampleRate;
                float decayFactor = std::exp(-blockSec / 0.15f);
                currentGRDbSmooth *= decayFactor;
                gainReductionDbMeter.store(currentGRDbSmooth, std::memory_order_relaxed);
                compActivityMeter.store(0.0f, std::memory_order_relaxed);
                currentEnvelopeDb = 0.0f;
                return;
            }

            const float releaseSec = 0.350f * std::pow(0.10f, currentEnergy);
            releaseCoeff = 1.0f - std::exp(-1.0f / (std::max(0.035f, releaseSec) * (float)sampleRate));
            attackCoeff = 1.0f - std::exp(-1.0f / (0.015f * (float)sampleRate));
        }

        const float slope = 1.0f - (1.0f / std::max(1.1f, ratio));
        const float halfKnee = 1.0f; // 2 dB soft-knee (±1 dB)

        float* channelData[2] = {
            buffer.getWritePointer(0),
            numChannels > 1 ? buffer.getWritePointer(1) : buffer.getWritePointer(0)
        };

        float blockMaxGR = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float inL = channelData[0][i];
            float inR = channelData[1][i];

            // 1. Sidechain HPF (90 Hz, 6 dB/oct)
            // Removes low-end sub-rumble below 90 Hz so the fundamental shell resonance doesn't over-pump
            scHpfState[0] = scHpfCoeff * scHpfState[0] + (1.0f - scHpfCoeff) * inL;
            scHpfState[1] = scHpfCoeff * scHpfState[1] + (1.0f - scHpfCoeff) * inR;

            float scL = inL - scHpfState[0];
            float scR = inR - scHpfState[1];
            float scLevel = std::max(std::abs(scL), std::abs(scR));

            // 2. Adaptive Tom Hit Peak Tracker
            if (scLevel > tomPeakTracker)
            {
                tomPeakTracker = scLevel; // Instantaneous attack on tom strike
            }
            else
            {
                tomPeakTracker = tomPeakTracker * tomPeakDecay; // Smooth decay between tom hits
            }

            // Convert tom hit peak to dBFS with safe lower bound
            float tomPeakDb = 20.0f * std::log10(std::max(tomPeakTracker, 0.0001f));
            smoothedTomPeakDb += (tomPeakDb - smoothedTomPeakDb) * 0.0008f;

            // 3. Closed-Loop Auto-Trim Tracking
            if (currentEnvelopeDb > actualHitMaxGR)
                actualHitMaxGR = currentEnvelopeDb;
            else
                actualHitMaxGR = actualHitMaxGR * hitGrDecay;

            // When audio is present, adaptively calibrate threshold so hits peak at targetGR
            if (smoothedTomPeakDb > -50.0f && targetGR > 0.05f && actualHitMaxGR > 0.1f)
            {
                float grError = targetGR - actualHitMaxGR;
                adaptiveTrimDb += grError * 0.00004f;
                adaptiveTrimDb = juce::jlimit(-4.0f, 4.0f, adaptiveTrimDb);
            }
            else if (targetGR < 0.05f)
            {
                adaptiveTrimDb *= 0.999f;
            }

            // 4. Dynamic Auto-Calibrated Threshold
            float neededDeltaDb = (targetGR / slope);
            float thresholdDb = smoothedTomPeakDb - neededDeltaDb - adaptiveTrimDb;

            // Current sidechain level in dBFS
            float detectorDb = (scLevel > 1e-5f) ? (20.0f * std::log10(scLevel)) : -100.0f;
            float deltaDb = detectorDb - thresholdDb;

            // 5. 4:1 VCA Gain Reduction calculation with 2 dB Soft-Knee
            float targetGRDb = 0.0f;
            if (deltaDb <= -halfKnee)
            {
                targetGRDb = 0.0f;
            }
            else if (deltaDb >= halfKnee)
            {
                targetGRDb = deltaDb * slope;
            }
            else
            {
                float k = deltaDb + halfKnee;
                targetGRDb = (k * k) / (4.0f * halfKnee) * slope;
            }

            targetGRDb = juce::jlimit(0.0f, targetGR * 1.25f + 0.5f, targetGRDb);

            // Ballistics: 15.0 ms attack, variable 35-350 ms release
            if (targetGRDb > currentEnvelopeDb)
                currentEnvelopeDb += (targetGRDb - currentEnvelopeDb) * attackCoeff;
            else
                currentEnvelopeDb += (targetGRDb - currentEnvelopeDb) * releaseCoeff;

            // Linear compression attenuation factor
            float compGainLin = std::pow(10.0f, -currentEnvelopeDb / 20.0f);

            // 6. Apply compression
            float compL = inL * compGainLin;
            float compR = inR * compGainLin;

            // 7. Vintage FET Saturation & Harmonic Warmth
            if (currentDrive > 0.005f)
            {
                float grRatio = currentEnvelopeDb / 6.0f; // 0..1
                float driveAmount = currentDrive * (0.40f + 0.60f * grRatio);

                auto fetShape = [driveAmount](float x) -> float
                {
                    float shaped = x - driveAmount * (x * std::abs(x)) * 0.35f;
                    return std::tanh(shaped * (1.0f + driveAmount)) / (1.0f + driveAmount * 0.5f);
                };

                compL = fetShape(compL);
                compR = fetShape(compR);
            }

            // 8. Transparent True Loudness Auto-Makeup Matcher
            float inEnergy = std::max(std::abs(inL), std::abs(inR));
            float outEnergy = std::max(std::abs(compL), std::abs(compR));

            if (inEnergy > slowInEnv)
                slowInEnv += (inEnergy - slowInEnv) * loudnessAttCoeff;
            else
                slowInEnv *= loudnessRelCoeff;

            if (outEnergy > slowOutEnv)
                slowOutEnv += (outEnergy - slowOutEnv) * loudnessAttCoeff;
            else
                slowOutEnv *= loudnessRelCoeff;

            float makeupTarget = 1.0f;
            if (slowInEnv > 0.004f && slowOutEnv > 0.004f && targetGR > 0.1f)
            {
                float dynamicRatio = slowInEnv / slowOutEnv;
                // Allow compensation within -1.5 dB to +6.5 dB
                makeupTarget = juce::jlimit(0.85f, 2.15f, dynamicRatio);
            }
            else
            {
                // Fallback to calibrated theoretical makeup: targetGR * 0.72 dB
                makeupTarget = std::pow(10.0f, (targetGR * 0.72f) / 20.0f);
            }

            // Smooth makeup gain transitions
            currentMakeupGain += (makeupTarget - currentMakeupGain) * 0.0008f;

            float outL = compL * currentMakeupGain;
            float outR = compR * currentMakeupGain;

            // Safety soft-clipper at -0.3 dBFS
            auto softClip = [](float x) -> float
            {
                const float thresh = 0.965f;
                if (std::abs(x) <= thresh)
                    return x;
                float sign = x > 0.0f ? 1.0f : -1.0f;
                float excess = std::abs(x) - thresh;
                return sign * (thresh + (1.0f - thresh) * std::tanh(excess / (1.0f - thresh)));
            };

            channelData[0][i] = softClip(outL);
            channelData[1][i] = softClip(outR);

            blockMaxGR = std::max(blockMaxGR, currentEnvelopeDb);
        }

        // Telemetry update
        currentGRDbSmooth = currentGRDbSmooth * 0.85f + blockMaxGR * 0.15f;
        gainReductionDbMeter.store(currentGRDbSmooth, std::memory_order_relaxed);
        compActivityMeter.store(std::clamp(blockMaxGR / 6.0f, 0.0f, 1.0f), std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept    { return gainReductionDbMeter.load(std::memory_order_relaxed); }
    float getCompActivityMeter() const noexcept  { return compActivityMeter.load(std::memory_order_relaxed); }
    float getReleaseTimeMs() const noexcept      { return 350.0f * std::pow(0.10f, currentEnergy) * 1000.0f; }

private:
    double sampleRate = 44100.0;

    float currentPunch  = 0.0f;
    float targetPunch   = 0.0f;
    float currentEnergy = 0.5f;
    float targetEnergy  = 0.5f;

    float attackCoeff = 0.05f;
    float releaseCoeff = 0.01f;
    float tomPeakDecay = 0.999f;
    float hitGrDecay = 0.999f;

    float scHpfCoeff = 0.99f;
    float scHpfState[2] { 0.0f, 0.0f };

    float tomPeakTracker = 0.05f;
    float smoothedTomPeakDb = -26.0f;
    float actualHitMaxGR = 0.0f;
    float adaptiveTrimDb = 0.0f;

    float currentEnvelopeDb = 0.0f;

    float loudnessAttCoeff = 0.05f;
    float loudnessRelCoeff = 0.999f;
    float slowInEnv = 0.01f;
    float slowOutEnv = 0.01f;
    float currentMakeupGain = 1.0f;

    // Style Parameters (Zero-Guesswork)
    bool useStyleMode = true;
    int currentStyleIdx = 1;
    float targetRatio = 4.0f;
    float targetAttackMs = 25.0f;
    float targetReleaseMs = 80.0f;
    float targetGRDbValue = 4.5f;
    float targetDrive = 0.12f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothRatio;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothAttackMs;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothReleaseMs;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothTargetGR;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothDrive;

    float currentGRDbSmooth = 0.0f;
    std::atomic<float> gainReductionDbMeter { 0.0f };
    std::atomic<float> compActivityMeter { 0.0f };
};

} // namespace TomFix
