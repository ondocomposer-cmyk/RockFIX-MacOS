#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * BassCompressorDSP: Zero-Guesswork Multi-Style Studio VCA/FET Bass Compressor
 *
 * Styles:
 * 0: NATURAL (Живой)   - Ratio 3:1, Atk 25ms, Rel 140ms, Target GR ~2.8 dB, FET Harmonics 0%
 * 1: PUNCHY (Пробивной)- Ratio 4:1, Atk 20ms, Rel 85ms,  Target GR ~5.2 dB, FET Harmonics 15% (Default)
 * 2: SOLID (Монолит)   - Ratio 5:1, Atk 12ms, Rel 65ms,  Target GR ~7.5 dB, FET Harmonics 25%
 * 3: SMASH (Бетон)     - Ratio 8:1, Atk 6ms,  Rel 50ms,  Target GR ~9.8 dB, FET Harmonics 40% + Soft-Knee
 *
 * All styles feature:
 * - 15 ms smooth click-free parameter interpolation (juce::SmoothedValue)
 * - Auto-Makeup Gain matching target compression slope for consistent loudness
 * - 75 Hz 12 dB/oct Sidechain HPF (2nd order Butterworth)
 * - Lock-free atomic GR telemetry for UI
 * - Zero heap allocations in real-time process block
 */
class BassCompressorDSP
{
public:
    BassCompressorDSP() = default;

    void prepare(double sr, int /*samplesPerBlock*/)
    {
        sampleRate = sr > 0.0 ? sr : 44100.0;

        // Initialize 15 ms smoothers
        const double rampSec = 0.015;
        smoothRatio.reset(sampleRate, rampSec);
        smoothAttackSec.reset(sampleRate, rampSec);
        smoothReleaseSec.reset(sampleRate, rampSec);
        smoothTargetGR.reset(sampleRate, rampSec);
        smoothFetHarmonics.reset(sampleRate, rampSec);
        smoothKnee.reset(sampleRate, rampSec);

        // Peak tracker decay rates (adaptive auto-threshold calibrated to bass signal)
        bassPeakDecay = std::exp(-1.0f / (1.80f * (float)sampleRate));
        hitGrDecay    = std::exp(-1.0f / (1.20f * (float)sampleRate));

        // Setup 75 Hz 12 dB/oct Butterworth HPF for Sidechain detector
        setupSidechainHpf();

        setStyle(currentStyleIndex, true);
        reset();
    }

    void reset()
    {
        currentEnvelopeDb = 0.0f;
        scH1[0] = scH1[1] = 0.0f;
        scH2[0] = scH2[1] = 0.0f;

        bassPeakTracker = 0.05f; // nominal start at -26 dBFS
        smoothedBassPeakDb = -26.0f;
        actualHitMaxGR = 0.0f;
        adaptiveTrimDb = 0.0f;

        currentGRDbSmooth = 0.0f;
        gainReductionDbMeter.store(0.0f, std::memory_order_relaxed);
    }

    /**
     * Set active style (0: Natural, 1: Punchy, 2: Solid, 3: Smash)
     */
    void setStyle(int styleIdx, bool forceImmediate = false)
    {
        currentStyleIndex = std::clamp(styleIdx, 0, 3);

        float targetRatio = 4.0f;
        float targetAtk   = 0.020f;
        float targetRel   = 0.085f;
        float targetGR    = 5.2f;
        float targetHarm  = 0.15f;
        float targetKnee  = 2.5f;

        switch (currentStyleIndex)
        {
            case 0: // NATURAL (Ratio 3:1, Atk 25ms, Rel 140ms, Target GR ~2.8dB, FET 0%)
                targetRatio = 3.0f;
                targetAtk   = 0.025f;
                targetRel   = 0.140f;
                targetGR    = 2.8f;
                targetHarm  = 0.0f;
                targetKnee  = 2.0f;
                break;

            case 1: // PUNCHY (Ratio 4:1, Atk 20ms, Rel 85ms, Target GR ~5.2dB, FET 15%) [Default]
                targetRatio = 4.0f;
                targetAtk   = 0.020f;
                targetRel   = 0.085f;
                targetGR    = 5.2f;
                targetHarm  = 0.15f;
                targetKnee  = 2.5f;
                break;

            case 2: // SOLID (Ratio 5:1, Atk 12ms, Rel 65ms, Target GR ~7.5dB, FET 25%)
                targetRatio = 5.0f;
                targetAtk   = 0.012f;
                targetRel   = 0.065f;
                targetGR    = 7.5f;
                targetHarm  = 0.25f;
                targetKnee  = 3.0f;
                break;

            case 3: // SMASH (Ratio 8:1, Atk 6ms, Rel 50ms, Target GR ~9.8dB, FET 40%, Soft-Knee)
                targetRatio = 8.0f;
                targetAtk   = 0.006f;
                targetRel   = 0.050f;
                targetGR    = 9.8f;
                targetHarm  = 0.40f;
                targetKnee  = 4.0f;
                break;
        }

        if (forceImmediate)
        {
            smoothRatio.setCurrentAndTargetValue(targetRatio);
            smoothAttackSec.setCurrentAndTargetValue(targetAtk);
            smoothReleaseSec.setCurrentAndTargetValue(targetRel);
            smoothTargetGR.setCurrentAndTargetValue(targetGR);
            smoothFetHarmonics.setCurrentAndTargetValue(targetHarm);
            smoothKnee.setCurrentAndTargetValue(targetKnee);
        }
        else
        {
            smoothRatio.setTargetValue(targetRatio);
            smoothAttackSec.setTargetValue(targetAtk);
            smoothReleaseSec.setTargetValue(targetRel);
            smoothTargetGR.setTargetValue(targetGR);
            smoothFetHarmonics.setTargetValue(targetHarm);
            smoothKnee.setTargetValue(targetKnee);
        }
    }

