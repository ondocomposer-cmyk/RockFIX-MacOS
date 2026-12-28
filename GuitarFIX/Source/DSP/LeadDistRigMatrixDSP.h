#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <algorithm>
#include "../Common/InterPluginLeadBus.h"
#include "AuthenticTubeAndCabEngine.h"

namespace GuitarFixDSP
{

/**
 * NeuralLeadDistDoubler: High-Fidelity Mono-to-Stereo Solo Decorrelator for Lead Distortion.
 * Ring delay 14–18 ms, 3 stages of All-Pass phase rotators (280 Hz, 1.2 kHz, 2.6 kHz),
 * and micro-pitch detuning (+-4 cents via subtle 0.16 Hz LFO).
 * Keeps the center (0%) pristine and clear for vocal and kick while hugging the sides.
 */
class NeuralLeadDistDoubler
{
public:
    NeuralLeadDistDoubler() = default;

    void prepare(double sampleRate, int maxBlockSize)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
        const int maxDelaySamples = static_cast<int>(currentSampleRate * 0.050) + 64; // up to 50 ms
        delayBuffer.setSize(2, maxDelaySamples);
        delayBuffer.clear();
        writePos = 0;

        // Stage 1 All-Pass: 280 Hz (body phase dispersion)
        allpassL1.prepare({ currentSampleRate, (juce::uint32)maxBlockSize, 1 });
        allpassR1.prepare({ currentSampleRate, (juce::uint32)maxBlockSize, 1 });
        auto coeffs1 = juce::dsp::IIR::Coefficients<float>::makeAllPass(currentSampleRate, 280.0f, 0.707f);
        *allpassL1.state = *coeffs1;
        *allpassR1.state = *coeffs1;

        // Stage 2 All-Pass: 1200 Hz (vocal core formant dispersion)
        allpassL2.prepare({ currentSampleRate, (juce::uint32)maxBlockSize, 1 });
        allpassR2.prepare({ currentSampleRate, (juce::uint32)maxBlockSize, 1 });
        auto coeffs2 = juce::dsp::IIR::Coefficients<float>::makeAllPass(currentSampleRate, 1200.0f, 0.707f);
        *allpassL2.state = *coeffs2;
        *allpassR2.state = *coeffs2;

        // Stage 3 All-Pass: 2600 Hz (presence & pick attack decorrelation)
        allpassL3.prepare({ currentSampleRate, (juce::uint32)maxBlockSize, 1 });
        allpassR3.prepare({ currentSampleRate, (juce::uint32)maxBlockSize, 1 });
        auto coeffs3 = juce::dsp::IIR::Coefficients<float>::makeAllPass(currentSampleRate, 2600.0f, 0.707f);
        *allpassL3.state = *coeffs3;
        *allpassR3.state = *coeffs3;

        lfoPhase = 0.0f;
    }

