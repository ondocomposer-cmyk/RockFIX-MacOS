#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <algorithm>
#include "AuthenticTubeAndCabEngine.h"

namespace GuitarFixDSP
{

/**
 * NeuralLeadCleanDoubler: High-Fidelity Mono-to-Stereo Solo Decorrelator.
 * Designed specifically for clean/crunch guitar solos sounding alongside lead vocals.
 * Combines 2-stage All-Pass phase dispersion (280 Hz & 1.8 kHz), micro-pitch detuning (+-4 cents),
 * and dynamic sliding delay (14..20 ms) to create a wide stereo horse-shoe around the vocalist.
 */
class NeuralLeadCleanDoubler
{
public:
    NeuralLeadCleanDoubler() = default;

    void prepare(double sampleRate, int maxBlockSize)
    {
        currentSampleRate = sampleRate;
        const int maxDelaySamples = static_cast<int>(sampleRate * 0.050) + 64; // up to 50 ms
        delayBuffer.setSize(2, maxDelaySamples);
        delayBuffer.clear();
        writePos = 0;

        // Stage 1 All-Pass: 280 Hz (body phase dispersion)
        allpassL1.prepare({ sampleRate, (juce::uint32)maxBlockSize, 1 });
        allpassR1.prepare({ sampleRate, (juce::uint32)maxBlockSize, 1 });
        auto coeffs1 = juce::dsp::IIR::Coefficients<float>::makeAllPass(sampleRate, 280.0f, 0.707f);
        *allpassL1.state = *coeffs1;
        *allpassR1.state = *coeffs1;

        // Stage 2 All-Pass: 1800 Hz (vocal formant region phase decorrelation)
        allpassL2.prepare({ sampleRate, (juce::uint32)maxBlockSize, 1 });
        allpassR2.prepare({ sampleRate, (juce::uint32)maxBlockSize, 1 });
        auto coeffs2 = juce::dsp::IIR::Coefficients<float>::makeAllPass(sampleRate, 1800.0f, 0.707f);
        *allpassL2.state = *coeffs2;
        *allpassR2.state = *coeffs2;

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

        // Constant pitch LFO: 0.18 Hz slow subtle breathing (+-4 cents)
        const float lfoDelta = (float)(juce::MathConstants<double>::twoPi * 0.18 / currentSampleRate);

        for (int i = 0; i < numSamples; ++i)
        {
            // Sum to mono source
            float monoIn = 0.5f * (inL[i] + inR[i]);

            dBufL[writePos] = monoIn;
            dBufR[writePos] = monoIn;

            lfoPhase += lfoDelta;
            if (lfoPhase >= juce::MathConstants<float>::twoPi)
                lfoPhase -= juce::MathConstants<float>::twoPi;

            // Micro-pitch & sliding delay: Left ~15.0 ms, Right ~18.5 ms with +-1.2 ms modulation
            float mod = std::sin(lfoPhase);
            float delayMsL = 15.0f - mod * 1.2f;
            float delayMsR = 18.5f + mod * 1.2f;

            float delaySamplesL = (float)(delayMsL * 0.001f * currentSampleRate);
            float delaySamplesR = (float)(delayMsR * 0.001f * currentSampleRate);

            // Linear interpolation reading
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

        // Apply 2-stage All-Pass phase decorrelators to the stereo channels
        juce::dsp::AudioBlock<float> block(buffer);
        auto leftBlock = block.getSingleChannelBlock(0);
        auto rightBlock = block.getSingleChannelBlock((buffer.getNumChannels() > 1) ? 1 : 0);

        juce::dsp::ProcessContextReplacing<float> ctxL1(leftBlock);
        allpassL1.process(ctxL1);
        juce::dsp::ProcessContextReplacing<float> ctxL2(leftBlock);
        allpassL2.process(ctxL2);

        if (buffer.getNumChannels() > 1)
        {
            juce::dsp::ProcessContextReplacing<float> ctxR1(rightBlock);
            allpassR1.process(ctxR1);
            juce::dsp::ProcessContextReplacing<float> ctxR2(rightBlock);
            allpassR2.process(ctxR2);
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
};

/**
 * LeadCleanCrunchRigMatrixDSP: Asymmetric 6-Rig Modeling Engine for Solo Clean / Crunch.
 * Implements 2 Role Modes (Solo Only 0% PAN vs Solo+Vocal Dual 45% L/R),
 * 6 studio tone rigs with soft tube waveshaping and cabinet/mic filtering,
 * and constant-power gain distribution.
 */
class LeadCleanCrunchRigMatrixDSP
{
public:
    // 45° Constant Power Panning Matrix constants
    // Gain_L = cos(45° * pi/2 * 0.45) ~ 0.8988, Gain_R = sin(45° * pi/2 * 0.45) ~ 0.4384
    static constexpr float kPan45L_GainL = 0.8988f;
    static constexpr float kPan45L_GainR = 0.4384f;
    static constexpr float kPan45R_GainL = 0.4384f;
    static constexpr float kPan45R_GainR = 0.8988f;

    LeadCleanCrunchRigMatrixDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate;
        doubler.prepare(sampleRate, samplesPerBlock);

        // Pre-allocate temporary processing buffer
        tempBuffer.setSize(2, samplesPerBlock);

        // Filters for 6 tone rigs
        for (int ch = 0; ch < 2; ++ch)
        {
            preHighpass[ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
            bodyPeak[ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
            presencePeak[ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
            cabLowpass[ch].prepare({ sampleRate, (juce::uint32)samplesPerBlock, 1 });
        }

        ampSimSmoothed.reset(sampleRate, 0.015);
        ampSimSmoothed.setCurrentAndTargetValue(1.0f);
        dryBypassBuffer.setSize(2, samplesPerBlock);

        powerAmpSag.prepare(currentSampleRate);
        speakerRes.prepare(currentSampleRate, false /* crunch 8.0 kHz */);
        cabinetAir.prepare(currentSampleRate);

        updateRigFilters();
    }

    void reset()
    {
        doubler.reset();
        powerAmpSag.reset();
        speakerRes.reset();
        cabinetAir.reset();
        ampSimSmoothed.setCurrentAndTargetValue(ampSimSmoothed.getTargetValue());
        dryBypassBuffer.clear();
        for (int ch = 0; ch < 2; ++ch)
        {
            preHighpass[ch].reset();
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

        // Ensure stereo input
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

        // 1. Role Mode Processing
        if (targetRoleMode == 0) // SOLO ONLY (NO VOCAL INTERSECT): 0% Pan Center Focus
        {
            // Sum to mono center: L = R = 0.7071f * mono
            float* tL = tempBuffer.getWritePointer(0);
            float* tR = tempBuffer.getWritePointer(1);
            for (int i = 0; i < numSamples; ++i)
            {
                float mono = 0.7071f * (tL[i] + tR[i]);
                tL[i] = mono;
                tR[i] = mono;
            }
        }
        else // SOLO + VOCAL DUAL (WIDE DUET): Neural Doubler + 45° Constant Power Panning
        {
            doubler.process(tempBuffer, numSamples);

            // Apply 45° Constant Power Panning
            float* tL = tempBuffer.getWritePointer(0);
            float* tR = tempBuffer.getWritePointer(1);
            for (int i = 0; i < numSamples; ++i)
            {
                float leftSig  = tL[i];
                float rightSig = tR[i];

                // Left take at 45% L, Right take at 45% R
                tL[i] = leftSig * kPan45L_GainL + rightSig * kPan45R_GainL;
                tR[i] = leftSig * kPan45L_GainR + rightSig * kPan45R_GainR;
            }
        }

        // 2. Asymmetric Studio Preamp, Waveshaping & Cab Filters & Amp Sim Bypass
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

    NeuralLeadCleanDoubler doubler;
    juce::AudioBuffer<float> tempBuffer;
    juce::AudioBuffer<float> dryBypassBuffer;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> ampSimSmoothed;

    PowerAmpSagTransformer powerAmpSag;
    PhysicalSpeakerResonance speakerRes;
    CabinetAirEngine cabinetAir;

    // Rig Modeling Filters: Left & Right channel distinct profiling
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> preHighpass[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> bodyPeak[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> presencePeak[2];
    juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>> cabLowpass[2];

    struct RigSpec
    {
        float preHpFreqL, preHpFreqR;
        float bodyFreqL, bodyGainDbL, bodyQL;
        float bodyFreqR, bodyGainDbR, bodyQR;
        float presFreqL, presGainDbL, presQL;
        float presFreqR, presGainDbR, presQR;
        float cabLpFreqL, cabLpFreqR;
        float driveL, driveR;
        float outGainLin;
    };

    static RigSpec getSpec(int preset) noexcept
    {
        switch (preset)
        {
            case 0: // 1. NASHVILLE TWANG LEAD ('65 Twin Vibrato channel R-121 / SM57)
                return {
                    85.0f, 95.0f,
                    320.0f, +3.0f, 1.3f,
                    350.0f, +2.0f, 1.4f,
                    2800.0f, +2.5f, 1.2f,
                    3400.0f, +3.5f, 1.5f,
                    11000.0f, 9500.0f,
                    1.4f, 1.6f,
                    1.05f
                };

            case 1: // 2. TEXAS BLUES SWELL (Bassman 4x10 + TS808 Drive 35% MD421 / M160)
                return {
                    80.0f, 90.0f,
                    280.0f, +4.0f, 1.2f,
                    340.0f, +3.5f, 1.3f,
                    2200.0f, +3.0f, 1.1f,
                    2600.0f, +2.5f, 1.2f,
                    9000.0f, 8500.0f,
                    2.2f, 2.5f,
                    0.98f
                };

            case 2: // 3. BRITISH TOP-LEAD (Vox AC30 Top Boost Alnico Blue U87 / Greenback SM57)
                return {
                    90.0f, 100.0f,
                    330.0f, +2.5f, 1.4f,
                    300.0f, +2.0f, 1.3f,
                    2400.0f, +4.0f, 1.2f,
                    2900.0f, +3.0f, 1.4f,
                    9500.0f, 9000.0f,
                    2.0f, 2.3f,
                    1.00f
                };

            case 3: // 4. COMPRESSED FUNK LEAD (Roland JC-120 Clean + Avalon U5 DPA4011 / KSM32)
                return {
                    95.0f, 100.0f,
                    310.0f, +1.5f, 1.3f,
                    330.0f, +2.0f, 1.3f,
                    3200.0f, +3.5f, 1.4f,
                    3800.0f, +3.0f, 1.3f,
                    11500.0f, 11000.0f,
                    1.2f, 1.3f,
                    1.08f
                };

            case 4: // 5. BOUTIQUE DUMBLE EDGE (Dumble ODS EVM-12L Royer R-121 / SM7B)
                return {
                    75.0f, 85.0f,
                    340.0f, +4.5f, 1.2f,
                    360.0f, +4.0f, 1.3f,
                    1800.0f, +3.5f, 1.1f,
                    2100.0f, +3.0f, 1.2f,
                    8800.0f, 8200.0f,
                    2.6f, 2.9f,
                    0.95f
                };

            case 5: // 6. SWEET JAZZ-MELLOW (Polytone Mini-Brute / Deluxe '57 EV RE20 / KM184)
            default:
                return {
                    70.0f, 80.0f,
                    290.0f, +3.5f, 1.2f,
                    310.0f, +3.0f, 1.2f,
                    1600.0f, +2.0f, 1.0f,
                    1900.0f, +1.8f, 1.1f,
                    8000.0f, 7500.0f,
                    1.3f, 1.5f,
                    1.02f
                };
        }
    }

    void updateRigFilters()
    {
        if (currentSampleRate <= 0.0)
            return;

        const auto spec = getSpec(targetPreset);

        // Left Channel
        *preHighpass[0].state = *juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, spec.preHpFreqL, 0.707f);
        *bodyPeak[0].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, spec.bodyFreqL, spec.bodyQL, juce::Decibels::decibelsToGain(spec.bodyGainDbL));
        *presencePeak[0].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, spec.presFreqL, spec.presQL, juce::Decibels::decibelsToGain(spec.presGainDbL));
        *cabLowpass[0].state = *juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, spec.cabLpFreqL, 0.707f);

        // Right Channel
        *preHighpass[1].state = *juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, spec.preHpFreqR, 0.707f);
        *bodyPeak[1].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, spec.bodyFreqR, spec.bodyQR, juce::Decibels::decibelsToGain(spec.bodyGainDbR));
        *presencePeak[1].state = *juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, spec.presFreqR, spec.presQR, juce::Decibels::decibelsToGain(spec.presGainDbR));
        *cabLowpass[1].state = *juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, spec.cabLpFreqR, 0.707f);
    }

    void processRigAsymmetry(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        const auto spec = getSpec(targetPreset);
        juce::dsp::AudioBlock<float> block(buffer);

        for (int ch = 0; ch < 2; ++ch)
        {
            auto chBlock = block.getSingleChannelBlock((size_t)ch);
            juce::dsp::ProcessContextReplacing<float> ctx(chBlock);

            // 1. Pre-Cabinet High-Pass
            preHighpass[(size_t)ch].process(ctx);

            // 2. Preamp Tube Waveshaping (Soft-Knee Triode with mild asymmetrical even harmonics)
            float drive = (ch == 0) ? spec.driveL : spec.driveR;
            float* data = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
            {
                float x = data[i] * drive;
                // Asymmetric singing tube saturation: tanh(x) + subtle 2nd harmonic
                float y = std::tanh(x + 0.05f * x * x);
                data[i] = y;
            }

            // 3. Body warmth & singing mid peaking
            bodyPeak[(size_t)ch].process(ctx);
            presencePeak[(size_t)ch].process(ctx);

            // 4. Cabinet & Mic High Cut
            cabLowpass[(size_t)ch].process(ctx);

            // Apply calibrated rig volume
            buffer.applyGain(ch, 0, numSamples, spec.outGainLin);
        }

        // Post-Processing: Power Amp Sag, Physical Speaker Resonance & Cabinet Air
        float* pL = buffer.getWritePointer(0);
        float* pR = buffer.getWritePointer(1);
        for (int i = 0; i < numSamples; ++i)
        {
            powerAmpSag.process(pL[i], pR[i], 0.22f);
            speakerRes.process(pL[i], pR[i]);
            cabinetAir.process(pL[i], pR[i], currentSampleRate);
            pL[i] *= 0.72f;
            pR[i] *= 0.72f;
        }
    }
};

} // namespace GuitarFixDSP
