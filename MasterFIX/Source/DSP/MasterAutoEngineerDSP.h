#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <algorithm>

namespace MasterFixDSP
{

/**
 * MasterAutoEngineerDSP:
 * Zero-Latency Automated Mastering Assistant inserted between MasterBusFoundationDSP and MasterPumpChainDSP.
 *
 * Modes:
 * - 0 (OFF):   Bypassed cleanly (50 ms clickless crossfade).
 * - 1 (SOFT):  50% gentle spectral tilt, dynamic control, stereo width match, warmth & upward micro-density.
 * - 2 (MATCH): 100% studio-calibrated balance matching commercial rock/metal targets.
 *
 * Modules:
 * 1. 6-Band Active-Gated Auto-Spectral EQ (3.2 s adaptation, +/-3.0 dB max, loudness-compensated).
 * 2. 2-Band Zero-Crossover Dynamic Control (165 Hz palm-mute/chug guard + 5.8 kHz cymbal/harsh tamer).
 * 3. 2-Band Auto-Stereo Width Matcher (90-400 Hz & 400 Hz-12 kHz) with Phase Correlation Guard
 *    and Mono-Safe Side-Only Allpass Micro-Decorrelator for ultra-narrow mixes.
 * 4. Subtle Analog Tape/Transformer Harmonic Saturation + Upward Parallel Micro-Density (tightens LRA).
 */
class MasterAutoEngineerDSP
{
public:
    static constexpr int kNumEqBands = 6;

    struct AutoBiquad
    {
        float b0 { 1.0f }, b1 { 0.0f }, b2 { 0.0f };
        float a1 { 0.0f }, a2 { 0.0f };
        double z1 { 0.0 }, z2 { 0.0 };

        void reset() noexcept { z1 = 0.0; z2 = 0.0; }

        inline float process(float in) noexcept
        {
            const double x = static_cast<double>(in);
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return static_cast<float>(y);
        }

        void setupBandpass(float fc, float q, float sr) noexcept
        {
            fc = std::clamp(fc, 20.0f, sr * 0.45f);
            q = std::max(0.2f, q);
            const float w0 = 2.0f * 3.14159265358979323846f * (fc / sr);
            const float cosW = std::cos(w0);
            const float sinW = std::sin(w0);
            const float alpha = sinW / (2.0f * q);
            const float a0 = 1.0f + alpha;
            b0 = alpha / a0;
            b1 = 0.0f;
            b2 = -alpha / a0;
            a1 = (-2.0f * cosW) / a0;
            a2 = (1.0f - alpha) / a0;
        }

        void setupPeaking(float fc, float q, float gainDb, float sr) noexcept
        {
            fc = std::clamp(fc, 20.0f, sr * 0.45f);
            q = std::max(0.2f, q);
            if (std::abs(gainDb) < 0.02f)
            {
                b0 = 1.0f; b1 = 0.0f; b2 = 0.0f; a1 = 0.0f; a2 = 0.0f;
                return;
            }
            const float A = std::pow(10.0f, gainDb / 40.0f);
            const float w0 = 2.0f * 3.14159265358979323846f * (fc / sr);
            const float cosW = std::cos(w0);
            const float sinW = std::sin(w0);
            const float alpha = sinW / (2.0f * q);
            const float a0 = 1.0f + alpha / A;
            b0 = (1.0f + alpha * A) / a0;
            b1 = (-2.0f * cosW) / a0;
            b2 = (1.0f - alpha * A) / a0;
            a1 = (-2.0f * cosW) / a0;
            a2 = (1.0f - alpha / A) / a0;
        }