    int getStyle() const noexcept { return currentStyleIndex; }

    /** Legacy parameter adapter if called */
    void setParameters(float densityDb, float /*releaseMs*/ = 85.0f)
    {
        if (densityDb <= 3.0f)
            setStyle(0);
        else if (densityDb <= 6.0f)
            setStyle(1);
        else if (densityDb <= 8.5f)
            setStyle(2);
        else
            setStyle(3);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numChannels == 0 || numSamples == 0)
            return;

        float* channelData[2] = {
            buffer.getWritePointer(0),
            numChannels > 1 ? buffer.getWritePointer(1) : buffer.getWritePointer(0)
        };

        float blockMaxGR = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            const float ratio      = smoothRatio.getNextValue();
            const float attackSec  = smoothAttackSec.getNextValue();
            const float releaseSec = smoothReleaseSec.getNextValue();
            const float targetGR   = smoothTargetGR.getNextValue();
            const float fetHarm    = smoothFetHarmonics.getNextValue();
            const float knee       = smoothKnee.getNextValue();

            const float slope = 1.0f - (1.0f / std::max(1.1f, ratio));
            const float halfKnee = knee * 0.5f;

            const float attackCoeff = 1.0f - std::exp(-1.0f / (std::max(0.001f, attackSec) * (float)sampleRate));
            const float releaseCoeff = 1.0f - std::exp(-1.0f / (std::max(0.010f, releaseSec) * (float)sampleRate));

            float inL = channelData[0][i];
            float inR = channelData[1][i];

            // 1. Sidechain 12 dB/oct 75 Hz HPF (Butterworth)
            float scL = processScHpf(inL, 0);
            float scR = processScHpf(inR, 1);
            float scLevel = std::max(std::abs(scL), std::abs(scR));

            // 2. Adaptive Bass Peak Tracker
            if (scLevel > bassPeakTracker)
                bassPeakTracker = scLevel;
            else
                bassPeakTracker = bassPeakTracker * bassPeakDecay;

            float bassPeakDb = 20.0f * std::log10(std::max(bassPeakTracker, 0.0001f));
            smoothedBassPeakDb += (bassPeakDb - smoothedBassPeakDb) * 0.0006f;

            // 3. Adaptive auto-trim to match commanded target GR
            if (currentEnvelopeDb > actualHitMaxGR)
                actualHitMaxGR = currentEnvelopeDb;
            else
                actualHitMaxGR = actualHitMaxGR * hitGrDecay;

            if (smoothedBassPeakDb > -55.0f && targetGR > 0.05f && actualHitMaxGR > 0.1f)
            {
                float grError = targetGR - actualHitMaxGR;
                adaptiveTrimDb += grError * 0.00003f;
                adaptiveTrimDb = juce::jlimit(-6.0f, 6.0f, adaptiveTrimDb);
            }

            // 4. Threshold calculation
            float neededDeltaDb = targetGR / slope;
            float thresholdDb = smoothedBassPeakDb - neededDeltaDb - adaptiveTrimDb;

            // 5. Detector level & Gain Reduction
            float detectorDb = (scLevel > 1e-5f) ? (20.0f * std::log10(scLevel)) : -100.0f;
            float deltaDb = detectorDb - thresholdDb;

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

            targetGRDb = juce::jlimit(0.0f, targetGR * 1.35f + 1.0f, targetGRDb);

            // Ballistics
            if (targetGRDb > currentEnvelopeDb)
                currentEnvelopeDb += (targetGRDb - currentEnvelopeDb) * attackCoeff;
            else
                currentEnvelopeDb += (targetGRDb - currentEnvelopeDb) * releaseCoeff;

