#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <algorithm>
#include <atomic>

namespace AsanovSound
{

/**
 * VocalDynamicsDSP:
 * 1. Zero-UI Cascade 1: Fast Opto Leveler (Atk 8ms, Rel 75ms, Mode-Adaptive Ratio 5:1..10:1, Soft-Knee 3dB, Auto-Makeup 70%, Sidechain HPF 110Hz)
 * 2. Zero-UI Cascade 2: VCA Fast Transient Punch (Atk 35ms, Rel 100ms, Mode-Adaptive Ratio 3.5:1..6:1, Hard-Knee, Auto-Makeup 60%, Sidechain HPF 140Hz)
 * 3. Adaptive Parallel Saturation (GRIT / OVERDRIVE):
 *    - AGGRESSIVE: 400 Hz (18 dB/oct) - 5.0 kHz (18 dB/oct), drive 3.2, bias 0.15, max wet -8.0 dBFS
 *    - MELODIC:    220 Hz (12 dB/oct) - 8.5 kHz (12 dB/oct), drive 1.7, 2nd harmonic tube/tape, max wet -11.0 dBFS
 *    - BACKING:    500 Hz (18 dB/oct) - 4.2 kHz (18 dB/oct), drive 2.2, console saturation + soft limiter, max wet -12.0 dBFS
 * 4. Split-Band Dynamic Bell De-Esser (SC 8.0 kHz Q=2.5 -> Dynamic Bell 7.8 kHz Q=2.2: max -6 dB Lead, -9 dB Backing)
 *    - Strictly placed AFTER saturation to preserve body & midrange weight while taming sibilants
 */
class VocalDynamicsDSP
{
public:
    struct SatBiquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float s1 = 0.0f, s2 = 0.0f;

        void reset() noexcept { s1 = 0.0f; s2 = 0.0f; }

        inline float process(float in) noexcept
        {
            float out = b0 * in + s1;
            s1 = b1 * in - a1 * out + s2;
            s2 = b2 * in - a2 * out;
            return out;
        }

        inline float processWithCoeffs(const SatBiquad& c, float in) noexcept
        {
            float out = c.b0 * in + s1;
            s1 = c.b1 * in - c.a1 * out + s2;
            s2 = c.b2 * in - c.a2 * out;
            return out;
        }

        static SatBiquad makeHPF(double fs, float f0, float Q = 0.7071f)
        {
            SatBiquad b;
            const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0 / fs;
            const double alpha = std::sin(w0) / (2.0 * (double)Q);
            const double cosw0 = std::cos(w0);
            const double a0 = 1.0 + alpha;
            b.b0 = (float)(((1.0 + cosw0) * 0.5) / a0);
            b.b1 = (float)((-(1.0 + cosw0)) / a0);
            b.b2 = (float)(((1.0 + cosw0) * 0.5) / a0);
            b.a1 = (float)((-2.0 * cosw0) / a0);
            b.a2 = (float)((1.0 - alpha) / a0);
            return b;
        }

        static SatBiquad makeLPF(double fs, float f0, float Q = 0.7071f)
        {
            SatBiquad b;
            const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0 / fs;
            const double alpha = std::sin(w0) / (2.0 * (double)Q);
            const double cosw0 = std::cos(w0);
            const double a0 = 1.0 + alpha;
            b.b0 = (float)(((1.0 - cosw0) * 0.5) / a0);
            b.b1 = (float)((1.0 - cosw0) / a0);
            b.b2 = (float)(((1.0 - cosw0) * 0.5) / a0);
            b.a1 = (float)((-2.0 * cosw0) / a0);
            b.a2 = (float)((1.0 - alpha) / a0);
            return b;
        }

