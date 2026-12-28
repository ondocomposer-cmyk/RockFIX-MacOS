#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace HatFix
{

/**
 * EqualizerDSP: Specialized FabFilter Pro-Q3 Style Hi-Hat Equalizer
 *
 * 1. Low Cut (50 Hz - 700 Hz, 24 dB/oct Butterworth):
 *    Cuts kick thump and snare fundamental (500-700 Hz), or set at 350-400 Hz for natural body.
 * 2. Body / Stick Clank (800 Hz - 1.3 kHz, +/-6.0 dB bipolar):
 *    - Down (-2...-3 dB at 900 Hz, Q = 1.8): Eliminates cheap "tin can / boxy" resonance.
 *    - Up (+1.5...+2.5 dB at 1.3 kHz, Q = 1.6): Enhances wooden stick contact snap.
 * 3. Poisonous Ringing Notch (3.5 - 4.5 kHz, center 4.0 kHz, Q = 5.0):
 *    Narrow surgical cut (0 to -6.0 dB, sweet spot -2...-4 dB) eliminating ear-fatiguing bell screech.
 * 4. Open Hat Taming (Dynamic EQ on 5 - 7 kHz, center 6.0 kHz, Q = 2.5):
 *    "Make Dynamic": Attenuates harshness by -2...-4 dB only during loud open hi-hat hits;
 *    leaves the spectrum 100% open on softer/closed hits.
 * 5. 12 kHz Air & Softness (+/-6.0 dB bipolar):
 *    - Up (+2.0...+3.5 dB High Shelf, Q = 0.85): Expensive open brilliance and air.
 *    - Down (-2.0...-4.0 dB Bell, Q = 1.3): Softens dry, abrasive metallic grit.
 * 6. Silent Ultrasonic High Cut (17 kHz, 12 dB/oct Butterworth, Q = 0.707):
 *    Operates silently in DSP without UI mention to eliminate ultrasonic digital noise.
 */
class EqualizerDSP
{
public:
    EqualizerDSP() = default;

    void prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        numChannels = spec.numChannels;

        for (auto& f : hpf1) f.reset();
        for (auto& f : hpf2) f.reset();
        for (auto& f : snareNotchFilter) f.reset();
        for (auto& f : lpf17k) f.reset();
        for (auto& f : bodyFilter) f.reset();
        for (auto& f : ringFilter) f.reset();
        for (auto& f : airFilter) f.reset();

        // Dynamic EQ sidechain ballistics: 1.5 ms attack, 50 ms release
        dynAttCoeff = 1.0f - std::exp(-1.0f / (0.0015f * (float)sampleRate));
        dynRelCoeff = 1.0f - std::exp(-1.0f / (0.0500f * (float)sampleRate));
        dynEnv[0] = dynEnv[1] = 0.0f;
        currentDynCutDb = 0.0f;

        setupSidechainBPF();
        dynFilter[0].reset();
        dynFilter[1].reset();

        // Stick Soft (Transient Shaper) + Ring Tamer (Dynamic 5.5 kHz De-Esser, Q = 1.2)
        stickTransientShaper.prepare(sampleRate);
        ringTamerBPF = SimpleBiquad::makeBPF(sampleRate, 5500.0, 1.2);
        ringTamerEnv = 0.0f;
        ringTamerFilter[0].reset();
        ringTamerFilter[1].reset();

        smoothStickSoft.reset(sampleRate, 0.015);
        smoothStickSoft.setCurrentAndTargetValue(std::clamp(currentStickSoftPct.load(std::memory_order_relaxed) * 0.01f, 0.0f, 1.0f));
        smoothRingTamer.reset(sampleRate, 0.015);
        smoothRingTamer.setCurrentAndTargetValue(std::clamp(currentRingTamerPct.load(std::memory_order_relaxed) * 0.01f, 0.0f, 1.0f));

        updateCoefficients(true);
    }

    void reset()
    {
        for (auto& f : hpf1) f.reset();
        for (auto& f : hpf2) f.reset();
        for (auto& f : snareNotchFilter) f.reset();
        for (auto& f : lpf17k) f.reset();
        for (auto& f : bodyFilter) f.reset();
        for (auto& f : ringFilter) f.reset();
        for (auto& f : airFilter) f.reset();

        dynEnv[0] = dynEnv[1] = 0.0f;
        currentDynCutDb = 0.0f;
        dynFilter[0].reset();
        dynFilter[1].reset();
        setupSidechainBPF();

        stickTransientShaper.reset();
        ringTamerEnv = 0.0f;
        ringTamerFilter[0].reset();
        ringTamerFilter[1].reset();
        ringTamerBPF = SimpleBiquad::makeBPF(sampleRate > 0.0 ? sampleRate : 44100.0, 5500.0, 1.2);
    }

    void setParameters(bool cutKick, bool cutSnare, float lowCutFreqHz, float body900Db, float ringCutDb, float openDynAmount, float airDb, bool bypassOn, float stickSoftPct = 0.0f, float ringTamerPct = 0.0f)
    {
        cutKickActive.store(cutKick, std::memory_order_relaxed);
        cutSnareActive.store(cutSnare, std::memory_order_relaxed);
        currentLowCutFreq.store(std::clamp(lowCutFreqHz, 50.0f, 700.0f), std::memory_order_relaxed);
        currentBodyDb.store(std::clamp(body900Db, -6.0f, 6.0f), std::memory_order_relaxed);
        currentRingCutDb.store(std::clamp(ringCutDb, -6.0f, 0.0f), std::memory_order_relaxed);
        currentOpenDynPct.store(std::clamp(openDynAmount, 0.0f, 100.0f), std::memory_order_relaxed);
        currentAirDb.store(std::clamp(airDb, -6.0f, 6.0f), std::memory_order_relaxed);
        currentStickSoftPct.store(std::clamp(stickSoftPct, 0.0f, 100.0f), std::memory_order_relaxed);
        currentRingTamerPct.store(std::clamp(ringTamerPct, 0.0f, 100.0f), std::memory_order_relaxed);
        bypassActive.store(bypassOn, std::memory_order_relaxed);

        paramsDirty.store(true, std::memory_order_release);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int totalNumSamples = buffer.getNumSamples();
        const int totalNumChannels = buffer.getNumChannels();

        if (totalNumSamples <= 0 || totalNumChannels <= 0)
            return;

        if (bypassActive.load(std::memory_order_relaxed))
            return;

        if (paramsDirty.exchange(false, std::memory_order_acquire))
            updateCoefficients(false);

        const int channelsToProcess = std::min(totalNumChannels, 2);

        // Dynamic EQ control calculation
        float dynPct = currentOpenDynPct.load(std::memory_order_relaxed) * 0.01f;
        const float dynThresholdDb = -20.0f; // Threshold for loud open hits

        for (int ch = 0; ch < channelsToProcess; ++ch)
        {
            juce::dsp::AudioBlock<float> block(buffer);
            auto singleChannelBlock = block.getSingleChannelBlock((size_t)ch);
            juce::dsp::ProcessContextReplacing<float> context(singleChannelBlock);

            // 1. HPF (350 Hz if cutKick, else 50 Hz)
            hpf1[ch].process(context);
            hpf2[ch].process(context);

            // 2. Snare Notch (220 Hz if cutSnare)
            snareNotchFilter[ch].process(context);

            // 3. Body (900 Hz)
            bodyFilter[ch].process(context);

            // 4. Ringing notch (4.0 kHz, Q = 5.0)
            ringFilter[ch].process(context);

            // 6. 12 kHz Air & Softness
            airFilter[ch].process(context);

            // 7. Silent 17 kHz Ultrasonic High Cut (12 dB/oct)
            lpf17k[ch].process(context);
        }

        // 8. Dynamic EQ (Open Hat Taming on 6.0 kHz, Q = 2.5)
        if (dynPct > 0.01f)
        {
            float maxBlockCut = 0.0f;
            for (int i = 0; i < totalNumSamples; ++i)
            {
                float inL = buffer.getSample(0, i);
                float inR = channelsToProcess > 1 ? buffer.getSample(1, i) : inL;
                float monoIn = 0.5f * (inL + inR);

                // Sidechain bandpass 6.0 kHz
                float bpSample = sidechainBPF.process(monoIn);
                float absBp = std::abs(bpSample);

                if (absBp > dynEnv[0])
                    dynEnv[0] += (absBp - dynEnv[0]) * dynAttCoeff;
                else
                    dynEnv[0] += (absBp - dynEnv[0]) * dynRelCoeff;

                float bpDb = juce::Decibels::gainToDecibels(std::max(1e-5f, dynEnv[0]), -80.0f);
                float cutDb = 0.0f;

                if (bpDb > dynThresholdDb)
                {
                    float over = bpDb - dynThresholdDb;
                    // Up to -4.0 dB reduction at 100% dyn control
                    cutDb = -std::min(4.0f * dynPct, over * 0.40f * dynPct);
                }

                if (-cutDb > maxBlockCut)
                    maxBlockCut = -cutDb;

                if ((i & 7) == 0) // Smooth coefficient updates every 8 samples
                {
                    dynFilter[0].setCoefficients(sampleRate, 6000.0, 2.5, cutDb);
                    dynFilter[1].setCoefficients(sampleRate, 6000.0, 2.5, cutDb);
                }

                buffer.setSample(0, i, dynFilter[0].process(inL));
                if (channelsToProcess > 1)
                    buffer.setSample(1, i, dynFilter[1].process(inR));
            }
            currentDynCutDb = currentDynCutDb * 0.70f + maxBlockCut * 0.30f;
        }
        else
        {
            currentDynCutDb = 0.0f;
        }

        // 9. Stick Transient Shaper (0 to -3.5 dB stick click softening) & 5.5 kHz Dynamic Ring Tamer (Q=1.2, 0 to -5.0 dB)
        smoothStickSoft.setTargetValue(std::clamp(currentStickSoftPct.load(std::memory_order_relaxed) * 0.01f, 0.0f, 1.0f));
        smoothRingTamer.setTargetValue(std::clamp(currentRingTamerPct.load(std::memory_order_relaxed) * 0.01f, 0.0f, 1.0f));

        const bool runStick = smoothStickSoft.isSmoothing() || smoothStickSoft.getTargetValue() > 0.002f;
        const bool runRingTamer = smoothRingTamer.isSmoothing() || smoothRingTamer.getTargetValue() > 0.002f;

        if (runStick || runRingTamer)
        {
            float* ch0 = buffer.getWritePointer(0);
            float* ch1 = (channelsToProcess > 1) ? buffer.getWritePointer(1) : nullptr;

            for (int i = 0; i < totalNumSamples; ++i)
            {
                const float stickAmt = smoothStickSoft.getNextValue();
                const float ringAmt  = smoothRingTamer.getNextValue();

                float sL = ch0[i];
                float sR = ch1 ? ch1[i] : sL;

                if (runStick)
                {
                    sL = stickTransientShaper.processSample(0, sL, stickAmt);
                    if (ch1)
                        sR = stickTransientShaper.processSample(1, sR, stickAmt);
                }

                if (runRingTamer)
                {
                    float monoRing = ch1 ? 0.5f * (sL + sR) : sL;
                    float bpSample = ringTamerBPF.process(monoRing);
                    float absBp = std::abs(bpSample);

                    if (absBp > ringTamerEnv)
                        ringTamerEnv += (absBp - ringTamerEnv) * dynAttCoeff;
                    else
                        ringTamerEnv += (absBp - ringTamerEnv) * dynRelCoeff;

                    float bpDb = juce::Decibels::gainToDecibels(std::max(1e-5f, ringTamerEnv), -80.0f);
                    constexpr float ringThreshDb = -22.0f;
                    float ringCutDb = 0.0f;

                    if (bpDb > ringThreshDb)
                    {
                        float over = bpDb - ringThreshDb;
                        ringCutDb = -std::min(5.0f * ringAmt, over * 0.50f * ringAmt);
                    }

                    if ((i & 7) == 0)
                    {
                        ringTamerFilter[0].setCoefficients(sampleRate, 5500.0, 1.2, ringCutDb);
                        ringTamerFilter[1].setCoefficients(sampleRate, 5500.0, 1.2, ringCutDb);
                    }

                    sL = ringTamerFilter[0].process(sL);
                    if (ch1)
                        sR = ringTamerFilter[1].process(sR);
                }

                ch0[i] = sL;
                if (ch1) ch1[i] = sR;
            }
        }
        else
        {
            smoothStickSoft.skip(totalNumSamples);
            smoothRingTamer.skip(totalNumSamples);
            ringTamerEnv *= std::exp(-(float)totalNumSamples / std::max(1.0f, 0.050f * (float)sampleRate));
        }

        // Mono In -> Stereo duplication
        if (totalNumChannels > 1 && channelsToProcess == 1)
        {
            buffer.copyFrom(1, 0, buffer, 0, 0, totalNumSamples);
        }
    }

    double getSampleRate() const noexcept { return sampleRate; }

    float getLowCutFreq() const noexcept { return currentLowCutFreq.load(std::memory_order_relaxed); }
    bool isCutKickActive() const noexcept { return cutKickActive.load(std::memory_order_relaxed); }
    bool isCutSnareActive() const noexcept { return cutSnareActive.load(std::memory_order_relaxed); }
    float getBodyDb() const noexcept { return currentBodyDb.load(std::memory_order_relaxed); }
    float getClickDb() const noexcept { return 0.0f; }
    float getRingCutDb() const noexcept { return currentRingCutDb.load(std::memory_order_relaxed); }
    float getOpenDynPct() const noexcept { return currentOpenDynPct.load(std::memory_order_relaxed); }
    float getStickSoftPct() const noexcept { return currentStickSoftPct.load(std::memory_order_relaxed); }
    float getRingTamerPct() const noexcept { return currentRingTamerPct.load(std::memory_order_relaxed); }
    float getAirDb() const noexcept { return currentAirDb.load(std::memory_order_relaxed); }
    float getCurrentDynReductionDb() const noexcept { return currentDynCutDb; }
    bool isBypassed() const noexcept { return bypassActive.load(std::memory_order_relaxed); }

    /**
     * Analytical magnitude response calculation for real-time visualizer curve.
     */
    float getMagnitudeForFrequency(float freq) const
    {
        if (bypassActive.load(std::memory_order_relaxed) || freq <= 1.0f)
            return 1.0f;

        double sr = sampleRate > 0.0 ? sampleRate : 44100.0;
        if (freq >= sr * 0.49)
            return 0.001f;

        bool cutKick = cutKickActive.load(std::memory_order_relaxed);
        bool cutSnare = cutSnareActive.load(std::memory_order_relaxed);
        float lowCut = currentLowCutFreq.load(std::memory_order_relaxed);
        float body   = currentBodyDb.load(std::memory_order_relaxed);
        float ring   = currentRingCutDb.load(std::memory_order_relaxed);
        float dynPct = currentOpenDynPct.load(std::memory_order_relaxed) * 0.01f;
        float ringTamerPct = currentRingTamerPct.load(std::memory_order_relaxed) * 0.01f;
        float air    = currentAirDb.load(std::memory_order_relaxed);

        // 1. HPF (at least 350 Hz if cutKick, else lowCut freq 50-700 Hz)
        float hpfMag = 1.0f;
        {
            float cutoff = cutKick ? std::max(350.0f, lowCut) : lowCut;
            float ratio = freq / cutoff;
            float singleOrder2 = (ratio * ratio) / std::sqrt(1.0f + ratio * ratio * ratio * ratio);
            hpfMag = singleOrder2 * singleOrder2;
        }

        // 2. Snare Notch (220 Hz, cut -12 dB when active)
        float snareMag = 1.0f;
        if (cutSnare)
        {
            float f0 = 220.0f;
            float q = 3.0f;
            float gainLin = juce::Decibels::decibelsToGain(-12.0f);
            float w = (freq - f0) / (f0 / q);
            float response = 1.0f / (1.0f + w * w);
            snareMag = 1.0f + (gainLin - 1.0f) * response;
        }

        // 3. Body (900 Hz, Q = 1.8)
        float bodyMag = 1.0f;
        if (std::abs(body) > 0.05f)
        {
            float f0 = 900.0f;
            float q = 1.8f;
            float gainLin = juce::Decibels::decibelsToGain(body);
            float w = (freq - f0) / (f0 / q);
            float response = 1.0f / (1.0f + w * w);
            bodyMag = 1.0f + (gainLin - 1.0f) * response;
        }

        // 4. Ringing notch (4.0 kHz, Q = 5.0)
        float ringMag = 1.0f;
        if (ring < -0.05f)
        {
            float f0 = 4000.0f;
            float q = 5.0f;
            float gainLin = juce::Decibels::decibelsToGain(ring);
            float w = (freq - f0) / (f0 / q);
            float response = 1.0f / (1.0f + w * w);
            ringMag = 1.0f + (gainLin - 1.0f) * response;
        }

        // 6. Open Hat Dynamic EQ representation (shows subtle guide dip if active)
        float dynMag = 1.0f;
        if (dynPct > 0.05f)
        {
            float f0 = 6000.0f;
            float q = 2.5f;
            float gainLin = juce::Decibels::decibelsToGain(-2.5f * dynPct);
            float w = (freq - f0) / (f0 / q);
            float response = 1.0f / (1.0f + w * w);
            dynMag = 1.0f + (gainLin - 1.0f) * response;
        }

        // 6b. 5.5 kHz Dynamic Ring Tamer guide curve
        float ringTamerMag = 1.0f;
        if (ringTamerPct > 0.05f)
        {
            float f0 = 5500.0f;
            float q = 1.2f;
            float gainLin = juce::Decibels::decibelsToGain(-3.5f * ringTamerPct);
            float w = (freq - f0) / (f0 / q);
            float response = 1.0f / (1.0f + w * w);
            ringTamerMag = 1.0f + (gainLin - 1.0f) * response;
        }

        // 7. 12 kHz Air & Softness (High Shelf on boost, Bell on cut)
        float airMag = 1.0f;
        if (std::abs(air) > 0.05f)
        {
            float gainLin = juce::Decibels::decibelsToGain(air);
            float f0 = 12000.0f;
            if (air > 0.0f)
            {
                float ratio = freq / f0;
                float shelfResp = (ratio * ratio) / (1.0f + ratio * ratio);
                airMag = 1.0f + (gainLin - 1.0f) * shelfResp;
            }
            else
            {
                float q = 1.3f;
                float w = (freq - f0) / (f0 / q);
                float response = 1.0f / (1.0f + w * w);
                airMag = 1.0f + (gainLin - 1.0f) * response;
            }
        }

        // 8. Silent High Cut 17 kHz (12 dB/oct single 2nd order Butterworth)
        float lpfMag = 1.0f;
        {
            float ratio = freq / 17000.0f;
            lpfMag = 1.0f / std::sqrt(1.0f + ratio * ratio * ratio * ratio);
        }

        return std::max(1e-4f, hpfMag * snareMag * bodyMag * ringMag * dynMag * ringTamerMag * airMag * lpfMag);
    }

private:
    struct SimpleBiquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float s1 = 0.0f, s2 = 0.0f;

        void reset() noexcept { s1 = 0.0f; s2 = 0.0f; }

        static SimpleBiquad makeBPF(double sr, double freq, double q = 1.0) noexcept
        {
            SimpleBiquad f;
            double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
            double cosw0 = std::cos(w0);
            double sinw0 = std::sin(w0);
            double alpha = sinw0 / (2.0 * q);
            double a0 = 1.0 + alpha;
            f.b0 = (float)(alpha / a0);
            f.b1 = 0.0f;
            f.b2 = (float)(-alpha / a0);
            f.a1 = (float)(-2.0 * cosw0 / a0);
            f.a2 = (float)((1.0 - alpha) / a0);
            return f;
        }

        inline float process(float in) noexcept
        {
            float out = b0 * in + s1;
            s1 = b1 * in - a1 * out + s2;
            s2 = b2 * in - a2 * out;
            return out;
        }
    };

    struct DynamicPeaking
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float s1 = 0.0f, s2 = 0.0f;

        void reset() noexcept
        {
            s1 = 0.0f; s2 = 0.0f;
            b0 = 1.0f; b1 = 0.0f; b2 = 0.0f;
            a1 = 0.0f; a2 = 0.0f;
        }

        void setCoefficients(double sr, double freq, double q, float gainDb) noexcept
        {
            if (std::abs(gainDb) < 0.02f)
            {
                b0 = 1.0f; b1 = 0.0f; b2 = 0.0f;
                a1 = 0.0f; a2 = 0.0f;
                return;
            }
            double A = std::pow(10.0, (double)gainDb / 40.0);
            double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
            double cosw0 = std::cos(w0);
            double sinw0 = std::sin(w0);
            double alpha = sinw0 / (2.0 * q);
            double a0 = 1.0 + alpha / A;

            b0 = (float)((1.0 + alpha * A) / a0);
            b1 = (float)((-2.0 * cosw0) / a0);
            b2 = (float)((1.0 - alpha * A) / a0);
            a1 = (float)((-2.0 * cosw0) / a0);
            a2 = (float)((1.0 - alpha / A) / a0);
        }

        inline float process(float in) noexcept
        {
            float out = b0 * in + s1;
            s1 = b1 * in - a1 * out + s2;
            s2 = b2 * in - a2 * out;
            return out;
        }
    };

    void setupSidechainBPF()
    {
        sidechainBPF = SimpleBiquad::makeBPF(sampleRate > 0.0 ? sampleRate : 44100.0, 6000.0, 2.5);
    }

    void updateCoefficients(bool force)
    {
        double sr = sampleRate > 0.0 ? sampleRate : 44100.0;
        bool cutKick  = cutKickActive.load(std::memory_order_relaxed);
        bool cutSnare = cutSnareActive.load(std::memory_order_relaxed);
        float lowCut  = currentLowCutFreq.load(std::memory_order_relaxed);
        float body    = currentBodyDb.load(std::memory_order_relaxed);
        float ring    = currentRingCutDb.load(std::memory_order_relaxed);
        float air     = currentAirDb.load(std::memory_order_relaxed);

        if (!force && cutKick == activeCutKick && cutSnare == activeCutSnare &&
            std::abs(lowCut - activeLowCut) < 0.5f &&
            std::abs(body - activeBody) < 0.05f &&
            std::abs(ring - activeRing) < 0.05f &&
            std::abs(air - activeAir) < 0.05f)
            return;

        activeCutKick = cutKick;
        activeCutSnare = cutSnare;
        activeLowCut = lowCut;
        activeBody = body;
        activeRing = ring;
        activeAir = air;

        // 1. HPF (if cutKick is active, at least 350 Hz, else lowCut freq 50-700 Hz)
        float hpfFreq = cutKick ? std::max(350.0f, lowCut) : lowCut;
        float safeCut = std::clamp(hpfFreq, 20.0f, (float)(sr * 0.45));
        auto hpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(sr, safeCut, 0.7071f);
        for (auto& f : hpf1) *f.coefficients = *hpfCoeffs;
        for (auto& f : hpf2) *f.coefficients = *hpfCoeffs;

        // 2. Snare Notch (220 Hz, Q = 3.0, cut -12 dB when cutSnare is active)
        if (cutSnare)
        {
            auto notchCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 220.0, 3.0f, juce::Decibels::decibelsToGain(-12.0f));
            for (auto& f : snareNotchFilter) *f.coefficients = *notchCoeffs;
        }
        else
        {
            auto unityCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 220.0, 1.0f, 1.0f);
            for (auto& f : snareNotchFilter) *f.coefficients = *unityCoeffs;
        }

        // 3. Body (900 Hz, Q = 1.8)
        if (std::abs(body) > 0.05f)
        {
            auto bodyCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 900.0, 1.8f, juce::Decibels::decibelsToGain(body));
            for (auto& f : bodyFilter) *f.coefficients = *bodyCoeffs;
        }
        else
        {
            auto unity = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 900.0, 1.0f, 1.0f);
            for (auto& f : bodyFilter) *f.coefficients = *unity;
        }

        // 4. Ringing Notch (4.0 kHz, Q = 5.0)
        if (ring < -0.05f)
        {
            auto ringCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 4000.0, 5.0f, juce::Decibels::decibelsToGain(ring));
            for (auto& f : ringFilter) *f.coefficients = *ringCoeffs;
        }
        else
        {
            auto unity = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 4000.0, 1.0f, 1.0f);
            for (auto& f : ringFilter) *f.coefficients = *unity;
        }

        // 6. 12 kHz Air & Softness (High Shelf upon boost, Peak upon cut)
        if (air > 0.05f)
        {
            auto airCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sr, 12000.0, 0.85f, juce::Decibels::decibelsToGain(air));
            for (auto& f : airFilter) *f.coefficients = *airCoeffs;
        }
        else if (air < -0.05f)
        {
            auto airCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 12000.0, 1.3f, juce::Decibels::decibelsToGain(air));
            for (auto& f : airFilter) *f.coefficients = *airCoeffs;
        }
        else
        {
            auto unity = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 12000.0, 1.0f, 1.0f);
            for (auto& f : airFilter) *f.coefficients = *unity;
        }

        // 7. Silent 17 kHz Ultrasonic High Cut
        float safeLpf = std::clamp(17000.0f, 1000.0f, (float)(sr * 0.45));
        auto lpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(sr, safeLpf, 0.7071f);
        for (auto& f : lpf17k) *f.coefficients = *lpfCoeffs;
    }

    double sampleRate = 44100.0;
    size_t numChannels = 2;

    using Filter = juce::dsp::IIR::Filter<float>;
    std::array<Filter, 2> hpf1;
    std::array<Filter, 2> hpf2;
    std::array<Filter, 2> snareNotchFilter;
    std::array<Filter, 2> bodyFilter;
    std::array<Filter, 2> ringFilter;
    std::array<Filter, 2> airFilter;
    std::array<Filter, 2> lpf17k;

    struct StickTransientShaper
    {
        float fastEnv[2] = { 0.0f, 0.0f };
        float slowEnv[2] = { 0.0f, 0.0f };
        float fastAtt = 0.0f, fastRel = 0.0f;
        float slowAtt = 0.0f, slowRel = 0.0f;

        void prepare(double sr) noexcept
        {
            fastAtt = 1.0f - std::exp(-1.0f / (0.0004f * (float)sr));
            fastRel = 1.0f - std::exp(-1.0f / (0.0120f * (float)sr));
            slowAtt = 1.0f - std::exp(-1.0f / (0.0150f * (float)sr));
            slowRel = 1.0f - std::exp(-1.0f / (0.0400f * (float)sr));
            reset();
        }

        void reset() noexcept
        {
            fastEnv[0] = fastEnv[1] = 0.0f;
            slowEnv[0] = slowEnv[1] = 0.0f;
        }

        inline float processSample(int ch, float x, float amountNorm) noexcept
        {
            float absX = std::abs(x);

            if (absX > fastEnv[ch])
                fastEnv[ch] += (absX - fastEnv[ch]) * fastAtt;
            else
                fastEnv[ch] += (absX - fastEnv[ch]) * fastRel;

            if (absX > slowEnv[ch])
                slowEnv[ch] += (absX - slowEnv[ch]) * slowAtt;
            else
                slowEnv[ch] += (absX - slowEnv[ch]) * slowRel;

            if (amountNorm <= 0.001f)
                return x;

            float diff = std::max(0.0f, fastEnv[ch] - slowEnv[ch]);
            float ratio = diff / (fastEnv[ch] + 1e-4f);

            float attCutDb = 0.0f;
            if (ratio > 0.15f)
            {
                float normRatio = std::min(1.0f, (ratio - 0.15f) / 0.45f);
                attCutDb = 3.5f * amountNorm * normRatio;
            }

            return x * juce::Decibels::decibelsToGain(-attCutDb);
        }
    };

    // Dynamic EQ (6.0 kHz)
    SimpleBiquad sidechainBPF;
    DynamicPeaking dynFilter[2];
    float dynEnv[2] = { 0.0f, 0.0f };
    float dynAttCoeff = 0.05f;
    float dynRelCoeff = 0.001f;
    float currentDynCutDb = 0.0f;

    // Stick Transient Shaper & 5.5 kHz Dynamic Ring Tamer (Q = 1.2)
    StickTransientShaper stickTransientShaper;
    SimpleBiquad ringTamerBPF;
    DynamicPeaking ringTamerFilter[2];
    float ringTamerEnv = 0.0f;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothStickSoft;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothRingTamer;

    std::atomic<bool>  cutKickActive       { false };
    std::atomic<bool>  cutSnareActive      { false };
    std::atomic<float> currentLowCutFreq   { 50.0f };  // 50 to 700 Hz
    std::atomic<float> currentBodyDb       { 0.0f };   // 900 Hz: -6.0 to +6.0 dB
    std::atomic<float> currentRingCutDb    { 0.0f };   // 4.0 kHz: -6.0 to 0.0 dB
    std::atomic<float> currentOpenDynPct   { 50.0f };  // 6.0 kHz: 0 to 100 %
    std::atomic<float> currentStickSoftPct { 0.0f };   // Stick softening: 0 to 100 %
    std::atomic<float> currentRingTamerPct { 0.0f };   // 5.5 kHz Ring Tamer: 0 to 100 %
    std::atomic<float> currentAirDb        { 0.0f };   // 12.0 kHz: -6.0 to +6.0 dB
    std::atomic<bool>  bypassActive        { false };
    std::atomic<bool>  paramsDirty         { true };

    bool activeCutKick  = false;
    bool activeCutSnare = false;
    float activeLowCut  = -1.0f;
    float activeBody    = -999.0f;
    float activeRing    = -999.0f;
    float activeAir     = -999.0f;
};

} // namespace HatFix