        void setupLowShelf(float fc, float slopeQ, float gainDb, float sr) noexcept
        {
            fc = std::clamp(fc, 20.0f, sr * 0.45f);
            if (std::abs(gainDb) < 0.02f)
            {
                b0 = 1.0f; b1 = 0.0f; b2 = 0.0f; a1 = 0.0f; a2 = 0.0f;
                return;
            }
            const float A = std::pow(10.0f, gainDb / 40.0f);
            const float w0 = 2.0f * 3.14159265358979323846f * (fc / sr);
            const float cosW = std::cos(w0);
            const float sinW = std::sin(w0);
            const float alpha = sinW / (2.0f * std::max(0.3f, slopeQ));
            const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;
            const float a0 = (A + 1.0f) + (A - 1.0f) * cosW + twoSqrtAAlpha;
            b0 = (A * ((A + 1.0f) - (A - 1.0f) * cosW + twoSqrtAAlpha)) / a0;
            b1 = (2.0f * A * ((A - 1.0f) - (A + 1.0f) * cosW)) / a0;
            b2 = (A * ((A + 1.0f) - (A - 1.0f) * cosW - twoSqrtAAlpha)) / a0;
            a1 = (-2.0f * ((A - 1.0f) + (A + 1.0f) * cosW)) / a0;
            a2 = ((A + 1.0f) + (A - 1.0f) * cosW - twoSqrtAAlpha) / a0;
        }

        void setupHighPass(float fc, float q, float sr) noexcept
        {
            fc = std::clamp(fc, 15.0f, sr * 0.45f);
            q = std::max(0.2f, q);
            const float w0 = 2.0f * 3.14159265358979323846f * (fc / sr);
            const float cosW = std::cos(w0);
            const float sinW = std::sin(w0);
            const float alpha = sinW / (2.0f * q);
            const float a0 = 1.0f + alpha;
            b0 = ((1.0f + cosW) * 0.5f) / a0;
            b1 = (-(1.0f + cosW)) / a0;
            b2 = ((1.0f + cosW) * 0.5f) / a0;
            a1 = (-2.0f * cosW) / a0;
            a2 = (1.0f - alpha) / a0;
        }

        void setupLowPass(float fc, float q, float sr) noexcept
        {
            fc = std::clamp(fc, 20.0f, sr * 0.45f);
            q = std::max(0.2f, q);
            const float w0 = 2.0f * 3.14159265358979323846f * (fc / sr);
            const float cosW = std::cos(w0);
            const float sinW = std::sin(w0);
            const float alpha = sinW / (2.0f * q);
            const float a0 = 1.0f + alpha;
            b0 = ((1.0f - cosW) * 0.5f) / a0;
            b1 = (1.0f - cosW) / a0;
            b2 = ((1.0f - cosW) * 0.5f) / a0;
            a1 = (-2.0f * cosW) / a0;
            a2 = (1.0f - alpha) / a0;
        }

        void setupAllpass(float fc, float sr) noexcept
        {
            fc = std::clamp(fc, 40.0f, sr * 0.42f);
            const float w0 = 2.0f * 3.14159265358979323846f * (fc / sr);
            const float cosW = std::cos(w0);
            const float sinW = std::sin(w0);
            const float alpha = sinW / (2.0f * 0.7071f);
            const float a0 = 1.0f + alpha;
            b0 = (1.0f - alpha) / a0;
            b1 = (-2.0f * cosW) / a0;
            b2 = (1.0f + alpha) / a0;
            a1 = (-2.0f * cosW) / a0;
            a2 = (1.0f - alpha) / a0;
        }
    };