        static SatBiquad makePeak(double fs, float f0, float Q, float gainDb) noexcept
        {
            SatBiquad b;
            if (std::abs(gainDb) < 0.02f)
                return b;

            const double A = std::pow(10.0, (double)gainDb / 40.0);
            const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0 / fs;
            const double alpha = std::sin(w0) / (2.0 * (double)Q);
            const double cosw0 = std::cos(w0);

            const double a0 = 1.0 + alpha / A;
            b.b0 = (float)((1.0 + alpha * A) / a0);
            b.b1 = (float)((-2.0 * cosw0) / a0);
            b.b2 = (float)((1.0 - alpha * A) / a0);
            b.a1 = (float)((-2.0 * cosw0) / a0);
            b.a2 = (float)((1.0 - alpha / A) / a0);
            return b;
        }
    };

    struct SatFirstOrder
    {
        float b0 = 1.0f, b1 = -1.0f, a1 = 0.0f;
        float s1 = 0.0f;

        void reset() noexcept { s1 = 0.0f; }

        inline float process(float in) noexcept
        {
            float out = b0 * in + s1;
            s1 = b1 * in - a1 * out;
            return out;
        }

        static SatFirstOrder makeHPF(double fs, float f0)
        {
            SatFirstOrder f;
            const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0;
            const double T = 1.0 / fs;
            const double denom = 2.0 + w0 * T;
            f.b0 = (float)(2.0 / denom);
            f.b1 = (float)(-2.0 / denom);
            f.a1 = (float)((w0 * T - 2.0) / denom);
            return f;
        }

        static SatFirstOrder makeLPF(double fs, float f0)
        {
            SatFirstOrder f;
            const double w0 = 2.0 * juce::MathConstants<double>::pi * (double)f0;
            const double T = 1.0 / fs;
            const double denom = 2.0 + w0 * T;
            f.b0 = (float)((w0 * T) / denom);
            f.b1 = (float)((w0 * T) / denom);
            f.a1 = (float)((w0 * T - 2.0) / denom);
            return f;
        }
    };

    VocalDynamicsDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

        // Envelope coefficients
        // Cascade 1 Opto: Attack 8 ms, Release 75 ms
        comp1AlphaAtk = std::exp(-1.0f / (float)(currentSampleRate * 0.008));
        comp1AlphaRel = std::exp(-1.0f / (float)(currentSampleRate * 0.075));

        // Cascade 2 VCA: Attack 35 ms, Release 100 ms
        comp2AlphaAtk = std::exp(-1.0f / (float)(currentSampleRate * 0.035));
        comp2AlphaRel = std::exp(-1.0f / (float)(currentSampleRate * 0.100));

