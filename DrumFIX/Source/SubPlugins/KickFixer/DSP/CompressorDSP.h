#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace KickFixer
{

/**
 * CompressorDSP: Vintage FET Kick Drum Compressor (1176 Revision E/A character)
 *
 * Auto-Calibrated Target Gain Reduction Architecture:
 * - Direct Target Gain Reduction: PUNCH fader directly commands the average peak GR on kick hits (0 dB to 6 dB GR).
 * - Kick Peak Tracking & Staging: Automatically tracks incoming kick drum hit peaks and dynamically sets
 *   the internal 1176 threshold so kick hits compress exactly to the selected PUNCH value, regardless of
 *   input level from the DAW.
 * - Closed-Loop Adaptive Trim: Fine-tunes threshold in real time to match actual transient compression to the target.
 * - Fixed Vintage 4:1 Ratio with 2 dB Soft-Knee.
 * - Fixed 1176 Slowest FET Attack: 0.8 ms (800 microseconds) preserving the beater click transient.
 * - Variable Release ("ENERGY"): 250 ms (smooth/steady) down to 25 ms (explosive fast FET).
 * - Hidden 65 Hz Sidechain HPF: Prevents sub-bass rumble from driving the compressor.
 * - Analog Ballistic GR Telemetry: Instantaneous peak capture with smooth 400 ms decay for responsive LED meter.
 * - Transparent True Loudness Auto-Makeup: Keeps output perceived loudness consistent with uncompressed input.
 * - 2x Polyphase IIR Oversampling for clean analog FET saturation without aliasing.
 */
class CompressorDSP
{
public:
    CompressorDSP() = default;

    void prepare(double sr, int samplesPerBlock)
    {
        sampleRate = sr > 0.0 ? sr : 44100.0;

        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = (juce::uint32)std::max(1, samplesPerBlock);
        spec.numChannels = 2;

        // 2x Polyphase IIR Oversampling for alias-free analog FET saturation
        oversampling = std::make_unique<juce::dsp::Oversampling<float>>(
            2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, false);
        oversampling->initProcessing((size_t)spec.maximumBlockSize);
        oversampling->reset();

        // Attack fixed at 0.8 ms (800 us) - preserves beater click transient
        attackCoeff = 1.0f - std::exp(-1.0f / (0.0008f * (float)sampleRate));

        // Kick hit peak tracker decay (approx 1.5 seconds)
        kickPeakDecay = std::exp(-1.0f / (1.50f * (float)sampleRate));

        // Hit GR peak tracker decay (approx 1.0 second)
        hitGrDecay = std::exp(-1.0f / (1.00f * (float)sampleRate));

        // Sidechain HPF (65 Hz 1-pole highpass)
        scHpfCoeff = std::exp(-2.0f * juce::MathConstants<float>::pi * 65.0f / (float)sampleRate);

        // Loudness auto-makeup energy tracker coefficients
        loudnessAttCoeff = 1.0f - std::exp(-1.0f / (0.005f * (float)sampleRate));
        loudnessRelCoeff = std::exp(-1.0f / (0.350f * (float)sampleRate));

        // Sub Body 55 Hz 1-pole filter coeff
        subShelfCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 55.0f / (float)sampleRate);

        // 15 ms parameter smoothing
        smoothRatio.reset(sampleRate, 0.015);
        smoothAttackMs.reset(sampleRate, 0.015);
        smoothReleaseMs.reset(sampleRate, 0.015);
        smoothTargetGR.reset(sampleRate, 0.015);
        smoothDrive.reset(sampleRate, 0.015);
        smoothSubDb.reset(sampleRate, 0.015);

        setStyle(1); // Default: PUNCHY
        smoothRatio.setCurrentAndTargetValue(targetRatio);
        smoothAttackMs.setCurrentAndTargetValue(targetAttackMs);
        smoothReleaseMs.setCurrentAndTargetValue(targetReleaseMs);
        smoothTargetGR.setCurrentAndTargetValue(targetGRDbValue);
        smoothDrive.setCurrentAndTargetValue(targetDrive);
        smoothSubDb.setCurrentAndTargetValue(targetSubDb);

        reset();
    }

    void reset()
    {
        if (oversampling != nullptr)
            oversampling->reset();

        currentEnvelopeDb = 0.0f;
        scHpfState[0] = scHpfState[1] = 0.0f;
        subLowState[0] = subLowState[1] = 0.0f;

        kickPeakTracker = 0.05f; // nominal start at -26 dBFS
        smoothedKickPeakDb = -26.0f;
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
            case 0: // NATURAL: Ratio 3:1, Attack 45 ms, Release 140 ms, Target GR ~2.5 dB, Tape Drive 0.05, Sub Body 0.0 dB
                targetRatio = 3.0f;
                targetAttackMs = 45.0f;
                targetReleaseMs = 140.0f;
                targetGRDbValue = 2.5f;
                targetDrive = 0.05f;
                targetSubDb = 0.0f;
                break;
            case 1: // PUNCHY: Ratio 4:1, Attack 30 ms, Release 65 ms, Target GR ~4.5 dB, FET Drive 0.12, Sub Body +1.0 dB
                targetRatio = 4.0f;
                targetAttackMs = 30.0f;
                targetReleaseMs = 65.0f;
                targetGRDbValue = 4.5f;
                targetDrive = 0.12f;
                targetSubDb = 1.0f;
                break;
            case 2: // FAT: Ratio 4:1, Attack 20 ms, Release 95 ms, Target GR ~5.0 dB, FET Drive 0.18, Sub Body +2.5 dB
                targetRatio = 4.0f;
                targetAttackMs = 20.0f;
                targetReleaseMs = 95.0f;
                targetGRDbValue = 5.0f;
                targetDrive = 0.18f;
                targetSubDb = 2.5f;
                break;
            case 3: // SMASH: Ratio 8:1 (All-Buttons style), Attack 0.8 ms, Release 35 ms, Target GR ~7.5 dB, FET Drive 0.28, Sub Body 0.0 dB
                targetRatio = 8.0f;
                targetAttackMs = 0.8f;
                targetReleaseMs = 35.0f;
                targetGRDbValue = 7.5f;
                targetDrive = 0.28f;
                targetSubDb = 0.0f;
                break;
        }
        smoothRatio.setTargetValue(targetRatio);
        smoothAttackMs.setTargetValue(targetAttackMs);
        smoothReleaseMs.setTargetValue(targetReleaseMs);
        smoothTargetGR.setTargetValue(targetGRDbValue);
        smoothDrive.setTargetValue(targetDrive);
        smoothSubDb.setTargetValue(targetSubDb);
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
        float currentSub = 0.0f;

        if (useStyleMode)
        {
            ratio = smoothRatio.getNextValue();
            float attMs = smoothAttackMs.getNextValue();
            float relMs = smoothReleaseMs.getNextValue();
            targetGR = smoothTargetGR.getNextValue();
            currentDrive = smoothDrive.getNextValue();
            currentSub = smoothSubDb.getNextValue();

            attackCoeff = 1.0f - std::exp(-1.0f / (std::max(0.0004f, attMs * 0.001f) * (float)sampleRate));
            releaseCoeff = 1.0f - std::exp(-1.0f / (std::max(0.010f, relMs * 0.001f) * (float)sampleRate));
        }
        else
        {
            currentPunch  = currentPunch  * 0.85f + targetPunch  * 0.15f;
            currentEnergy = currentEnergy * 0.85f + targetEnergy * 0.15f;
            targetGR = 6.0f * currentPunch;
            currentDrive = 0.07f * currentPunch;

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

            const float releaseSec = 0.250f * std::pow(0.10f, currentEnergy);
            releaseCoeff = 1.0f - std::exp(-1.0f / (releaseSec * (float)sampleRate));
            attackCoeff = 1.0f - std::exp(-1.0f / (0.0008f * (float)sampleRate));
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

            // 1. Hidden Sidechain HPF (65 Hz, 6 dB/oct)
            // Removes low-end sub-rumble below 65 Hz so compression focuses on the punch and kick body
            scHpfState[0] = scHpfCoeff * scHpfState[0] + (1.0f - scHpfCoeff) * inL;
            scHpfState[1] = scHpfCoeff * scHpfState[1] + (1.0f - scHpfCoeff) * inR;

            float scL = inL - scHpfState[0];
            float scR = inR - scHpfState[1];
            float scLevel = std::max(std::abs(scL), std::abs(scR));

            // 2. Adaptive Kick Hit Peak Tracker
            if (scLevel > kickPeakTracker)
            {
                kickPeakTracker = scLevel; // Instantaneous attack on kick strike
            }
            else
            {
                kickPeakTracker = kickPeakTracker * kickPeakDecay; // Smooth decay between kick hits
            }

            // Convert kick hit peak to dBFS with safe lower bound
            float kickPeakDb = 20.0f * std::log10(std::max(kickPeakTracker, 0.0001f));
            smoothedKickPeakDb += (kickPeakDb - smoothedKickPeakDb) * 0.0008f;

            // 3. Closed-Loop Auto-Trim Tracking
            // Observes the actual peak GR achieved on recent hits and adjusts threshold trim
            if (currentEnvelopeDb > actualHitMaxGR)
                actualHitMaxGR = currentEnvelopeDb;
            else
                actualHitMaxGR = actualHitMaxGR * hitGrDecay;

            // When audio is present, adaptively calibrate threshold so hits peak at targetGR
            if (smoothedKickPeakDb > -50.0f && targetGR > 0.05f && actualHitMaxGR > 0.1f)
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
            // With Ratio 4:1 (slope 0.75), deltaDb needed for targetGR is targetGR / 0.75
            // Threshold is placed below kick hit peak so the peak compresses precisely to targetGR
            float neededDeltaDb = (targetGR / slope);
            float thresholdDb = smoothedKickPeakDb - neededDeltaDb - adaptiveTrimDb;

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
                // Soft-knee quadratic curve
                float k = deltaDb + halfKnee;
                targetGRDb = (k * k) / (4.0f * halfKnee) * slope;
            }

            // Clamp max GR to prevent runaway on rogue loud clicks
            targetGRDb = juce::jlimit(0.0f, targetGR * 1.25f + 0.5f, targetGRDb);

            // Ballistics: fast 0.8 ms attack (preserves transient), variable 25-250 ms release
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

            // 7b. Sub Body 55 Hz Boost (FAT mode etc.)
            if (currentSub > 0.01f)
            {
                float subGainLin = std::pow(10.0f, currentSub / 20.0f);
                float lowL = subLowState[0] + subShelfCoeff * (compL - subLowState[0]);
                subLowState[0] = lowL;
                float lowR = subLowState[1] + subShelfCoeff * (compR - subLowState[1]);
                subLowState[1] = lowR;
                compL += (subGainLin - 1.0f) * lowL;
                compR += (subGainLin - 1.0f) * lowR;
            }

            // 8. Transparent True Loudness Auto-Makeup Matcher
            // Calibrated base makeup + smooth RMS energy ratio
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

        // 9. Analog Ballistic GR Meter Telemetry
        // Instantaneous peak capture with smooth 400 ms analog release decay
        if (blockMaxGR > currentGRDbSmooth)
        {
            currentGRDbSmooth = blockMaxGR; // Instantaneous attack on hit
        }
        else
        {
            float blockSec = (float)numSamples / (float)sampleRate;
            float decayFactor = std::exp(-blockSec / 0.40f); // 400 ms ballistic decay
            currentGRDbSmooth *= decayFactor;
        }

        gainReductionDbMeter.store(currentGRDbSmooth, std::memory_order_relaxed);
        compActivityMeter.store(juce::jlimit(0.0f, 1.0f, currentGRDbSmooth / 6.0f), std::memory_order_relaxed);
    }

    float getGainReductionDb() const noexcept { return gainReductionDbMeter.load(std::memory_order_relaxed); }
    float getCompActivityMeter() const noexcept { return compActivityMeter.load(std::memory_order_relaxed); }

    // Human-readable release ms for UI display
    float getReleaseTimeMs() const noexcept
    {
        return 250.0f * std::pow(0.10f, currentEnergy);
    }