    void reset()
    {
        delayBuffer.clear();
        writePos = 0;
        allpassL1.reset();
        allpassR1.reset();
        allpassL2.reset();
        allpassR2.reset();
        allpassL3.reset();
        allpassR3.reset();
        lfoPhase = 0.0f;
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        if (numSamples <= 0 || currentSampleRate <= 0.0)
            return;

        const int bufLen = delayBuffer.getNumSamples();
        const float* inL = buffer.getReadPointer(0);
        const float* inR = (buffer.getNumChannels() > 1) ? buffer.getReadPointer(1) : inL;

        float* outL = buffer.getWritePointer(0);
        float* outR = (buffer.getNumChannels() > 1) ? buffer.getWritePointer(1) : outL;

        float* dBufL = delayBuffer.getWritePointer(0);
        float* dBufR = delayBuffer.getWritePointer(1);

        // Constant pitch LFO: 0.16 Hz slow subtle breathing (+-4 cents)
        const float lfoDelta = (float)(juce::MathConstants<double>::twoPi * 0.16 / currentSampleRate);

        for (int i = 0; i < numSamples; ++i)
        {
            float monoIn = 0.5f * (inL[i] + inR[i]);

            dBufL[writePos] = monoIn;
            dBufR[writePos] = monoIn;

            lfoPhase += lfoDelta;
            if (lfoPhase >= juce::MathConstants<float>::twoPi)
                lfoPhase -= juce::MathConstants<float>::twoPi;

            // Micro-pitch & sliding delay: Left ~14.5 ms, Right ~17.8 ms with +-1.2 ms modulation
            float mod = std::sin(lfoPhase);
            float delayMsL = 14.5f - mod * 1.2f;
            float delayMsR = 17.8f + mod * 1.2f;

            float delaySamplesL = (float)(delayMsL * 0.001f * currentSampleRate);
            float delaySamplesR = (float)(delayMsR * 0.001f * currentSampleRate);

            auto readSample = [bufLen](const float* buf, int wPos, float dSamples) -> float
            {
                float rPos = (float)wPos - dSamples;
                while (rPos < 0.0f) rPos += (float)bufLen;
                int idx0 = (int)rPos;
                int idx1 = (idx0 + 1) % bufLen;
                float frac = rPos - (float)idx0;
                return buf[idx0] * (1.0f - frac) + buf[idx1] * frac;
            };

            outL[i] = readSample(dBufL, writePos, delaySamplesL);
            outR[i] = readSample(dBufR, writePos, delaySamplesR);

            writePos = (writePos + 1) % bufLen;
        }

        // Apply 3-stage All-Pass phase decorrelators to the stereo channels
        juce::dsp::AudioBlock<float> block(buffer);
        auto leftBlock = block.getSingleChannelBlock(0);
        auto rightBlock = block.getSingleChannelBlock((buffer.getNumChannels() > 1) ? 1 : 0);

        juce::dsp::ProcessContextReplacing<float> ctxL1(leftBlock);
        allpassL1.process(ctxL1);
        juce::dsp::ProcessContextReplacing<float> ctxL2(leftBlock);
        allpassL2.process(ctxL2);
        juce::dsp::ProcessContextReplacing<float> ctxL3(leftBlock);
        allpassL3.process(ctxL3);

        if (buffer.getNumChannels() > 1)
        {
            juce::dsp::ProcessContextReplacing<float> ctxR1(rightBlock);
            allpassR1.process(ctxR1);
            juce::dsp::ProcessContextReplacing<float> ctxR2(rightBlock);
            allpassR2.process(ctxR2);
            juce::dsp::ProcessContextReplacing<float> ctxR3(rightBlock);
            allpassR3.process(ctxR3);
        }
    }

private:
    double currentSampleRate { 44100.0 };
    juce::AudioBuffer<float> delayBuffer;
    int writePos { 0 };
    float lfoPhase { 0.0f };

    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> allpassL1;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> allpassR1;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> allpassL2;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> allpassR2;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> allpassL3;
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> allpassR3;
};

/**
 * LeadDistRigMatrixDSP: Asymmetric 6-Rig High-Gain Modeling Engine for Lead Guitar Solos.
 * Implements:
 * - 2 Role Modes (Solo Only 0% PAN vs Solo+Vocal Dual 45% L/R Constant Power)
 * - 6 genre rigs (5150 III, Mark V, Plexi, JCM800+TS9, Boutique Drive, Fuzz Sustainer)
 * - Pre-boost, 2x oversampled waveshaping, asymmetric cab/mic responses, -14 dB unity trim.
 */
class LeadDistRigMatrixDSP
{
public:
    // 45° Constant Power Panning Matrix constants
    static constexpr float kPan45L_GainL = 0.8988f;
    static constexpr float kPan45L_GainR = 0.4384f;
    static constexpr float kPan45R_GainL = 0.4384f;
    static constexpr float kPan45R_GainR = 0.8988f;