    MasterAutoEngineerDSP()
    {
        prepare(44100.0, 512);
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) noexcept
    {
        sr = (sampleRate > 8000.0) ? static_cast<float>(sampleRate) : 44100.0f;

        static constexpr float kBandFreqs[kNumEqBands] = { 50.0f, 125.0f, 300.0f, 1150.0f, 3200.0f, 9000.0f };
        static constexpr float kBandQs[kNumEqBands]    = { 1.0f,  1.1f,   1.1f,   0.9f,    1.0f,    0.9f };

        for (int b = 0; b < kNumEqBands; ++b)
        {
            detFilters[(size_t)b].setupBandpass(kBandFreqs[b], kBandQs[b], sr);
            eqFiltersL[(size_t)b].setupPeaking(kBandFreqs[b], kBandQs[b], 0.0f, sr);
            eqFiltersR[(size_t)b].setupPeaking(kBandFreqs[b], kBandQs[b], 0.0f, sr);
        }

        // Dynamic Control (2 zero-crossover bands)
        dynLowDetL.setupBandpass(165.0f, 1.3f, sr);
        dynLowDetR.setupBandpass(165.0f, 1.3f, sr);
        dynHighDetL.setupBandpass(5800.0f, 1.4f, sr);
        dynHighDetR.setupBandpass(5800.0f, 1.4f, sr);

        dynLowFilterL.setupPeaking(165.0f, 1.1f, 0.0f, sr);
        dynLowFilterR.setupPeaking(165.0f, 1.1f, 0.0f, sr);
        dynHighFilterL.setupPeaking(5800.0f, 1.1f, 0.0f, sr);
        dynHighFilterR.setupPeaking(5800.0f, 1.1f, 0.0f, sr);

        // Stereo Width Analyzer & Crossover (on Side only, 350 Hz)
        widthLowDetM.setupBandpass(145.0f, 0.75f, sr);
        widthLowDetS.setupBandpass(145.0f, 0.75f, sr);
        widthHighDetM.setupHighPass(350.0f, 0.7071f, sr);
        widthHighDetS.setupHighPass(350.0f, 0.7071f, sr);

        sideXoverLP.setupLowPass(350.0f, 0.7071f, sr);
        sideXoverHP.setupHighPass(350.0f, 0.7071f, sr);

        // Micro-Decorrelator (Side-only > 320 Hz, 100% mono-cancelling)
        decorrHpf.setupHighPass(320.0f, 0.7071f, sr);
        decorrApL.setupAllpass(680.0f, sr);
        decorrApR.setupAllpass(1820.0f, sr);

        // DC blocker after gentle asymmetric warmth
        dcBlockL.setupHighPass(16.0f, 0.7071f, sr);
        dcBlockR.setupHighPass(16.0f, 0.7071f, sr);

        // Time constants
        gateAlphaFast = std::exp(-1.0f / (0.050f * sr)); // 50 ms gate rms
        specAlphaSlow = std::exp(-1.0f / (3.000f * sr)); // 3.0 s spectral memory
        corrAlphaSlow = std::exp(-1.0f / (1.200f * sr)); // 1.2 s stereo memory
        dynLowAtk  = std::exp(-1.0f / (0.008f * sr));
        dynLowRel  = std::exp(-1.0f / (0.075f * sr));
        dynHighAtk = std::exp(-1.0f / (0.003f * sr));
        dynHighRel = std::exp(-1.0f / (0.055f * sr));
        upAtk      = std::exp(-1.0f / (0.010f * sr));
        upRel      = std::exp(-1.0f / (0.120f * sr));

        modeMixSmoothed.reset(sr, 0.050);
        modeMixSmoothed.setCurrentAndTargetValue(0.0f);

        reset();
    }

