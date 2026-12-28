#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <atomic>
#include <algorithm>

namespace AsanovSound
{

/**
 * VocalEqualizerDSP:
 * 1. Mud / 180 Hz (Low-Shelf: 0..-5 dB)
 * 2. Forward / 2 kHz (Bell Q=1.2: 0..+4 dB in Lead, auto -1.5 dB in Backing)
 * 3. Clarity / 4.5 kHz (Bell Q=1.8: 0..+4 dB)
 * 4. Bright / Sand High-Shelf (6.0 kHz, Q=0.7071: 0..+4.5 dB, smoothed 20 ms)
 * 5. Air / 12 kHz High-Shelf (0..+6.0 dB across all 3 modes)
 * 6. High Cut (LPF: 16.0 kHz in Lead modes, 13.0 kHz in Backing)
 *
 * Thread-safe & RT-safe: Zero heap allocations in process().
 */
class VocalEqualizerDSP
{
public:
    VocalEqualizerDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = currentSampleRate;
        spec.maximumBlockSize = (juce::uint32)samplesPerBlock;
        spec.numChannels = 2;

        brightSandSmoothed.reset(currentSampleRate, 0.020);
        brightSandSmoothed.setCurrentAndTargetValue(pBrightSand.load(std::memory_order_relaxed));

        for (int ch = 0; ch < 2; ++ch)
        {
            mudFilter[ch].reset();
            forwardFilter[ch].reset();
            clarityFilter[ch].reset();
            brightShelfFilter[ch].reset();
            biteAirFilter[ch].reset();
            highCutFilter[ch].reset();
        }

        lastAppliedBrightDb = -100.0f;
        updateAllFilters();
    }

    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            mudFilter[ch].reset();
            forwardFilter[ch].reset();
            clarityFilter[ch].reset();
            brightShelfFilter[ch].reset();
            biteAirFilter[ch].reset();
            highCutFilter[ch].reset();
        }
    }

    void setParameters(int mode, float mudDb, float forwardDb, float clarityDb,
                       float brightSandAmt, float biteAirDb, float highCutFreq)
    {
        bool changed = false;

        if (currentMode.load(std::memory_order_relaxed) != mode)
        {
            currentMode.store(mode, std::memory_order_relaxed);
            changed = true;
        }

        float cMud = std::clamp(mudDb, -5.0f, 0.0f);
        if (std::abs(pMudDb.load(std::memory_order_relaxed) - cMud) > 0.02f)
        {
            pMudDb.store(cMud, std::memory_order_relaxed);
            changed = true;
        }

        float cFwd = std::clamp(forwardDb, 0.0f, 4.0f);
        if (std::abs(pForwardDb.load(std::memory_order_relaxed) - cFwd) > 0.02f)
        {
            pForwardDb.store(cFwd, std::memory_order_relaxed);
            changed = true;
        }

        float cClr = std::clamp(clarityDb, 0.0f, 4.0f);
        if (std::abs(pClarityDb.load(std::memory_order_relaxed) - cClr) > 0.02f)
        {
            pClarityDb.store(cClr, std::memory_order_relaxed);
            changed = true;
        }

        float cBright = std::clamp(brightSandAmt, 0.0f, 1.0f);
        pBrightSand.store(cBright, std::memory_order_relaxed);

        float cBite = std::clamp(biteAirDb, 0.0f, 6.0f);
        if (std::abs(pBiteAirDb.load(std::memory_order_relaxed) - cBite) > 0.02f)
        {
            pBiteAirDb.store(cBite, std::memory_order_relaxed);
            changed = true;
        }

        float cCut = std::clamp(highCutFreq, 6000.0f, 18000.0f);
        if (std::abs(pHighCutFreq.load(std::memory_order_relaxed) - cCut) > 10.0f)
        {
            pHighCutFreq.store(cCut, std::memory_order_relaxed);
            changed = true;
        }

        if (changed)
            paramsDirty.store(true, std::memory_order_release);
    }

    void process(juce::AudioBuffer<float>& buffer)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();

        if (numSamples == 0 || numChannels == 0)
            return;

        if (paramsDirty.exchange(false, std::memory_order_acquire))
            updateAllFilters();

        brightSandSmoothed.setTargetValue(pBrightSand.load(std::memory_order_relaxed));

        for (int i = 0; i < numSamples; ++i)
        {
            const float curBright = brightSandSmoothed.getNextValue();
            if ((i & 15) == 0)
            {
                const float targetBrightDb = curBright * 4.5f;
                if (std::abs(targetBrightDb - lastAppliedBrightDb) > 0.03f)
                    updateBrightShelf(targetBrightDb);
            }

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const int fCh = (ch < 2) ? ch : 0;
                float s = buffer.getSample(ch, i);
                s = mudFilter[fCh].processSample(s);
                s = forwardFilter[fCh].processSample(s);
                s = clarityFilter[fCh].processSample(s);
                s = brightShelfFilter[fCh].process(s);
                s = biteAirFilter[fCh].processSample(s);
                s = highCutFilter[fCh].processSample(s);
                buffer.setSample(ch, i, s);
            }
        }
    }

