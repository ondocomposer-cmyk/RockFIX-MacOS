#pragma once
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <numbers>
#include <algorithm>

namespace BassFix
{

/**
 * BassEqualizerDSP: Surgical Stereo Equalizer for Bass Guitar
 * 
 * 1. Hidden Sub HPF: Non-switchable 20 Hz (18 dB/oct Butterworth, 3rd order)
 * 2. Band 1: BODY / WEIGHT (80 Hz Low-Shelf, Q = 0.9, -3.0 dB to +3.0 dB)
 * 3. Band 2: DE-BOX (500 Hz Bell, Q = 1.3, 0.0 dB to -3.0 dB)
 * 4. Band 3: GROWL (1.3 kHz Bell, Q = 1.5, 0.0 dB to +3.0 dB)
 * 5. Band 4: BITE (2.5 kHz Bell, Q = 1.8, 0.0 dB to +3.0 dB)
 * 6. Band 5: HIGH CUT (Variable 12 dB/oct LPF, 12.0 kHz down to 4.0 kHz)
 */
class BassEqualizerDSP
{
public:
    BassEqualizerDSP() = default;
    ~BassEqualizerDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = sampleRate > 8000.0 ? sampleRate : 44100.0;

        // 1. Hidden 20 Hz Sub HPF (18 dB/oct = 2nd order Butterworth + 1st order HPF)
        auto hpf2ndCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 20.0f, 1.0f);
        auto hpf1stCoeffs = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(currentSampleRate, 20.0f);

        for (int ch = 0; ch < 2; ++ch)
        {
            subHpf2nd[ch].coefficients = hpf2ndCoeffs;
            subHpf1st[ch].coefficients = hpf1stCoeffs;
            subHpf2nd[ch].reset();
            subHpf1st[ch].reset();
        }

        // Initialize EQ filters with neutral settings
        updateFilters(0.0f, 0.0f, 0.0f, 0.0f, 12000.0f, true);

        bodySmoothed.reset(currentSampleRate, 0.020);
        deboxSmoothed.reset(currentSampleRate, 0.020);
        growlSmoothed.reset(currentSampleRate, 0.020);
        biteSmoothed.reset(currentSampleRate, 0.020);
        highCutSmoothed.reset(currentSampleRate, 0.020);

        bodySmoothed.setCurrentAndTargetValue(0.0f);
        deboxSmoothed.setCurrentAndTargetValue(0.0f);
        growlSmoothed.setCurrentAndTargetValue(0.0f);
        biteSmoothed.setCurrentAndTargetValue(0.0f);
        highCutSmoothed.setCurrentAndTargetValue(12000.0f);
    }

    void reset() noexcept
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            subHpf2nd[ch].reset();
            subHpf1st[ch].reset();
            bodyFilter[ch].reset();
            deboxFilter[ch].reset();
            growlFilter[ch].reset();
            biteFilter[ch].reset();
            highCutFilter[ch].reset();
        }
    }

    void process(juce::AudioBuffer<float>& buffer,
                 float bodyDb,
                 float deboxDb,
                 float growlDb,
                 float biteDb,
                 float highCutHz) noexcept
    {
        const int numChannels = std::min(2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();
        if (numSamples <= 0) return;

        bodySmoothed.setTargetValue(std::clamp(bodyDb, -3.0f, 3.0f));
        deboxSmoothed.setTargetValue(std::clamp(deboxDb, -3.0f, 0.0f));
        growlSmoothed.setTargetValue(std::clamp(growlDb, 0.0f, 3.0f));
        biteSmoothed.setTargetValue(std::clamp(biteDb, 0.0f, 3.0f));
        highCutSmoothed.setTargetValue(std::clamp(highCutHz, 4000.0f, 12000.0f));

        // Update coefficients if parameters shifted
        float b = bodySmoothed.getTargetValue();
        float d = deboxSmoothed.getTargetValue();
        float g = growlSmoothed.getTargetValue();
        float bt = biteSmoothed.getTargetValue();
        float hc = highCutSmoothed.getTargetValue();

        updateFilters(b, d, g, bt, hc, false);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* channelData = buffer.getWritePointer(ch);
            juce::dsp::AudioBlock<float> block(&channelData, 1, (size_t)numSamples);
            juce::dsp::ProcessContextReplacing<float> ctx(block);

            // 1. Mandatory Hidden 20 Hz Sub HPF
            subHpf2nd[ch].process(ctx);
            subHpf1st[ch].process(ctx);

            // 2. Active 5 Bands
            bodyFilter[ch].process(ctx);
            deboxFilter[ch].process(ctx);
            growlFilter[ch].process(ctx);
            biteFilter[ch].process(ctx);
            highCutFilter[ch].process(ctx);
        }
    }

    /**
     * Analytical magnitude for Visualizer EQ curve (dB)
     */
    float getMagnitudeForFrequency(double freq, float bodyDb, float deboxDb, float growlDb, float biteDb, float highCutHz) const noexcept
    {
        double sr = currentSampleRate > 1000.0 ? currentSampleRate : 44100.0;
        float totalDb = 0.0f;

        // Hidden 20 Hz Sub HPF
        auto hpf2nd = juce::dsp::IIR::Coefficients<float>::makeHighPass(sr, 20.0, 1.0);
        auto hpf1st = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(sr, 20.0);
        totalDb += (float)juce::Decibels::gainToDecibels(hpf2nd->getMagnitudeForFrequency(freq, sr));
        totalDb += (float)juce::Decibels::gainToDecibels(hpf1st->getMagnitudeForFrequency(freq, sr));

        // Body 80 Hz Low-Shelf
        if (std::abs(bodyDb) > 0.01f)
        {
            auto c = juce::dsp::IIR::Coefficients<float>::makeLowShelf(sr, 80.0, 0.9f, juce::Decibels::decibelsToGain(bodyDb));
            totalDb += (float)juce::Decibels::gainToDecibels(c->getMagnitudeForFrequency(freq, sr));
        }

        // De-Box 500 Hz Bell
        if (std::abs(deboxDb) > 0.01f)
        {
            auto c = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 500.0, 1.3f, juce::Decibels::decibelsToGain(deboxDb));
            totalDb += (float)juce::Decibels::gainToDecibels(c->getMagnitudeForFrequency(freq, sr));
        }

        // Growl 1.3 kHz Bell
        if (std::abs(growlDb) > 0.01f)
        {
            auto c = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 1300.0, 1.5f, juce::Decibels::decibelsToGain(growlDb));
            totalDb += (float)juce::Decibels::gainToDecibels(c->getMagnitudeForFrequency(freq, sr));
        }

        // Bite 2.5 kHz Bell
        if (std::abs(biteDb) > 0.01f)
        {
            auto c = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sr, 2500.0, 1.8f, juce::Decibels::decibelsToGain(biteDb));
            totalDb += (float)juce::Decibels::gainToDecibels(c->getMagnitudeForFrequency(freq, sr));
        }

        // High Cut LPF (12 dB/oct)
        if (highCutHz < 11950.0f)
        {
            auto c = juce::dsp::IIR::Coefficients<float>::makeLowPass(sr, (float)highCutHz, 0.7071f);
            totalDb += (float)juce::Decibels::gainToDecibels(c->getMagnitudeForFrequency(freq, sr));
        }

        return totalDb;
    }