    // -14.0 dB Unity Gain Trim Lin: 10^(-14.0/20) ~ 0.199526f
    static constexpr float kUnityTrim14dB = 0.199526f;

    LeadDistRigMatrixDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;
        doubler.prepare(currentSampleRate, samplesPerBlock);

        tempBuffer.setSize(2, samplesPerBlock);

        for (int ch = 0; ch < 2; ++ch)
        {
            preHighpass[ch].prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });
            preMidBoost[ch].prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });
            bodyPeak[ch].prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });
            presencePeak[ch].prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });
            cabLowpass[ch].prepare({ currentSampleRate, (juce::uint32)samplesPerBlock, 1 });
        }

        ampSimSmoothed.reset(currentSampleRate, 0.015);
        ampSimSmoothed.setCurrentAndTargetValue(1.0f);
        dryBypassBuffer.setSize(2, samplesPerBlock);

        tubePreamp.prepare(currentSampleRate, samplesPerBlock);
        powerAmpSag.prepare(currentSampleRate);
        speakerRes.prepare(currentSampleRate, true /* isHighGain */);
        cabinetAir.prepare(currentSampleRate);

        updateRigFilters();
    }

    void reset()
    {
        doubler.reset();
        tubePreamp.reset();
        powerAmpSag.reset();
        speakerRes.reset();
        cabinetAir.reset();
        ampSimSmoothed.setCurrentAndTargetValue(ampSimSmoothed.getTargetValue());
        dryBypassBuffer.clear();
        for (int ch = 0; ch < 2; ++ch)
        {
            preHighpass[ch].reset();
            preMidBoost[ch].reset();
            bodyPeak[ch].reset();
            presencePeak[ch].reset();
            cabLowpass[ch].reset();
        }
    }

    void setAmpSimEnabled(bool enabled) noexcept
    {
        ampSimSmoothed.setTargetValue(enabled ? 1.0f : 0.0f);
    }

    bool isAmpSimEnabled() const noexcept
    {
        return ampSimSmoothed.getTargetValue() > 0.5f;
    }

    void setParameters(int vocalRoleMode, int presetIndex) noexcept
    {
        bool changed = false;
        int clampedMode = std::clamp(vocalRoleMode, 0, 1);
        if (targetRoleMode != clampedMode)
        {
            targetRoleMode = clampedMode;
            changed = true;
        }

        int clampedPreset = std::clamp(presetIndex, 0, 5);
        if (targetPreset != clampedPreset)
        {
            targetPreset = clampedPreset;
            changed = true;
        }

        if (changed)
            updateRigFilters();
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        if (numSamples <= 0 || currentSampleRate <= 0.0)
            return;

        if (tempBuffer.getNumSamples() < numSamples)
            tempBuffer.setSize(2, numSamples, false, false, true);

        const int inChannels = buffer.getNumChannels();
        if (inChannels == 1)
        {
            tempBuffer.copyFrom(0, 0, buffer, 0, 0, numSamples);
            tempBuffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
        }
        else
        {
            tempBuffer.copyFrom(0, 0, buffer, 0, 0, numSamples);
            tempBuffer.copyFrom(1, 0, buffer, 1, 0, numSamples);
        }

        // Measure input RMS for lead bus telemetry
        float rmsVal = tempBuffer.getRMSLevel(0, 0, numSamples);
        float peakVal = tempBuffer.getMagnitude(0, 0, numSamples);
        if (inChannels > 1)
        {
            rmsVal = std::max(rmsVal, tempBuffer.getRMSLevel(1, 0, numSamples));
            peakVal = std::max(peakVal, tempBuffer.getMagnitude(1, 0, numSamples));
        }

        // 1. Role Mode Processing
        if (targetRoleMode == 0) // SOLO ONLY (CENTER): 0% Pan Center Focus
        {
            float* tL = tempBuffer.getWritePointer(0);
            float* tR = tempBuffer.getWritePointer(1);
            for (int i = 0; i < numSamples; ++i)
            {
                float mono = 0.7071f * (tL[i] + tR[i]);
                tL[i] = mono;
                tR[i] = mono;
            }

            // Push telemetry to InterPluginLeadBus to duck rhythm distortion mid-channel
            AsanovSound::InterPluginLeadBus::getInstance().pushLeadMetrics(rmsVal, peakVal, true, true);
        }
        else // SOLO + VOCAL DUAL (WIDE DUET): Neural Doubler + 45° Constant Power Panning
        {
            doubler.process(tempBuffer, numSamples);

            float* tL = tempBuffer.getWritePointer(0);
            float* tR = tempBuffer.getWritePointer(1);
            for (int i = 0; i < numSamples; ++i)
            {
                float leftSig  = tL[i];
                float rightSig = tR[i];

                tL[i] = leftSig * kPan45L_GainL + rightSig * kPan45R_GainL;
                tR[i] = leftSig * kPan45L_GainR + rightSig * kPan45R_GainR;
            }

            // In Dual mode, rhythm guitars are not ducked by solo
            AsanovSound::InterPluginLeadBus::getInstance().pushLeadMetrics(rmsVal, peakVal, false, true);
        }

        // 2. Pre-Boost -> Waveshaper -> Asymmetric Cab/Mic -> -14 dB Unity Trim & Amp Sim Bypass
        const bool ampSimBypassed = (ampSimSmoothed.getCurrentValue() <= 0.0001f && !ampSimSmoothed.isSmoothing());
        const bool ampSimSmoothing = ampSimSmoothed.isSmoothing();

        if (!ampSimBypassed)
        {
            if (ampSimSmoothing)
            {
                if (dryBypassBuffer.getNumSamples() < numSamples)
                    dryBypassBuffer.setSize(2, numSamples, false, false, true);
                dryBypassBuffer.copyFrom(0, 0, tempBuffer, 0, 0, numSamples);
                dryBypassBuffer.copyFrom(1, 0, tempBuffer, 0, 0, numSamples);
            }

            processRigAsymmetry(tempBuffer, numSamples);

            if (ampSimSmoothing)
            {
                float* tL = tempBuffer.getWritePointer(0);
                float* tR = tempBuffer.getWritePointer(1);
                const float* dL = dryBypassBuffer.getReadPointer(0);
                const float* dR = dryBypassBuffer.getReadPointer(1);
                for (int i = 0; i < numSamples; ++i)
                {
                    const float w = ampSimSmoothed.getNextValue();
                    tL[i] = dL[i] * (1.0f - w) + tL[i] * w;
                    tR[i] = dR[i] * (1.0f - w) + tR[i] * w;
                }
            }
        }

        // 3. Write back to output buffer
        buffer.copyFrom(0, 0, tempBuffer, 0, 0, numSamples);
        if (buffer.getNumChannels() > 1)
            buffer.copyFrom(1, 0, tempBuffer, 1, 0, numSamples);
    }