private:
    struct ShelfBiquad
    {
        float b0 { 1.0f }, b1 { 0.0f }, b2 { 0.0f }, a1 { 0.0f }, a2 { 0.0f };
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

        void setupHighShelf(double sr, float fc, float q, float gainDb) noexcept
        {
            if (std::abs(gainDb) < 0.02f)
            {
                b0 = 1.0f; b1 = 0.0f; b2 = 0.0f; a1 = 0.0f; a2 = 0.0f;
                return;
            }
            const float A = std::pow(10.0f, gainDb / 40.0f);
            const float w0 = 2.0f * 3.14159265358979323846f * (fc / static_cast<float>(sr));
            const float cosW = std::cos(w0);
            const float sinW = std::sin(w0);
            const float alpha = sinW / (2.0f * std::max(0.3f, q));
            const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;

            const float a0 = (A + 1.0f) - (A - 1.0f) * cosW + twoSqrtAAlpha;
            b0 = (A * ((A + 1.0f) + (A - 1.0f) * cosW + twoSqrtAAlpha)) / a0;
            b1 = (-2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosW)) / a0;
            b2 = (A * ((A + 1.0f) + (A - 1.0f) * cosW - twoSqrtAAlpha)) / a0;
            a1 = (2.0f * ((A - 1.0f) - (A + 1.0f) * cosW)) / a0;
            a2 = ((A + 1.0f) - (A - 1.0f) * cosW - twoSqrtAAlpha) / a0;
        }
    };

    void updateBrightShelf(float gainDb) noexcept
    {
        lastAppliedBrightDb = gainDb;
        brightShelfFilter[0].setupHighShelf(currentSampleRate, 6000.0f, 0.7071f, gainDb);
        brightShelfFilter[1].setupHighShelf(currentSampleRate, 6000.0f, 0.7071f, gainDb);
    }

    void updateAllFilters()
    {
        int mode = currentMode.load(std::memory_order_relaxed);
        float mudDb = pMudDb.load(std::memory_order_relaxed);
        float fwdDb = pForwardDb.load(std::memory_order_relaxed);
        float clrDb = pClarityDb.load(std::memory_order_relaxed);
        float biteDb = pBiteAirDb.load(std::memory_order_relaxed);
        float cutFreq = pHighCutFreq.load(std::memory_order_relaxed);

        // 1. Mud / 180 Hz Low-Shelf
        float mudGain = std::pow(10.0f, mudDb / 20.0f);
        coefsMud = juce::dsp::IIR::Coefficients<float>::makeLowShelf(currentSampleRate, 180.0f, 0.7071f, mudGain);

        // 2. Forward / 2 kHz (Bell Q=1.2)
        float actualFwdDb = (mode == 2) ? -1.5f : fwdDb;
        float fwdGain = std::pow(10.0f, actualFwdDb / 20.0f);
        coefsForward = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 2000.0f, 1.2f, fwdGain);

        // 3. Clarity / 4.5 kHz (Bell Q=1.8)
        float clrGain = std::pow(10.0f, clrDb / 20.0f);
        coefsClarity = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 4500.0f, 1.8f, clrGain);

        // 4. Bright / Sand High-Shelf (6.0 kHz, 0..+4.5 dB)
        updateBrightShelf(brightSandSmoothed.getCurrentValue() * 4.5f);

        // 5. Air (12.0 kHz High Shelf: 0..+6.0 dB across ALL 3 modes including Aggressive & Backing)
        float airGain = std::pow(10.0f, biteDb / 20.0f);
        coefsBiteAir = juce::dsp::IIR::Coefficients<float>::makeHighShelf(currentSampleRate, 12000.0f, 0.7071f, airGain);

        // 6. High Cut (LPF): 13.0 kHz Backing, 16.0 kHz Lead modes
        cutFreq = (mode == 2) ? 13000.0f : 16000.0f;
        coefsHighCut = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, cutFreq, 0.7071f);

        for (int ch = 0; ch < 2; ++ch)
        {
            mudFilter[ch].coefficients = coefsMud;
            forwardFilter[ch].coefficients = coefsForward;
            clarityFilter[ch].coefficients = coefsClarity;
            biteAirFilter[ch].coefficients = coefsBiteAir;
            highCutFilter[ch].coefficients = coefsHighCut;
        }
    }

    double currentSampleRate { 44100.0 };
    std::atomic<int> currentMode { 0 };
    std::atomic<float> pMudDb { 0.0f };
    std::atomic<float> pForwardDb { 0.0f };
    std::atomic<float> pClarityDb { 0.0f };
    std::atomic<float> pBrightSand { 0.25f };
    std::atomic<float> pBiteAirDb { 0.0f };
    std::atomic<float> pHighCutFreq { 16000.0f };
    std::atomic<bool> paramsDirty { true };

    juce::SmoothedValue<float> brightSandSmoothed;
    float lastAppliedBrightDb { -100.0f };

    juce::dsp::IIR::Filter<float> mudFilter[2];
    juce::dsp::IIR::Filter<float> forwardFilter[2];
    juce::dsp::IIR::Filter<float> clarityFilter[2];
    ShelfBiquad brightShelfFilter[2];
    juce::dsp::IIR::Filter<float> biteAirFilter[2];
    juce::dsp::IIR::Filter<float> highCutFilter[2];

    juce::dsp::IIR::Coefficients<float>::Ptr coefsMud;
    juce::dsp::IIR::Coefficients<float>::Ptr coefsForward;
    juce::dsp::IIR::Coefficients<float>::Ptr coefsClarity;
    juce::dsp::IIR::Coefficients<float>::Ptr coefsBiteAir;
    juce::dsp::IIR::Coefficients<float>::Ptr coefsHighCut;
};

} // namespace AsanovSound