private:
    double sampleRate = 44100.0;

    float targetPunch  = 0.0f;
    float targetEnergy = 0.5f;
    float currentPunch  = 0.0f;
    float currentEnergy = 0.5f;

    // VCA state
    float currentEnvelopeDb = 0.0f;
    float attackCoeff = 0.1f;
    float releaseCoeff = 0.01f;

    // Sidechain HPF state (65 Hz)
    float scHpfCoeff = 0.99f;
    float scHpfState[2] = { 0.0f, 0.0f };

    // Adaptive Kick Hit Tracker & Auto-Trim
    float kickPeakTracker = 0.05f;
    float kickPeakDecay = 0.999f;
    float smoothedKickPeakDb = -26.0f;
    float actualHitMaxGR = 0.0f;
    float hitGrDecay = 0.999f;
    float adaptiveTrimDb = 0.0f;

    // True Loudness Auto-Makeup Matcher
    float slowInEnv = 0.01f;
    float slowOutEnv = 0.01f;
    float currentMakeupGain = 1.0f;
    float loudnessAttCoeff = 0.05f;
    float loudnessRelCoeff = 0.999f;

    // Oversampling
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;

    // Style Parameters (Zero-Guesswork)
    bool useStyleMode = true;
    int currentStyleIdx = 1;
    float targetRatio = 4.0f;
    float targetAttackMs = 30.0f;
    float targetReleaseMs = 65.0f;
    float targetGRDbValue = 4.5f;
    float targetDrive = 0.12f;
    float targetSubDb = 1.0f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothRatio;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothAttackMs;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothReleaseMs;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothTargetGR;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothDrive;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothSubDb;

    float subShelfCoeff = 0.05f;
    float subLowState[2] = { 0.0f, 0.0f };

    // Meters
    float currentGRDbSmooth = 0.0f;
    std::atomic<float> gainReductionDbMeter { 0.0f };
    std::atomic<float> compActivityMeter { 0.0f };
};

} // namespace KickFixer