private:
    void updateFilters(float bodyDb, float deboxDb, float growlDb, float biteDb, float highCutHz, bool force)
    {
        if (force || std::abs(bodyDb - lastBodyDb) > 0.02f)
        {
            lastBodyDb = bodyDb;
            auto c = juce::dsp::IIR::Coefficients<float>::makeLowShelf(currentSampleRate, 80.0f, 0.9f, juce::Decibels::decibelsToGain(bodyDb));
            bodyFilter[0].coefficients = c;
            bodyFilter[1].coefficients = c;
        }

        if (force || std::abs(deboxDb - lastDeboxDb) > 0.02f)
        {
            lastDeboxDb = deboxDb;
            auto c = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 500.0f, 1.3f, juce::Decibels::decibelsToGain(deboxDb));
            deboxFilter[0].coefficients = c;
            deboxFilter[1].coefficients = c;
        }

        if (force || std::abs(growlDb - lastGrowlDb) > 0.02f)
        {
            lastGrowlDb = growlDb;
            auto c = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 1300.0f, 1.5f, juce::Decibels::decibelsToGain(growlDb));
            growlFilter[0].coefficients = c;
            growlFilter[1].coefficients = c;
        }

        if (force || std::abs(biteDb - lastBiteDb) > 0.02f)
        {
            lastBiteDb = biteDb;
            auto c = juce::dsp::IIR::Coefficients<float>::makePeakFilter(currentSampleRate, 2500.0f, 1.8f, juce::Decibels::decibelsToGain(biteDb));
            biteFilter[0].coefficients = c;
            biteFilter[1].coefficients = c;
        }

        if (force || std::abs(highCutHz - lastHighCutHz) > 20.0f)
        {
            lastHighCutHz = highCutHz;
            auto c = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, highCutHz, 0.7071f);
            highCutFilter[0].coefficients = c;
            highCutFilter[1].coefficients = c;
        }
    }

    double currentSampleRate = 44100.0;

    // Filters (Stereo pair)
    juce::dsp::IIR::Filter<float> subHpf2nd[2];
    juce::dsp::IIR::Filter<float> subHpf1st[2];
    juce::dsp::IIR::Filter<float> bodyFilter[2];
    juce::dsp::IIR::Filter<float> deboxFilter[2];
    juce::dsp::IIR::Filter<float> growlFilter[2];
    juce::dsp::IIR::Filter<float> biteFilter[2];
    juce::dsp::IIR::Filter<float> highCutFilter[2];

    float lastBodyDb    = 0.0f;
    float lastDeboxDb   = 0.0f;
    float lastGrowlDb   = 0.0f;
    float lastBiteDb    = 0.0f;
    float lastHighCutHz = 12000.0f;

    juce::SmoothedValue<float> bodySmoothed;
    juce::SmoothedValue<float> deboxSmoothed;
    juce::SmoothedValue<float> growlSmoothed;
    juce::SmoothedValue<float> biteSmoothed;
    juce::SmoothedValue<float> highCutSmoothed;
};

} // namespace BassFix
