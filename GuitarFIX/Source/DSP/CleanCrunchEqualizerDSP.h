#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * CleanCrunchEqualizerDSP:
 * 5-Band Surgical Equalizer specifically voiced for Clean / Crunch guitars:
 * 1. HPF Tight (100–140 Hz, 12 dB/oct Butterworth) — tight low-end without mud
 * 2. Body Warmth (250 Hz Bell, Q=1.3, 0..+4.0 dB) — warmth and woody lower bout depth
 * 3. Box Dip (450 Hz Bell, Q=1.5, 0..-4.0 dB) — cuts boxy / nasal cardboard buildup
 * 4. Bite / Attack (2.8 kHz Bell, Q=1.4, 0..+4.0 dB) — pick articulation and singing lead cut
 * 5. Sparkle / Air (11.0 kHz High Shelf, Q=0.7071, 0..+4.0 dB) — glass bell presence and sheen
 */
class CleanCrunchEqualizerDSP
{
public:
    CleanCrunchEqualizerDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = (sampleRate > 1000.0) ? sampleRate : 44100.0;

        smoothedTight.reset(currentSampleRate, 0.030);
        smoothedBody.reset(currentSampleRate, 0.030);
        smoothedBox.reset(currentSampleRate, 0.030);
        smoothedBite.reset(currentSampleRate, 0.030);
        smoothedSparkle.reset(currentSampleRate, 0.030);

        smoothedTight.setCurrentAndTargetValue(0.0f);
        smoothedBody.setCurrentAndTargetValue(0.0f);
        smoothedBox.setCurrentAndTargetValue(0.0f);
        smoothedBite.setCurrentAndTargetValue(0.0f);
        smoothedSparkle.setCurrentAndTargetValue(0.0f);

        lastTightVal = -1.0f;
        lastBodyVal = -1.0f;
        lastBoxVal = -1.0f;
        lastBiteVal = -1.0f;
        lastSparkleVal = -1.0f;

        updateCoefficients(0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        reset();
    }

    void reset() noexcept
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            hpfFilter[ch].reset();
            bodyFilter[ch].reset();
            boxFilter[ch].reset();
            biteFilter[ch].reset();
            sparkleFilter[ch].reset();
        }
    }

    void setParameters(float tightPct, float bodyPct, float boxPct, float bitePct, float sparklePct) noexcept
    {
        smoothedTight.setTargetValue(std::clamp(tightPct, 0.0f, 100.0f));
        smoothedBody.setTargetValue(std::clamp(bodyPct, 0.0f, 100.0f));
        smoothedBox.setTargetValue(std::clamp(boxPct, 0.0f, 100.0f));
        smoothedBite.setTargetValue(std::clamp(bitePct, 0.0f, 100.0f));
        smoothedSparkle.setTargetValue(std::clamp(sparklePct, 0.0f, 100.0f));
    }

    void process(juce::AudioBuffer<float>& buffer, int numSamples) noexcept
    {
        if (numSamples <= 0)
            return;

        const float tightVal   = smoothedTight.getNextValue();
        const float bodyVal    = smoothedBody.getNextValue();
        const float boxVal     = smoothedBox.getNextValue();
        const float biteVal    = smoothedBite.getNextValue();
        const float sparkleVal = smoothedSparkle.getNextValue();

        if (std::abs(tightVal - lastTightVal) > 0.05f ||
            std::abs(bodyVal - lastBodyVal) > 0.05f ||
            std::abs(boxVal - lastBoxVal) > 0.05f ||
            std::abs(biteVal - lastBiteVal) > 0.05f ||
            std::abs(sparkleVal - lastSparkleVal) > 0.05f)
        {
            updateCoefficients(tightVal, bodyVal, boxVal, biteVal, sparkleVal);
        }

        const int numChannels = buffer.getNumChannels();
        for (int ch = 0; ch < std::min(2, numChannels); ++ch)
        {
            float* data = buffer.getWritePointer(ch);
            for (int i = 0; i < numSamples; ++i)
            {
                float x = data[i];
                x = hpfFilter[ch].processSample(x);
                x = bodyFilter[ch].processSample(x);
                x = boxFilter[ch].processSample(x);
                x = biteFilter[ch].processSample(x);
                x = sparkleFilter[ch].processSample(x);
                data[i] = x;
            }
        }
    }

private:
    void updateCoefficients(float tightPct, float bodyPct, float boxPct, float bitePct, float sparklePct)
    {
        lastTightVal = tightPct;
        lastBodyVal = bodyPct;
        lastBoxVal = boxPct;
        lastBiteVal = bitePct;
        lastSparkleVal = sparklePct;

        // 1. HPF Tight: 100 Hz to 140 Hz (12 dB/oct Butterworth)
        const float hpfFreq = 100.0f + (tightPct * 0.01f) * 40.0f;
        auto hpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, hpfFreq, 0.7071f);

        // 2. Body Warmth: 250 Hz (0 to +4.0 dB, Q=1.3)
        const float bodyGainDb = (bodyPct * 0.01f) * 4.0f;
        const float bodyGainLin = juce::Decibels::decibelsToGain(bodyGainDb);
        auto bodyCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 250.0f, 1.3f, bodyGainLin);

        // 3. Box Dip: 450 Hz (0 to -4.0 dB, Q=1.5)
        const float boxGainDb = -(boxPct * 0.01f) * 4.0f;
        const float boxGainLin = juce::Decibels::decibelsToGain(boxGainDb);
        auto boxCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 450.0f, 1.5f, boxGainLin);

        // 4. Bite / Attack: 2800 Hz (0 to +4.0 dB, Q=1.4)
        const float biteGainDb = (bitePct * 0.01f) * 4.0f;
        const float biteGainLin = juce::Decibels::decibelsToGain(biteGainDb);
        auto biteCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 2800.0f, 1.4f, biteGainLin);

        // 5. Sparkle / Air: 11000 Hz High Shelf (0 to +4.0 dB, Q=0.7071)
        const float sparkleGainDb = (sparklePct * 0.01f) * 4.0f;
        const float sparkleGainLin = juce::Decibels::decibelsToGain(sparkleGainDb);
        auto sparkleCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(currentSampleRate, 11000.0f, 0.7071f, sparkleGainLin);

        for (int ch = 0; ch < 2; ++ch)
        {
            hpfFilter[ch].coefficients = hpfCoeffs;
            bodyFilter[ch].coefficients = bodyCoeffs;
            boxFilter[ch].coefficients = boxCoeffs;
            biteFilter[ch].coefficients = biteCoeffs;
            sparkleFilter[ch].coefficients = sparkleCoeffs;
        }
    }

    double currentSampleRate = 44100.0;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedTight;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedBody;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedBox;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedBite;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothedSparkle;

    float lastTightVal = -1.0f;
    float lastBodyVal = -1.0f;
    float lastBoxVal = -1.0f;
    float lastBiteVal = -1.0f;
    float lastSparkleVal = -1.0f;

    juce::dsp::IIR::Filter<float> hpfFilter[2];
    juce::dsp::IIR::Filter<float> bodyFilter[2];
    juce::dsp::IIR::Filter<float> boxFilter[2];
    juce::dsp::IIR::Filter<float> biteFilter[2];
    juce::dsp::IIR::Filter<float> sparkleFilter[2];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CleanCrunchEqualizerDSP)
};

} // namespace GuitarFixDSP