        // Sidechain HPF Filters (12 dB/oct Butterworth Q = 0.7071)
        // Opto detector HPF: 110 Hz
        auto optoHpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 110.0f, 0.7071f);
        // VCA detector HPF: 140 Hz
        auto vcaHpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 140.0f, 0.7071f);
        for (int ch = 0; ch < 2; ++ch)
        {
            scHpfOpto[ch].coefficients = optoHpfCoeffs;
            scHpfVca[ch].coefficients = vcaHpfCoeffs;
            scHpfOpto[ch].reset();
            scHpfVca[ch].reset();
        }

        // Smoothed parameter targets for click-free mode switching (25 ms ramp)
        threshOptoSmoothed.reset(currentSampleRate, 0.025);
        maxGROptoSmoothed.reset(currentSampleRate, 0.025);
        threshVcaSmoothed.reset(currentSampleRate, 0.025);
        maxGRVcaSmoothed.reset(currentSampleRate, 0.025);
        gritMaxGainSmoothed.reset(currentSampleRate, 0.025);
        gritBlendSmoothed.reset(currentSampleRate, 0.025);

        // De-Esser: Attack 2 ms, Release 40 ms
        deEssAlphaAtk = std::exp(-1.0f / (float)(currentSampleRate * 0.002));
        deEssAlphaRel = std::exp(-1.0f / (float)(currentSampleRate * 0.040));

        // De-Esser sidechain bandpass covering 6.5 - 11.0 kHz (Fc = 8.2 kHz, Q = 1.4)
        auto deEssCoeffs = juce::dsp::IIR::Coefficients<float>::makeBandPass(currentSampleRate, 8200.0f, 1.4f);
        deEssFilter[0].coefficients = deEssCoeffs;
        deEssFilter[1].coefficients = deEssCoeffs;
        deEssFilter[0].reset();
        deEssFilter[1].reset();

        // Mode-Adaptive Saturation Bandpass Filters:
        for (int ch = 0; ch < 2; ++ch)
        {
            // Mode 0 (AGGRESSIVE): HPF 400 Hz (18 dB/oct) + LPF 5.0 kHz (18 dB/oct)
            gritHpf2nd[0][ch] = SatBiquad::makeHPF(currentSampleRate, 400.0f, 0.7071f);
            gritHpf1st[0][ch] = SatFirstOrder::makeHPF(currentSampleRate, 400.0f);
            gritLpf2nd[0][ch] = SatBiquad::makeLPF(currentSampleRate, 5000.0f, 0.7071f);
            gritLpf1st[0][ch] = SatFirstOrder::makeLPF(currentSampleRate, 5000.0f);

            // Mode 1 (MELODIC): HPF 220 Hz (12 dB/oct) + LPF 8.5 kHz (12 dB/oct)
            gritHpf2nd[1][ch] = SatBiquad::makeHPF(currentSampleRate, 220.0f, 0.7071f);
            gritHpf1st[1][ch].reset();
            gritLpf2nd[1][ch] = SatBiquad::makeLPF(currentSampleRate, 8500.0f, 0.7071f);
            gritLpf1st[1][ch].reset();

            // Mode 2 (BACKING): HPF 500 Hz (18 dB/oct) + LPF 4.2 kHz (18 dB/oct)
            gritHpf2nd[2][ch] = SatBiquad::makeHPF(currentSampleRate, 500.0f, 0.7071f);
            gritHpf1st[2][ch] = SatFirstOrder::makeHPF(currentSampleRate, 500.0f);
            gritLpf2nd[2][ch] = SatBiquad::makeLPF(currentSampleRate, 4200.0f, 0.7071f);
            gritLpf1st[2][ch] = SatFirstOrder::makeLPF(currentSampleRate, 4200.0f);
        }

        // Oversampling for Grit (2x)
        oversampling = std::make_unique<juce::dsp::Oversampling<float>>(2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR);
        oversampling->initProcessing((size_t)samplesPerBlock);

        // Pre-allocate temporary dry buffer
        tempGritBuffer.setSize(2, samplesPerBlock);

        reset();
    }

    void reset()
    {
        comp1Env = 0.0f;
        comp2Env = 0.0f;
        deEssEnv = 0.0f;
        comp1GRDb.store(0.0f, std::memory_order_relaxed);
        comp2GRDb.store(0.0f, std::memory_order_relaxed);
        deEsserGRDb.store(0.0f, std::memory_order_relaxed);

        for (int ch = 0; ch < 2; ++ch)
        {
            scHpfOpto[ch].reset();
            scHpfVca[ch].reset();
            deEssFilter[ch].reset();
            deEssBell[ch].reset();
            for (int m = 0; m < 3; ++m)
            {
                gritHpf2nd[m][ch].reset();
                gritHpf1st[m][ch].reset();
                gritLpf2nd[m][ch].reset();
                gritLpf1st[m][ch].reset();
            }
        }
        if (oversampling)
            oversampling->reset();

        applyModeTargets(currentMode, true);
    }

    void setParameters(int mode, float deEsserAmount, float gritBlend)
    {
        if (currentMode != mode)
        {
            currentMode = mode;
            applyModeTargets(mode, false);
        }
        pDeEsserAmount = std::clamp(deEsserAmount, 0.0f, 1.0f);
        pGritBlend = std::clamp(gritBlend, 0.0f, 1.0f);
        gritBlendSmoothed.setTargetValue(pGritBlend);
    }

    void setParameters(int mode, float /*comp1Amount*/, float /*comp2Amount*/, float deEsserAmount, float gritBlend)
    {
        setParameters(mode, deEsserAmount, gritBlend);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();

        if (numSamples == 0 || numChannels == 0)
            return;

        // Ensure temp buffer fits
        if (tempGritBuffer.getNumSamples() < numSamples)
            tempGritBuffer.setSize(2, numSamples, false, false, true);

        // Copy input for parallel grit before dynamics cascade
        const bool isGritActive = (pGritBlend > 0.001f || gritBlendSmoothed.isSmoothing());
        if (isGritActive)
        {
            for (int ch = 0; ch < numChannels; ++ch)
                tempGritBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);
        }

        // -------------------------------------------------------------
        // Stage 1: ZERO-UI CASCADE 1 - OPTO LEVELER (Mode-Adaptive Ratio, Soft-Knee 3 dB, Makeup 70%)
        // -------------------------------------------------------------
        const float slopeOpto = (activeMode == 1) ? (1.0f - 1.0f / 5.0f)    // MELODIC: 5:1 musical leveling
                              : (activeMode == 0) ? (1.0f - 1.0f / 8.0f)    // AGGRESSIVE: 8:1 firm scream control
                                                  : (1.0f - 1.0f / 10.0f);  // BACKING: 10:1 tight layer leveling
        float blockGR1Db = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float targetThresh1 = threshOptoSmoothed.getNextValue();
            float targetMaxGR1 = maxGROptoSmoothed.getNextValue();

            // Detector with Sidechain HPF 110 Hz
            float scPeak1 = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                float s = buffer.getSample(ch, i);
                float scSample = scHpfOpto[ch < 2 ? ch : 0].processSample(s);
                scPeak1 = std::max(scPeak1, std::abs(scSample));
            }

            if (scPeak1 > comp1Env)
                comp1Env = comp1AlphaAtk * comp1Env + (1.0f - comp1AlphaAtk) * scPeak1;
            else
                comp1Env = comp1AlphaRel * comp1Env + (1.0f - comp1AlphaRel) * scPeak1;

            float envDb1 = (comp1Env > 1e-6f) ? (20.0f * std::log10(comp1Env)) : -120.0f;
            float grDb1 = calculateKneeGR(envDb1, targetThresh1, 3.0f, slopeOpto);
            grDb1 = std::clamp(grDb1, 0.0f, targetMaxGR1);

            blockGR1Db = std::max(blockGR1Db, grDb1);

            // Auto-Makeup 70%
            float makeupDb1 = grDb1 * 0.70f;
            float gainLin1 = std::pow(10.0f, (makeupDb1 - grDb1) / 20.0f);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float* d = buffer.getWritePointer(ch);
                d[i] *= gainLin1;
            }
        }
        comp1GRDb.store(blockGR1Db, std::memory_order_relaxed);

        // -------------------------------------------------------------
        // Stage 2: ZERO-UI CASCADE 2 - VCA FAST TRANSIENT (Mode-Adaptive Ratio, Hard-Knee, Makeup 60%)
        // -------------------------------------------------------------
        const float slopeVca = (activeMode == 1) ? (1.0f - 1.0f / 3.5f)     // MELODIC: 3.5:1 preserves vocal punch
                             : (activeMode == 0) ? (1.0f - 1.0f / 6.0f)     // AGGRESSIVE: 6:1 tight bite
                                                 : (1.0f - 1.0f / 4.0f);    // BACKING: 4:1 smooth peak control
        float blockGR2Db = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float targetThresh2 = threshVcaSmoothed.getNextValue();
            float targetMaxGR2 = maxGRVcaSmoothed.getNextValue();

            // Detector with Sidechain HPF 140 Hz
            float scPeak2 = 0.0f;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                float s = buffer.getSample(ch, i);
                float scSample = scHpfVca[ch < 2 ? ch : 0].processSample(s);
                scPeak2 = std::max(scPeak2, std::abs(scSample));
            }

            if (scPeak2 > comp2Env)
                comp2Env = comp2AlphaAtk * comp2Env + (1.0f - comp2AlphaAtk) * scPeak2;
            else
                comp2Env = comp2AlphaRel * comp2Env + (1.0f - comp2AlphaRel) * scPeak2;

            float envDb2 = (comp2Env > 1e-6f) ? (20.0f * std::log10(comp2Env)) : -120.0f;
            float grDb2 = calculateKneeGR(envDb2, targetThresh2, 1.0f, slopeVca);
            grDb2 = std::clamp(grDb2, 0.0f, targetMaxGR2);

            blockGR2Db = std::max(blockGR2Db, grDb2);

            // Auto-Makeup 60%
            float makeupDb2 = grDb2 * 0.60f;
            float gainLin2 = std::pow(10.0f, (makeupDb2 - grDb2) / 20.0f);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float* d = buffer.getWritePointer(ch);
                d[i] *= gainLin2;
            }
        }
        comp2GRDb.store(blockGR2Db, std::memory_order_relaxed);

        // -------------------------------------------------------------
        // Stage 3: ADAPTIVE PARALLEL SATURATION (GRIT / OVERDRIVE)
        // -------------------------------------------------------------
        if (isGritActive && oversampling != nullptr)
        {
            const int mode = activeMode;

            // Band-pass filter parallel branch according to active mode
            for (int ch = 0; ch < numChannels; ++ch)
            {
                float* d = tempGritBuffer.getWritePointer(ch);
                int fCh = ch < 2 ? ch : 0;
                for (int i = 0; i < numSamples; ++i)
                {
                    float s = d[i];
                    if (mode == 0) // AGGRESSIVE (18 dB/oct HPF 400 Hz + 18 dB/oct LPF 5.0 kHz)
                    {
                        s = gritHpf2nd[0][fCh].process(s);
                        s = gritHpf1st[0][fCh].process(s);
                        s = gritLpf2nd[0][fCh].process(s);
                        s = gritLpf1st[0][fCh].process(s);
                    }
                    else if (mode == 1) // MELODIC (12 dB/oct HPF 220 Hz + 12 dB/oct LPF 8.5 kHz)
                    {
                        s = gritHpf2nd[1][fCh].process(s);
                        s = gritLpf2nd[1][fCh].process(s);
                    }
                    else // BACKING (18 dB/oct HPF 500 Hz + 18 dB/oct LPF 4.2 kHz)
                    {
                        s = gritHpf2nd[2][fCh].process(s);
                        s = gritHpf1st[2][fCh].process(s);
                        s = gritLpf2nd[2][fCh].process(s);
                        s = gritLpf1st[2][fCh].process(s);
                    }
                    d[i] = s;
                }
            }

            // 2x Oversampled non-linear saturation
            juce::dsp::AudioBlock<float> block(tempGritBuffer.getArrayOfWritePointers(), (size_t)numChannels, (size_t)numSamples);
            auto oversampledBlock = oversampling->processSamplesUp(block);

            for (size_t ch = 0; ch < oversampledBlock.getNumChannels(); ++ch)
            {
                float* data = oversampledBlock.getChannelPointer(ch);
                size_t overSamples = oversampledBlock.getNumSamples();
                for (size_t i = 0; i < overSamples; ++i)
                {
                    float x = data[i];
                    if (mode == 0) // AGGRESSIVE: dense asymmetrical diode/tube overdrive (drive 3.2, bias 0.15)
                    {
                        float in = x * 3.2f;
                        float biased = in + 0.15f;
                        float sat = std::tanh(biased) - std::tanh(0.15f);
                        data[i] = (sat - 0.05f * sat * sat * sat) * 0.90f;
                    }
                    else if (mode == 1) // MELODIC: soft triode/tape saturation (drive 1.7, dominant 2nd harmonic)
                    {
                        float in = x * 1.7f;
                        float sat = in + 0.08f * in * in; // warm 2nd harmonic
                        data[i] = std::tanh(sat * 0.95f) * 0.85f;
                    }
                    else // BACKING: moderate console saturation (drive 2.2, soft peak limiting)
                    {
                        float in = x * 2.2f;
                        float sat = std::tanh(in);
                        sat = sat - 0.08f * sat * sat * sat; // console tape compression
                        data[i] = std::clamp(sat, -0.92f, 0.92f) * 0.82f;
                    }
                }
            }

            oversampling->processSamplesDown(block);

            // Parallel blend into main buffer before De-Esser
            for (int i = 0; i < numSamples; ++i)
            {
                float curMaxGain = gritMaxGainSmoothed.getNextValue();
                float curBlend = gritBlendSmoothed.getNextValue();
                float wetGain = curBlend * curMaxGain;

                for (int ch = 0; ch < numChannels; ++ch)
                {
                    buffer.getWritePointer(ch)[i] += tempGritBuffer.getReadPointer(ch)[i] * wetGain;
                }
            }
        }

        // -------------------------------------------------------------
        // Stage 4: SPLIT-BAND DYNAMIC BELL DE-ESSER (7800 Hz, Q=2.2, SC 8.0 kHz Q=2.5)
        // Strictly placed AFTER summing parallel saturation to tame sibilants without ducking chest/mids
        // -------------------------------------------------------------
        float maxDeEssDb = (currentMode == 2) ? 9.0f : 6.0f; // -9.0 dB Backing, -6.0 dB Lead
        float blockDeEssDb = 0.0f;

        if (pDeEsserAmount > 0.001f)
        {
            float deEssThreshLin = 0.08f; // ~ -22 dBFS sibilance detection floor
            SatBiquad bellCoeffs;

            for (int i = 0; i < numSamples; ++i)
            {
                float sibilancePeak = 0.0f;
                for (int ch = 0; ch < numChannels; ++ch)
                {
                    float s = buffer.getSample(ch, i);
                    float bp = deEssFilter[ch < 2 ? ch : 0].processSample(s);
                    sibilancePeak = std::max(sibilancePeak, std::abs(bp));
                }

                if (sibilancePeak > deEssEnv)
                    deEssEnv = deEssAlphaAtk * deEssEnv + (1.0f - deEssAlphaAtk) * sibilancePeak;
                else
                    deEssEnv = deEssAlphaRel * deEssEnv + (1.0f - deEssAlphaRel) * sibilancePeak;

                float grDb = 0.0f;
                if (deEssEnv > deEssThreshLin)
                {
                    float overDb = 20.0f * std::log10(deEssEnv / deEssThreshLin);
                    grDb = overDb * 1.5f * pDeEsserAmount;
                    grDb = std::min(grDb, maxDeEssDb);
                }

                blockDeEssDb = std::max(blockDeEssDb, grDb);

                // Update dynamic bell coefficients every 8 samples (sub-block optimization, zipper-free)
                if ((i & 7) == 0)
                {
                    bellCoeffs = (grDb > 0.05f)
                        ? SatBiquad::makePeak(currentSampleRate, 8000.0f, 1.8f, -grDb)
                        : SatBiquad();
                }

                for (int ch = 0; ch < numChannels; ++ch)
                {
                    float* d = buffer.getWritePointer(ch);
                    d[i] = deEssBell[ch < 2 ? ch : 0].processWithCoeffs(bellCoeffs, d[i]);
                }
            }
        }
        else
        {
            for (int ch = 0; ch < 2; ++ch)
                deEssBell[ch].reset();
            deEssEnv = 0.0f;
        }
        deEsserGRDb.store(blockDeEssDb, std::memory_order_relaxed);
    }

    float getCurrentLevelerGR() const noexcept { return comp1GRDb.load(std::memory_order_relaxed); }
    float getCurrentPunchGR() const noexcept { return comp2GRDb.load(std::memory_order_relaxed); }
    float getCurrentDeEsserGR() const noexcept { return deEsserGRDb.load(std::memory_order_relaxed); }