    void reset() noexcept
    {
        for (int b = 0; b < kNumEqBands; ++b)
        {
            detFilters[(size_t)b].reset();
            eqFiltersL[(size_t)b].reset();
            eqFiltersR[(size_t)b].reset();
            bandEnergy[(size_t)b] = 1e-6f;
            currentEqGainDb[(size_t)b] = 0.0f;
            appliedEqGainDb[(size_t)b] = 0.0f;
        }

        dynLowDetL.reset(); dynLowDetR.reset();
        dynHighDetL.reset(); dynHighDetR.reset();
        dynLowFilterL.reset(); dynLowFilterR.reset();
        dynHighFilterL.reset(); dynHighFilterR.reset();

        widthLowDetM.reset(); widthLowDetS.reset();
        widthHighDetM.reset(); widthHighDetS.reset();
        sideXoverLP.reset(); sideXoverHP.reset();
        decorrHpf.reset(); decorrApL.reset(); decorrApR.reset();
        dcBlockL.reset(); dcBlockR.reset();

        gateEnvSq = 0.0f;
        broadbandEnergy = 1e-6f;
        dynLowEnv = 0.0f;
        dynHighEnv = 0.0f;
        upCompEnv = 0.0f;
        lastDynLowCutDb = 0.0f;
        lastDynHighCutDb = 0.0f;

        midLowPow = 1e-6f; sideLowPow = 1e-7f;
        midHighPow = 1e-6f; sideHighPow = 1e-7f;
        corrLRPow = 0.0f; corrLLPow = 1e-6f; corrRRPow = 1e-6f;
        currentSideLowGain = 1.0f;
        currentSideHighGain = 1.0f;
        currentDecorrMix = 0.0f;
        controlUpdateCountdown = 0;
    }

    void setParameters(int autoModeIndex, int genreProfileIndex) noexcept
    {
        autoMode = std::clamp(autoModeIndex, 0, 2);
        genreProfile = std::clamp(genreProfileIndex, 0, 2);

        const float targetMix = (autoMode == 0) ? 0.0f : (autoMode == 1 ? 0.50f : 1.00f);
        modeMixSmoothed.setTargetValue(targetMix);
    }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        if (numSamples <= 0 || numChannels <= 0)
            return;

        if (!modeMixSmoothed.isSmoothing() && modeMixSmoothed.getCurrentValue() <= 0.0001f)
            return;

        float* lData = buffer.getWritePointer(0);
        float* rData = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        // Genre-calibrated target bandpass offsets (dB relative to Band 1 = 125 Hz)
        // Calibrated from commercial studio reference & rock/metal mastering standards
        float targetBandRelDb[kNumEqBands];
        float targetSideMidLowDb  = -6.5f;
        float targetSideMidHighDb = -5.2f;

        if (genreProfile == 0) // MODERN METAL / CORE
        {
            targetBandRelDb[0] = -2.8f; // 50 Hz (tight sub)
            targetBandRelDb[1] =  0.0f; // 125 Hz (punch reference)
            targetBandRelDb[2] = -3.0f; // 300 Hz (scooped/clean low-mid)
            targetBandRelDb[3] = -2.6f; // 1150 Hz (tight growl)
            targetBandRelDb[4] = -6.2f; // 3200 Hz (guitar attack)
            targetBandRelDb[5] = -11.4f; // 9000 Hz (controlled air)
            targetSideMidLowDb  = -6.5f;
            targetSideMidHighDb = -5.0f;
        }
        else if (genreProfile == 1) // HARD / RADIO ROCK (Default, calibrated to commercial rock ref)
        {
            targetBandRelDb[0] = -2.4f; // 50 Hz
            targetBandRelDb[1] =  0.0f; // 125 Hz
            targetBandRelDb[2] = -2.5f; // 300 Hz
            targetBandRelDb[3] = -2.8f; // 1150 Hz
            targetBandRelDb[4] = -6.7f; // 3200 Hz
            targetBandRelDb[5] = -11.9f; // 9000 Hz
            targetSideMidLowDb  = -6.5f;
            targetSideMidHighDb = -5.2f;
        }
        else // VINTAGE / INDIE
        {
            targetBandRelDb[0] = -2.6f; // 50 Hz
            targetBandRelDb[1] =  0.0f; // 125 Hz
            targetBandRelDb[2] = -1.8f; // 300 Hz (warmer low-mids)
            targetBandRelDb[3] = -3.2f; // 1150 Hz
            targetBandRelDb[4] = -7.6f; // 3200 Hz
            targetBandRelDb[5] = -13.2f; // 9000 Hz (warm analog top roll-off)
            targetSideMidLowDb  = -7.5f;
            targetSideMidHighDb = -6.8f;
        }

