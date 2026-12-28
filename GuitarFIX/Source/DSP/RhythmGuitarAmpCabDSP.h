#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <algorithm>
#include "Neural5150Engine.h"

namespace GuitarFixDSP
{

/**
 * RhythmGuitarAmpCabDSP:
 * Hidden Master Studio Stack for Rhythm Distortion:
 * - Pre-Amp: Tube Screamer (TS808 / OD808) mid-boost & tight low-cut
 * - Amp Head: Peavey 5150 / 6505 & Dual Rectifier high-gain tube stages (via Neural5150Engine)
 * - Cabinet: 4x12 with Celestion Vintage 30 (V30)
 * - Dual Microphone Character:
 *   1. Left (Royer R-121 Ribbon Cone, Off-Axis 2-3 cm): Thick 150 Hz body, warm silky top, zero fizz
 *   2. Right (Shure SM57 Cap Edge, On-Axis 0.5-1 cm): Aggressive 3.8 kHz presence, razor pick bite
 */
class RhythmGuitarAmpCabDSP
{
public:
    RhythmGuitarAmpCabDSP() = default;
    ~RhythmGuitarAmpCabDSP() = default;

    void prepare(double sampleRate, int /*samplesPerBlock*/)
    {
        currentSampleRate = sampleRate > 8000.0 ? sampleRate : 44100.0;
        neuralAmp.reset();

        // 1. TS808 Pre-Amp Boost Filters
        // Low Cut: 110 Hz 12 dB/oct to eliminate flubby sub before distortion
        auto tsHpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 110.0f, 0.7071f);
        tsHpf.coefficients = tsHpfCoeffs;
        tsHpf.reset();

        // Mid Hump: +4.5 dB @ 1.2 kHz (Q = 1.4)
        auto tsMidCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 1200.0f, 1.4f, juce::Decibels::decibelsToGain(4.5f));
        tsMid.coefficients = tsMidCoeffs;
        tsMid.reset();