private:
    double currentSampleRate { 44100.0 };
    int targetRoleMode { 1 }; // Default: Solo + Vocal Dual (Wide Duet)
    int targetPreset { 0 };

    NeuralLeadDistDoubler doubler;
    juce::AudioBuffer<float> tempBuffer;
    juce::AudioBuffer<float> dryBypassBuffer;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> ampSimSmoothed;

    MultiStageTubePreamp tubePreamp;
    PowerAmpSagTransformer powerAmpSag;
    PhysicalSpeakerResonance speakerRes;
    CabinetAirEngine cabinetAir;

    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> preHighpass[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> preMidBoost[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> bodyPeak[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> presencePeak[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> cabLowpass[2];

    struct RigSpec
    {
        float preHpFreqL, preHpFreqR;
        float preMidFreqL, preMidGainDbL, preMidQL;
        float preMidFreqR, preMidGainDbR, preMidQR;
        float driveL, driveR;
        float asymmBias;
        float bodyFreqL, bodyGainDbL, bodyQL;
        float bodyFreqR, bodyGainDbR, bodyQR;
        float presFreqL, presGainDbL, presQL;
        float presFreqR, presGainDbR, presQR;
        float cabLpFreqL, cabLpFreqR;
        float rigGainFactor;
    };

    static RigSpec getSpec(int preset) noexcept
    {
        switch (preset)
        {
            case 0: // 1. MODERN LEAD (5150 III / V30 + SM57/R-121 - focused singing midrange)
                return {
                    120.0f, 130.0f,
                    1400.0f, +3.5f, 1.2f,
                    1600.0f, +4.0f, 1.3f,
                    3.8f, 4.2f,
                    0.08f,
                    420.0f, +2.5f, 1.2f,
                    450.0f, +2.0f, 1.3f,
                    2800.0f, +3.0f, 1.4f,
                    3200.0f, +3.5f, 1.5f,
                    6800.0f, 6200.0f,
                    1.10f
                };

            case 1: // 2. LIQUID HIGH-GAIN (Mesa Mark V / Petrucci style - smoothed top, deep sustain)
                return {
                    110.0f, 120.0f,
                    950.0f, +3.0f, 1.1f,
                    1100.0f, +3.5f, 1.2f,
                    4.5f, 5.0f,
                    0.05f,
                    340.0f, +3.5f, 1.3f,
                    380.0f, +3.0f, 1.4f,
                    2400.0f, +2.0f, 1.3f,
                    2700.0f, +2.5f, 1.4f,
                    6000.0f, 5600.0f,
                    1.15f
                };

            case 2: // 3. VINTAGE PLEXI (Marshall 1959 / Greenback - open dynamic crunch-lead)
                return {
                    90.0f, 100.0f,
                    800.0f, +2.5f, 1.0f,
                    900.0f, +2.8f, 1.1f,
                    2.8f, 3.2f,
                    0.12f,
                    480.0f, +1.8f, 1.2f,
                    520.0f, +2.2f, 1.3f,
                    2200.0f, +3.2f, 1.5f,
                    2500.0f, +3.8f, 1.6f,
                    7200.0f, 6800.0f,
                    1.05f
                };

            case 3: // 4. HOT-ROD 80s (JCM800 + TS9 Boost - screaming upper mids for shredding)
                return {
                    140.0f, 150.0f,
                    1800.0f, +4.5f, 1.4f,
                    2000.0f, +5.0f, 1.5f,
                    3.5f, 4.0f,
                    0.10f,
                    380.0f, +1.5f, 1.2f,
                    420.0f, +1.8f, 1.3f,
                    3400.0f, +4.0f, 1.6f,
                    3800.0f, +4.5f, 1.7f,
                    6500.0f, 5900.0f,
                    1.08f
                };

            case 4: // 5. BOUTIQUE DRIVE (Dumble ODS / Klon - rounded tube compression)
                return {
                    95.0f, 105.0f,
                    700.0f, +3.0f, 1.1f,
                    800.0f, +3.2f, 1.2f,
                    2.6f, 3.0f,
                    0.06f,
                    320.0f, +3.0f, 1.3f,
                    360.0f, +2.8f, 1.4f,
                    2100.0f, +2.0f, 1.2f,
                    2400.0f, +2.4f, 1.3f,
                    6600.0f, 6200.0f,
                    1.02f
                };

            case 5: // 6. FUZZ SUSTAINER (Muff / Silvertone - dense wall of singing fuzz)
            default:
                return {
                    80.0f, 90.0f,
                    1100.0f, +2.0f, 0.9f,
                    1250.0f, +2.2f, 1.0f,
                    5.5f, 6.0f,
                    0.15f,
                    550.0f, -2.5f, 1.1f,
                    600.0f, -3.0f, 1.2f,
                    2900.0f, +3.8f, 1.5f,
                    3300.0f, +4.2f, 1.6f,
                    5800.0f, 5400.0f,
                    1.20f
                };
        }
    }

    void updateRigFilters()
    {
        if (currentSampleRate <= 0.0)
            return;

        auto spec = getSpec(targetPreset);

        // Pre HPF
        *preHighpass[0].state = *juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, spec.preHpFreqL, 0.707f);
        *preHighpass[1].state = *juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, spec.preHpFreqR, 0.707f);

        // Pre Mid Boost
        *preMidBoost[0].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, spec.preMidFreqL, spec.preMidQL, juce::Decibels::decibelsToGain(spec.preMidGainDbL));
        *preMidBoost[1].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, spec.preMidFreqR, spec.preMidQR, juce::Decibels::decibelsToGain(spec.preMidGainDbR));

        // Cab Body Peak
        *bodyPeak[0].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, spec.bodyFreqL, spec.bodyQL, juce::Decibels::decibelsToGain(spec.bodyGainDbL));
        *bodyPeak[1].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, spec.bodyFreqR, spec.bodyQR, juce::Decibels::decibelsToGain(spec.bodyGainDbR));

        // Cab Presence Peak
        *presencePeak[0].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, spec.presFreqL, spec.presQL, juce::Decibels::decibelsToGain(spec.presGainDbL));
        *presencePeak[1].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, spec.presFreqR, spec.presQR, juce::Decibels::decibelsToGain(spec.presGainDbR));

        // Cab Lowpass
        *cabLowpass[0].state = *juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, spec.cabLpFreqL, 0.707f);
        *cabLowpass[1].state = *juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, spec.cabLpFreqR, 0.707f);
    }

    void processRigAsymmetry(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        auto spec = getSpec(targetPreset);

        juce::dsp::AudioBlock<float> block(buffer);
        auto bL = block.getSingleChannelBlock(0);
        auto bR = block.getSingleChannelBlock(1);

        // Pre-Filters
        juce::dsp::ProcessContextReplacing<float> ctxL(bL);
        juce::dsp::ProcessContextReplacing<float> ctxR(bR);

        preHighpass[0].process(ctxL);
        preHighpass[1].process(ctxR);

        preMidBoost[0].process(ctxL);
        preMidBoost[1].process(ctxR);

        float* dataL = buffer.getWritePointer(0);
        float* dataR = buffer.getWritePointer(1);

        const float driveL = spec.driveL;
        const float driveR = spec.driveR;
        const float outTrim = kUnityTrim14dB * spec.rigGainFactor;

        // 1. Multi-Stage Tube Preamp (4x oversampled, Cold Clipper active for singing sustain)
        const float gain1 = driveL * 0.70f;
        const float gain2 = driveR * 0.65f;
        tubePreamp.process(buffer, numSamples, gain1, gain2, true /* isColdClipper */);

        // 2. Power Amp Sag & Transformer Iron Saturation
        for (int i = 0; i < numSamples; ++i)
        {
            powerAmpSag.process(dataL[i], dataR[i], 0.28f);
        }

        // 3. Asymmetric Cabinet & Mic Filtering
        bodyPeak[0].process(ctxL);
        bodyPeak[1].process(ctxR);

        presencePeak[0].process(ctxL);
        presencePeak[1].process(ctxR);

        cabLowpass[0].process(ctxL);
        cabLowpass[1].process(ctxR);

        // 4. Physical Speaker Resonance, Cabinet Air & Unity Gain Trim
        for (int i = 0; i < numSamples; ++i)
        {
            speakerRes.process(dataL[i], dataR[i]);
            cabinetAir.process(dataL[i], dataR[i], currentSampleRate);
            dataL[i] *= (outTrim * 0.45f);
            dataR[i] *= (outTrim * 0.45f);
        }
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadDistRigMatrixDSP)
};

} // namespace GuitarFixDSP