        static constexpr float kBandFreqs[kNumEqBands] = { 50.0f, 125.0f, 300.0f, 1150.0f, 3200.0f, 9000.0f };
        static constexpr float kBandQs[kNumEqBands]    = { 1.0f,  1.1f,   1.1f,   0.9f,    1.0f,    0.9f };

        for (int i = 0; i < numSamples; ++i)
        {
            const float mixAmt = modeMixSmoothed.getNextValue();
            const float inL = sanitizeFloat(lData[i]);
            const float inR = (rData != nullptr) ? sanitizeFloat(rData[i]) : inL;

            const float midIn  = 0.5f * (inL + inR);
            const float sideIn = 0.5f * (inL - inR);

            // 1. Active Gate (-26 dBFS broadband music activity threshold)
            const float instSq = 0.5f * (inL * inL + inR * inR);
            gateEnvSq = gateAlphaFast * gateEnvSq + (1.0f - gateAlphaFast) * instSq;
            const bool isMusicActive = (gateEnvSq > 0.0025f); // > -26 dBFS RMS

            // Always run detectors so biquad state remains phase-continuous
            float bandOut[kNumEqBands];
            for (int b = 0; b < kNumEqBands; ++b)
                bandOut[b] = detFilters[(size_t)b].process(midIn);

            const float dl = 0.5f * (dynLowDetL.process(inL) + dynLowDetR.process(inR));
            const float dh = 0.5f * (dynHighDetL.process(inL) + dynHighDetR.process(inR));

            const float wLowM  = widthLowDetM.process(midIn);
            const float wLowS  = widthLowDetS.process(sideIn);
            const float wHighM = widthHighDetM.process(midIn);
            const float wHighS = widthHighDetS.process(sideIn);

            if (isMusicActive)
            {
                broadbandEnergy = specAlphaSlow * broadbandEnergy + (1.0f - specAlphaSlow) * instSq;
                for (int b = 0; b < kNumEqBands; ++b)
                    bandEnergy[(size_t)b] = specAlphaSlow * bandEnergy[(size_t)b] + (1.0f - specAlphaSlow) * (bandOut[b] * bandOut[b]);

                midLowPow   = corrAlphaSlow * midLowPow   + (1.0f - corrAlphaSlow) * (wLowM * wLowM);
                sideLowPow  = corrAlphaSlow * sideLowPow  + (1.0f - corrAlphaSlow) * (wLowS * wLowS);
                midHighPow  = corrAlphaSlow * midHighPow  + (1.0f - corrAlphaSlow) * (wHighM * wHighM);
                sideHighPow = corrAlphaSlow * sideHighPow + (1.0f - corrAlphaSlow) * (wHighS * wHighS);

                corrLRPow = corrAlphaSlow * corrLRPow + (1.0f - corrAlphaSlow) * (inL * inR);
                corrLLPow = corrAlphaSlow * corrLLPow + (1.0f - corrAlphaSlow) * (inL * inL);
                corrRRPow = corrAlphaSlow * corrRRPow + (1.0f - corrAlphaSlow) * (inR * inR);
            }

            // 2. 2-Band Dynamic Burst Envelopes (fast sample-rate tracking relative to broadband mix level)
            const float dlAbs = std::abs(dl);
            dynLowEnv = (dlAbs > dynLowEnv) ? (dynLowAtk * dynLowEnv + (1.0f - dynLowAtk) * dlAbs)
                                            : (dynLowRel * dynLowEnv + (1.0f - dynLowRel) * dlAbs);

            const float dhAbs = std::abs(dh);
            dynHighEnv = (dhAbs > dynHighEnv) ? (dynHighAtk * dynHighEnv + (1.0f - dynHighAtk) * dhAbs)
                                              : (dynHighRel * dynHighEnv + (1.0f - dynHighRel) * dhAbs);

            // Periodic coefficient updates every 32 samples (saves CPU, totally smooth)
            if (controlUpdateCountdown <= 0)
            {
                controlUpdateCountdown = 32;

                // A. Auto-Spectral EQ targets relative to Band 1 (125 Hz)
                const float refBandDb = 10.0f * std::log10(std::max(1e-9f, bandEnergy[1]));
                for (int b = 0; b < kNumEqBands; ++b)
                {
                    const float curDb = 10.0f * std::log10(std::max(1e-9f, bandEnergy[(size_t)b]));
                    const float actualRel = curDb - refBandDb;
                    float desiredCorr = (targetBandRelDb[b] - actualRel) * 0.85f * mixAmt;

                    // Clamp correction cleanly: sub allows up to -4.5 / +1.5 dB, others +/-3.0 dB
                    if (b == 0)
                        desiredCorr = std::clamp(desiredCorr, -4.5f, 1.5f);
                    else
                        desiredCorr = std::clamp(desiredCorr, -3.0f, 3.0f);

                    currentEqGainDb[(size_t)b] += 0.05f * (desiredCorr - currentEqGainDb[(size_t)b]);
                    if (std::abs(currentEqGainDb[(size_t)b] - appliedEqGainDb[(size_t)b]) > 0.06f)
                    {
                        appliedEqGainDb[(size_t)b] = currentEqGainDb[(size_t)b];
                        if (b == 0)
                        {
                            eqFiltersL[0].setupLowShelf(65.0f, 0.707f, appliedEqGainDb[0], sr);
                            eqFiltersR[0].setupLowShelf(65.0f, 0.707f, appliedEqGainDb[0], sr);
                        }
                        else
                        {
                            eqFiltersL[(size_t)b].setupPeaking(kBandFreqs[b], kBandQs[b], appliedEqGainDb[(size_t)b], sr);
                            eqFiltersR[(size_t)b].setupPeaking(kBandFreqs[b], kBandQs[b], appliedEqGainDb[(size_t)b], sr);
                        }
                    }
                }

                // B. 2-Band Dynamic EQ (Palm-Mute Chug 165 Hz & Harshness 5.8 kHz)
                const float mixRms = std::sqrt(std::max(1e-9f, broadbandEnergy));
                const float lowRatio = dynLowEnv / std::max(1e-4f, mixRms * 0.42f);
                const float targetLowCutDb = (lowRatio > 1.0f) ? -std::min(2.8f, (lowRatio - 1.0f) * 2.2f) * mixAmt : 0.0f;
                if (std::abs(targetLowCutDb - lastDynLowCutDb) > 0.08f)
                {
                    lastDynLowCutDb = targetLowCutDb;
                    dynLowFilterL.setupPeaking(165.0f, 1.1f, lastDynLowCutDb, sr);
                    dynLowFilterR.setupPeaking(165.0f, 1.1f, lastDynLowCutDb, sr);
                }

                const float highRatio = dynHighEnv / std::max(1e-4f, mixRms * 0.22f);
                const float targetHighCutDb = (highRatio > 1.0f) ? -std::min(2.5f, (highRatio - 1.0f) * 2.0f) * mixAmt : 0.0f;
                if (std::abs(targetHighCutDb - lastDynHighCutDb) > 0.08f)
                {
                    lastDynHighCutDb = targetHighCutDb;
                    dynHighFilterL.setupPeaking(5800.0f, 1.1f, lastDynHighCutDb, sr);
                    dynHighFilterR.setupPeaking(5800.0f, 1.1f, lastDynHighCutDb, sr);
                }

                // C. 2-Band Auto-Stereo Width & Correlation Guard
                const float corr = corrLRPow / std::sqrt(std::max(1e-12f, corrLLPow * corrRRPow));
                const float corrGuard = std::clamp((corr - 0.22f) / 0.25f, 0.0f, 1.0f);

                const float smLowDb  = 10.0f * std::log10(std::max(1e-9f, sideLowPow) / std::max(1e-9f, midLowPow));
                const float smHighDb = 10.0f * std::log10(std::max(1e-9f, sideHighPow) / std::max(1e-9f, midHighPow));

                const float boostLowDb  = std::clamp((targetSideMidLowDb  - smLowDb)  * 0.90f * corrGuard * mixAmt, 0.0f, 4.5f);
                const float boostHighDb = std::clamp((targetSideMidHighDb - smHighDb) * 0.95f * corrGuard * mixAmt, 0.0f, 5.5f);

                const float tgtLowLin  = std::pow(10.0f, boostLowDb * 0.05f);
                const float tgtHighLin = std::pow(10.0f, boostHighDb * 0.05f);
                currentSideLowGain  += 0.05f * (tgtLowLin - currentSideLowGain);
                currentSideHighGain += 0.05f * (tgtHighLin - currentSideHighGain);

                // Side-only Allpass Micro-Decorrelator engages softly if mix is narrower than commercial rock standard
                float tgtDecorr = 0.0f;
                if (smHighDb < -6.5f && corr > 0.62f)
                    tgtDecorr = std::clamp((-6.5f - smHighDb) / 8.0f, 0.0f, 1.0f) * 0.14f * mixAmt;
                currentDecorrMix += 0.04f * (tgtDecorr - currentDecorrMix);
            }
            controlUpdateCountdown--;

            // 3. Apply 6-Band Spectral EQ + 2-Band Dynamic Control to L & R
            float procL = inL;
            float procR = inR;
            for (int b = 0; b < kNumEqBands; ++b)
            {
                procL = eqFiltersL[(size_t)b].process(procL);
                procR = eqFiltersR[(size_t)b].process(procR);
            }
            procL = dynLowFilterL.process(procL);
            procR = dynLowFilterR.process(procR);
            procL = dynHighFilterL.process(procL);
            procR = dynHighFilterR.process(procR);

            // Loudness compensation for spectral EQ so overall level never drifts unexpectedly
            const float avgEqDelta = 0.25f * appliedEqGainDb[0] + 0.25f * appliedEqGainDb[1]
                                   + 0.20f * appliedEqGainDb[2] + 0.15f * appliedEqGainDb[3]
                                   + 0.10f * appliedEqGainDb[4] + 0.05f * appliedEqGainDb[5];
            const float compLin = std::pow(10.0f, -avgEqDelta * 0.45f * 0.05f);
            procL *= compLin;
            procR *= compLin;

            // 4. Apply 2-Band Auto-Stereo Width + Mono-Safe Side Micro-Decorrelator (strictly above Mono-Maker)
            if (rData != nullptr)
            {
                const float mid  = 0.5f * (procL + procR);
                const float side = 0.5f * (procL - procR);

                const float sideLow  = sideXoverLP.process(side);
                const float sideHigh = sideXoverHP.process(side);
                float newSide = sideLow * currentSideLowGain + sideHigh * currentSideHighGain;

                if (currentDecorrMix > 0.0005f)
                {
                    const float hpMid = decorrHpf.process(mid);
                    const float apDiff = decorrApL.process(hpMid) - decorrApR.process(hpMid);
                    newSide += apDiff * currentDecorrMix;
                }

                procL = mid + newSide;
                procR = mid - newSide;
            }

            // 5. Upward Parallel Micro-Density (tightens LRA between verse & chorus without squashing peaks)
            const float dryPeak = std::max(std::abs(procL), std::abs(procR));
            upCompEnv = (dryPeak > upCompEnv) ? (upAtk * upCompEnv + (1.0f - upAtk) * dryPeak)
                                              : (upRel * upCompEnv + (1.0f - upRel) * dryPeak);

            // Gate at -52 dBFS (0.0025f) so silence/noise floor is never lifted
            if (upCompEnv > 0.0025f)
            {
                // Threshold -26 dBFS (0.050f), Ratio 4:1 upward parallel branch at -13 dB blend
                float upGain = 1.0f;
                if (upCompEnv > 0.050f)
                    upGain = std::pow(0.050f / upCompEnv, 0.75f);
                const float parallelBlend = 0.22f * mixAmt; // Max ~-13.1 dB parallel body
                procL += (procL * upGain) * parallelBlend;
                procR += (procR * upGain) * parallelBlend;
            }

            // 6. Subtle Analog Tape / Transformer Harmonic Warmth (2nd + 3rd harmonics + DC block)
            const float satAmt = 0.018f * mixAmt;
            const float xL = std::clamp(procL, -1.5f, 1.5f);
            const float xR = std::clamp(procR, -1.5f, 1.5f);
            procL = dcBlockL.process(procL + satAmt * (xL * xL - 0.65f * xL * xL * xL));
            procR = dcBlockR.process(procR + satAmt * (xR * xR - 0.65f * xR * xR * xR));

            lData[i] = sanitizeFloat(procL);
            if (rData != nullptr)
                rData[i] = sanitizeFloat(procR);
        }
    }

private:
    static inline float sanitizeFloat(float v) noexcept
    {
        const uint32_t bits = std::bit_cast<uint32_t>(v);
        if ((bits & 0x7f800000u) == 0x7f800000u)
            return 0.0f;
        return v;
    }