private:
    static inline float calculateKneeGR(float inputDb, float threshDb, float kneeDb, float slope) noexcept
    {
        float overDb = inputDb - threshDb;
        if (overDb <= -kneeDb * 0.5f)
            return 0.0f;
        if (overDb < kneeDb * 0.5f)
        {
            float k = overDb + kneeDb * 0.5f;
            return slope * (k * k) / (2.0f * kneeDb);
        }
        return slope * overDb;
    }

    void applyModeTargets(int mode, bool immediate)
    {
        float tOpto = -18.0f;
        float mOpto = 10.0f;
        float tVca = -14.0f;
        float mVca = 4.5f;
        float maxGritGain = 0.398107f; // -8.0 dBFS (mode 0)

        if (mode == 0) // AGGRESSIVE / SCREAM
        {
            tOpto = -22.0f;
            mOpto = 13.5f;
            tVca = -16.0f;
            mVca = 6.5f;
            maxGritGain = 0.398107f; // -8.0 dBFS
        }
        else if (mode == 1) // MELODIC / CLEAN
        {
            tOpto = -18.0f;
            mOpto = 10.0f; // Capped to 10 dB in zero-UI
            tVca = -14.0f;
            mVca = 4.5f;
            maxGritGain = 0.281838f; // -11.0 dBFS
        }
        else // BACKING / HARMONY (mode == 2)
        {
            tOpto = -24.0f;
            mOpto = 14.0f;
            tVca = -11.0f;
            mVca = 2.0f; // Soft peak limiter without consonant poke
            maxGritGain = 0.251188f; // -12.0 dBFS
        }

        activeMode = mode;

        if (immediate)
        {
            threshOptoSmoothed.setCurrentAndTargetValue(tOpto);
            maxGROptoSmoothed.setCurrentAndTargetValue(mOpto);
            threshVcaSmoothed.setCurrentAndTargetValue(tVca);
            maxGRVcaSmoothed.setCurrentAndTargetValue(mVca);
            gritMaxGainSmoothed.setCurrentAndTargetValue(maxGritGain);
            gritBlendSmoothed.setCurrentAndTargetValue(pGritBlend);
        }
        else
        {
            threshOptoSmoothed.setTargetValue(tOpto);
            maxGROptoSmoothed.setTargetValue(mOpto);
            threshVcaSmoothed.setTargetValue(tVca);
            maxGRVcaSmoothed.setTargetValue(mVca);
            gritMaxGainSmoothed.setTargetValue(maxGritGain);
        }
    }

    double currentSampleRate { 44100.0 };
    int currentMode { 0 };
    int activeMode { 0 };
    float pDeEsserAmount { 0.4f };
    float pGritBlend { 0.0f };

    // Cascade 1: Opto Leveler
    float comp1AlphaAtk { 0.0f };
    float comp1AlphaRel { 0.0f };
    float comp1Env { 0.0f };
    std::atomic<float> comp1GRDb { 0.0f };
    juce::dsp::IIR::Filter<float> scHpfOpto[2];
    juce::SmoothedValue<float> threshOptoSmoothed;
    juce::SmoothedValue<float> maxGROptoSmoothed;

    // Cascade 2: VCA Fast Transient Punch
    float comp2AlphaAtk { 0.0f };
    float comp2AlphaRel { 0.0f };
    float comp2Env { 0.0f };
    std::atomic<float> comp2GRDb { 0.0f };
    juce::dsp::IIR::Filter<float> scHpfVca[2];
    juce::SmoothedValue<float> threshVcaSmoothed;
    juce::SmoothedValue<float> maxGRVcaSmoothed;

    // De-Esser
    float deEssAlphaAtk { 0.0f };
    float deEssAlphaRel { 0.0f };
    float deEssEnv { 0.0f };
    std::atomic<float> deEsserGRDb { 0.0f };
    juce::dsp::IIR::Filter<float> deEssFilter[2];
    SatBiquad deEssBell[2];

    // Adaptive Saturation (Grit / Overdrive)
    SatBiquad gritHpf2nd[3][2];
    SatFirstOrder gritHpf1st[3][2];
    SatBiquad gritLpf2nd[3][2];
    SatFirstOrder gritLpf1st[3][2];
    juce::SmoothedValue<float> gritMaxGainSmoothed;
    juce::SmoothedValue<float> gritBlendSmoothed;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    juce::AudioBuffer<float> tempGritBuffer;
};

} // namespace AsanovSound