            if (currentEnvelopeDb > blockMaxGR)
                blockMaxGR = currentEnvelopeDb;

            // 6. Apply Compression with Auto-Makeup Gain:
            // Net gain on peaks = -currentEnvelopeDb * (1.0f - slope)
            // Soft and sustaining passages are leveled up seamlessly!
            float netGainDb = -currentEnvelopeDb * (1.0f - slope);
            float netGainLin = std::pow(10.0f, netGainDb / 20.0f);

            float outL = inL * netGainLin;
            float outR = inR * netGainLin;

            // 7. FET Harmonics (musical mild analog saturation)
            if (fetHarm > 0.001f)
            {
                float drive = 1.0f + fetHarm * 0.8f;
                float satL = std::tanh(outL * drive) / drive;
                float satR = std::tanh(outR * drive) / drive;

                outL = outL * (1.0f - fetHarm * 0.45f) + satL * (fetHarm * 0.45f);
                outR = outR * (1.0f - fetHarm * 0.45f) + satR * (fetHarm * 0.45f);
            }

            channelData[0][i] = outL;
            if (numChannels > 1)
                channelData[1][i] = outR;
        }

        // Smooth meter ballistics (instant attack, decaying envelope)
        if (blockMaxGR > currentGRDbSmooth)
            currentGRDbSmooth = blockMaxGR;
        else
            currentGRDbSmooth += (blockMaxGR - currentGRDbSmooth) * 0.12f;

        gainReductionDbMeter.store(currentGRDbSmooth, std::memory_order_relaxed);
    }

    /** Returns current Gain Reduction in dB (positive value: 0.0 to 12.0 dB) */
    float getGainReductionDb() const
    {
        return gainReductionDbMeter.load(std::memory_order_relaxed);
    }

private:
    void setupSidechainHpf()
    {
        // 2nd order Butterworth Highpass at 75 Hz
        const double cutoff = 75.0;
        const double q = 0.7071067811865475; // 1 / sqrt(2)
        const double w0 = 2.0 * juce::MathConstants<double>::pi * cutoff / sampleRate;
        const double cosW0 = std::cos(w0);
        const double sinW0 = std::sin(w0);
        const double alpha = sinW0 / (2.0 * q);

        const double b0 =  (1.0 + cosW0) / 2.0;
        const double b1 = -(1.0 + cosW0);
        const double b2 =  (1.0 + cosW0) / 2.0;
        const double a0 =   1.0 + alpha;
        const double a1 =  -2.0 * cosW0;
        const double a2 =   1.0 - alpha;

        hpfB0 = (float)(b0 / a0);
        hpfB1 = (float)(b1 / a0);
        hpfB2 = (float)(b2 / a0);
        hpfA1 = (float)(a1 / a0);
        hpfA2 = (float)(a2 / a0);
    }

    inline float processScHpf(float in, int ch)
    {
        // Direct Form II Transposed biquad filter
        float out = hpfB0 * in + scH1[ch];
        scH1[ch] = hpfB1 * in - hpfA1 * out + scH2[ch];
        scH2[ch] = hpfB2 * in - hpfA2 * out;
        return out;
    }

    double sampleRate = 44100.0;
    int currentStyleIndex = 1;

    // Smoothed values (15 ms interpolation)
    juce::SmoothedValue<float> smoothRatio { 4.0f };
    juce::SmoothedValue<float> smoothAttackSec { 0.020f };
    juce::SmoothedValue<float> smoothReleaseSec { 0.085f };
    juce::SmoothedValue<float> smoothTargetGR { 5.2f };
    juce::SmoothedValue<float> smoothFetHarmonics { 0.15f };
    juce::SmoothedValue<float> smoothKnee { 2.5f };

    // Sidechain HPF coefficients and state
    float hpfB0 = 1.0f, hpfB1 = 0.0f, hpfB2 = 0.0f;
    float hpfA1 = 0.0f, hpfA2 = 0.0f;
    float scH1[2] = { 0.0f, 0.0f };
    float scH2[2] = { 0.0f, 0.0f };

    // Peak tracking
    float bassPeakTracker = 0.05f;
    float bassPeakDecay = 0.999f;
    float smoothedBassPeakDb = -26.0f;
    float actualHitMaxGR = 0.0f;
    float hitGrDecay = 0.999f;
    float adaptiveTrimDb = 0.0f;

    // Envelope & Metering
    float currentEnvelopeDb = 0.0f;
    float currentGRDbSmooth = 0.0f;
    std::atomic<float> gainReductionDbMeter { 0.0f };
};

} // namespace GuitarFixDSP