    float sr { 44100.0f };
    int autoMode { 0 };
    int genreProfile { 1 };
    juce::SmoothedValue<float> modeMixSmoothed;

    // 6-Band Auto-Spectral EQ
    std::array<AutoBiquad, kNumEqBands> detFilters;
    std::array<AutoBiquad, kNumEqBands> eqFiltersL;
    std::array<AutoBiquad, kNumEqBands> eqFiltersR;
    std::array<float, kNumEqBands> bandEnergy {};
    std::array<float, kNumEqBands> currentEqGainDb {};
    std::array<float, kNumEqBands> appliedEqGainDb {};

    // 2-Band Dynamic Control
    AutoBiquad dynLowDetL, dynLowDetR, dynHighDetL, dynHighDetR;
    AutoBiquad dynLowFilterL, dynLowFilterR, dynHighFilterL, dynHighFilterR;
    float dynLowEnv { 0.0f }, dynHighEnv { 0.0f };
    float lastDynLowCutDb { 0.0f }, lastDynHighCutDb { 0.0f };

    // Auto-Stereo Width & Micro-Decorrelator
    AutoBiquad widthLowDetM, widthLowDetS, widthHighDetM, widthHighDetS;
    AutoBiquad sideXoverLP, sideXoverHP;
    AutoBiquad decorrHpf, decorrApL, decorrApR;
    float midLowPow { 1e-6f }, sideLowPow { 1e-7f };
    float midHighPow { 1e-6f }, sideHighPow { 1e-7f };
    float corrLRPow { 0.0f }, corrLLPow { 1e-6f }, corrRRPow { 1e-6f };
    float currentSideLowGain { 1.0f }, currentSideHighGain { 1.0f }, currentDecorrMix { 0.0f };

    // Upward Micro-Density & Warmth DC Blocker
    float upCompEnv { 0.0f };
    AutoBiquad dcBlockL, dcBlockR;

    // Integrators & coeffs
    float gateEnvSq { 0.0f }, broadbandEnergy { 1e-6f };
    float gateAlphaFast { 0.999f }, specAlphaSlow { 0.9999f }, corrAlphaSlow { 0.9999f };
    float dynLowAtk { 0.99f }, dynLowRel { 0.999f }, dynHighAtk { 0.99f }, dynHighRel { 0.999f };
    float upAtk { 0.99f }, upRel { 0.999f };
    int controlUpdateCountdown { 0 };

    JUCE_DECLARE_NON_COPYABLE(MasterAutoEngineerDSP)
};

} // namespace MasterFixDSP