        // 2. Non-bypassable Hardcoded Sub HPF 75 Hz (18 dB/oct Butterworth) BEFORE Cab and EQ
        auto subHpf2ndCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 75.0f, 1.0f);
        auto subHpf1stCoeffs = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(currentSampleRate, 75.0f);
        ampSubHpf2nd.coefficients = subHpf2ndCoeffs;
        ampSubHpf1st.coefficients = subHpf1stCoeffs;
        ampSubHpf2nd.reset();
        ampSubHpf1st.reset();

        // 3. 4x12 Celestion V30 Common Cab Resonance
        // Low Thump: +3.0 dB @ 85 Hz (Q = 1.3)
        auto cabThumpCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 85.0f, 1.3f, juce::Decibels::decibelsToGain(3.0f));
        cabThump.coefficients = cabThumpCoeffs;
        cabThump.reset();

        // Box Reflection Notch: -2.5 dB @ 480 Hz (Q = 1.4)
        auto cabNotchCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 480.0f, 1.4f, juce::Decibels::decibelsToGain(-2.5f));
        cabNotch.coefficients = cabNotchCoeffs;
        cabNotch.reset();

        // 3. Shure SM57 (Cap Edge, On-Axis) - Left Character
        // Presence Peak: +5.0 dB @ 3.8 kHz (Q = 1.35)
        auto sm57PresenceCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 3800.0f, 1.35f, juce::Decibels::decibelsToGain(5.0f));
        sm57Presence.coefficients = sm57PresenceCoeffs;
        sm57Presence.reset();

        // Attack Clank: +2.5 dB @ 2.6 kHz (Q = 1.5)
        auto sm57ClankCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 2600.0f, 1.5f, juce::Decibels::decibelsToGain(2.5f));
        sm57Clank.coefficients = sm57ClankCoeffs;
        sm57Clank.reset();

        // High Cut: 6.8 kHz 12 dB/oct
        auto sm57LpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 6800.0f, 0.7071f);
        sm57Lpf.coefficients = sm57LpfCoeffs;
        sm57Lpf.reset();

        // Top Shelf Rolloff: -10 dB @ 10 kHz
        auto sm57ShelfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(
            currentSampleRate, 10000.0f, 0.7071f, juce::Decibels::decibelsToGain(-10.0f));
        sm57HighShelf.coefficients = sm57ShelfCoeffs;
        sm57HighShelf.reset();

        // 4. Royer R-121 (Cone, Off-Axis) - Right Character
        // Warm Low-Mids / Body: +3.5 dB @ 150 Hz (Q = 1.1)
        auto r121Body1Coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 150.0f, 1.1f, juce::Decibels::decibelsToGain(3.5f));
        r121Body1.coefficients = r121Body1Coeffs;
        r121Body1.reset();

        // Low-Mid Weight: +2.0 dB @ 240 Hz (Q = 1.2)
        auto r121Body2Coeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 240.0f, 1.2f, juce::Decibels::decibelsToGain(2.0f));
        r121Body2.coefficients = r121Body2Coeffs;
        r121Body2.reset();

        // High-Mid Smoothing: -2.0 dB @ 3.5 kHz (Q = 1.2)
        auto r121SmoothCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 3500.0f, 1.2f, juce::Decibels::decibelsToGain(-2.0f));
        r121Smooth.coefficients = r121SmoothCoeffs;
        r121Smooth.reset();

        // Silky Ribbon Rolloff High Shelf: -3.0 dB @ 4.5 kHz
        auto r121ShelfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighShelf(
            currentSampleRate, 4500.0f, 0.7071f, juce::Decibels::decibelsToGain(-3.0f));
        r121HighShelf.coefficients = r121ShelfCoeffs;
        r121HighShelf.reset();

        // Steep High Cut: 18 dB/oct (2nd order Q=1.0 + 1st order) @ 5.8 kHz to eliminate all fizzy buzz
        auto r121Lpf2ndCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 5800.0f, 1.0f);
        auto r121Lpf1stCoeffs = juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass(currentSampleRate, 5800.0f);
        r121Lpf2nd.coefficients = r121Lpf2ndCoeffs;
        r121Lpf1st.coefficients = r121Lpf1stCoeffs;
        r121Lpf2nd.reset();
        r121Lpf1st.reset();
    }

    void reset() noexcept
    {
        neuralAmp.reset();
        tsHpf.reset();
        tsMid.reset();
        ampSubHpf2nd.reset();
        ampSubHpf1st.reset();
        cabThump.reset();
        cabNotch.reset();

        sm57Presence.reset();
        sm57Clank.reset();
        sm57Lpf.reset();
        sm57HighShelf.reset();

        r121Body1.reset();
        r121Body2.reset();
        r121Smooth.reset();
        r121HighShelf.reset();
        r121Lpf2nd.reset();
        r121Lpf1st.reset();
    }

    /**
     * Processes input through the TS808 + Peavey 5150 High-Gain Neural Head + V30 Cab core.
     * Includes hardcoded Sub HPF 75 Hz (18 dB/oct) before Cab & EQ, and internal -15 dB makeup scaling.
     * @param inSample Raw input sample
     * @return Saturated, scaled 5150 tube sample with clean sub-rumble immunity
     */
    inline float processAmpHead(float inSample) noexcept
    {
        // 1. TS808 Screamer Pre-EQ
        float tsSignal = tsMid.processSample(tsHpf.processSample(inSample));

        // TS808 Symmetrical Diode Overdrive push
        float tsDriven = std::tanh(tsSignal * 1.85f);
        tsDriven += 0.04f * (tsDriven * tsDriven - 0.5f * std::abs(tsDriven));

        // 2. Peavey 5150 / Dual Rectifier Neural Tube Engine
        float ampOut = neuralAmp.processSample(tsDriven, 1.25f);

        // 3. Non-bypassable Hardcoded Sub HPF 75 Hz (18 dB/oct Butterworth) BEFORE Cab & EQ
        float ampClean = ampSubHpf2nd.processSample(ampSubHpf1st.processSample(ampOut));

        // 4. 4x12 V30 Common Cab Resonance
        float cabOut = cabNotch.processSample(cabThump.processSample(ampClean));

        // 5. Internal Makeup Scaling (-15 dB) to ensure neutral peak level sits at -6.0...-8.0 dBFS
        return cabOut * kInternalMakeupScaling;
    }

    /**
     * Applies Left Character: 4x12 Celestion V30 with Royer R-121 (Cone, Off-Axis 2-3 cm)
     * Thick 150 Hz body, warm fundamental mass, silky top, zero fizz.
     */
    inline float processMicLeft(float ampSample) noexcept
    {
        float s = r121Body1.processSample(ampSample);
        s = r121Body2.processSample(s);
        s = r121Smooth.processSample(s);
        s = r121HighShelf.processSample(s);
        s = r121Lpf2nd.processSample(s);
        return r121Lpf1st.processSample(s);
    }

    /**
     * Applies Right Character: 4x12 Celestion V30 with Shure SM57 (Cap Edge, On-Axis 0.5-1 cm)
     * Aggressive 3.8 kHz upper-mid bite, punchy pick attack and riff scrape.
     */
    inline float processMicRight(float ampSample) noexcept
    {
        float s = sm57Presence.processSample(ampSample);
        s = sm57Clank.processSample(s);
        s = sm57Lpf.processSample(s);
        return sm57HighShelf.processSample(s);
    }

private:
    double currentSampleRate = 44100.0;
    Neural5150Engine neuralAmp;

    // Internal Makeup Scaling: -15.0 dBFS (linear 0.17782794f)
    // Ensures neutral fader positions peak at -6.0...-8.0 dBFS
    static constexpr float kInternalMakeupScaling = 0.17782794f;

    // TS808 Pre-Boost
    juce::dsp::IIR::Filter<float> tsHpf;
    juce::dsp::IIR::Filter<float> tsMid;

    // Non-bypassable Hardcoded Sub HPF 75 Hz (18 dB/oct: 2nd-order Q=1.0 + 1st-order) BEFORE Cab & EQ
    juce::dsp::IIR::Filter<float> ampSubHpf2nd;
    juce::dsp::IIR::Filter<float> ampSubHpf1st;

    // 4x12 V30 Common Cab Resonance
    juce::dsp::IIR::Filter<float> cabThump;
    juce::dsp::IIR::Filter<float> cabNotch;

    // Shure SM57 Cap Edge (Left)
    juce::dsp::IIR::Filter<float> sm57Presence;
    juce::dsp::IIR::Filter<float> sm57Clank;
    juce::dsp::IIR::Filter<float> sm57Lpf;
    juce::dsp::IIR::Filter<float> sm57HighShelf;

    // Royer R-121 Cone Off-Axis (Right)
    juce::dsp::IIR::Filter<float> r121Body1;
    juce::dsp::IIR::Filter<float> r121Body2;
    juce::dsp::IIR::Filter<float> r121Smooth;
    juce::dsp::IIR::Filter<float> r121HighShelf;
    juce::dsp::IIR::Filter<float> r121Lpf2nd;
    juce::dsp::IIR::Filter<float> r121Lpf1st;
};

} // namespace GuitarFixDSP
