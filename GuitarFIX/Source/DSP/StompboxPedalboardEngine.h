#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <cmath>
#include <algorithm>

namespace GuitarFixDSP
{

/**
 * StompboxPedalboardEngine:
 * Authentic Studio Stompbox Engine with:
 * 1. DI Input Auto-Conditioner (+6.0 dB RMS lift + gentle optical sustainer GR 2-3 dB in Mode 0)
 * 2. 2x Oversampled Analog Diode / Silicon / Germanium Stompbox Circuit
 * 3. 3-Way Signal Source Routing:
 *    - 0: RawDiFullRig (DI Conditioner + 2x Oversampled Stompbox + Virtual Amp/Cab)
 *    - 1: PedalInLine  (External physical pedal -> internal pedal bypassed, -4.0 dB compensation, Amp/Cab active)
 *    - 2: MicAmpReady  (Real mic'd amp/modeler -> 100% Bypassed, 0% CPU, 0.0 dB Unity Gain)
 */
class StompboxPedalboardEngine
{
public:
    enum SignalSourceMode
    {
        RawDiFullRig = 0,
        PedalInLine  = 1,
        MicAmpReady  = 2
    };

    struct Biquad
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

        static Biquad makeHPF(double fs, float f0, float Q = 0.7071f)
        {
            Biquad b;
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

        static Biquad makeLPF(double fs, float f0, float Q = 0.7071f)
        {
            Biquad b;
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

        static Biquad makePeak(double fs, float f0, float Q, float gainDb)
        {
            Biquad b;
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

    StompboxPedalboardEngine() = default;
    ~StompboxPedalboardEngine() = default;

    void prepare(double sampleRate, int maxBlockSize)
    {
        currentSampleRate = sampleRate > 8000.0 ? sampleRate : 48000.0;
        currentBlockSize = maxBlockSize > 0 ? maxBlockSize : 512;

        stompMixSmoothed.reset(currentSampleRate, 0.020); // 20 ms click-free crossfade
        stompMixSmoothed.setCurrentAndTargetValue(1.0f);

        levelCompSmoothed.reset(currentSampleRate, 0.020);
        levelCompSmoothed.setCurrentAndTargetValue(1.0f);

        oversampler2x.initProcessing((size_t)std::max(currentBlockSize, 2048));

        scratchBuffer.setSize(2, std::max(currentBlockSize, 2048), false, false, true);
        scratchBuffer.clear();

        updateFilters();
        reset();
    }

    void reset() noexcept
    {
        oversampler2x.reset();
        for (auto& f : preHpfL) f.reset();
        for (auto& f : preHpfR) f.reset();
        for (auto& f : midBoostL) f.reset();
        for (auto& f : midBoostR) f.reset();
        for (auto& f : postLpfL) f.reset();
        for (auto& f : postLpfR) f.reset();

        diOptoEnvL = 0.0f; diOptoEnvR = 0.0f;
        gateEnvelopeL = 0.0f; gateEnvelopeR = 0.0f;
        compEnvelopeL = 0.0f; compEnvelopeR = 0.0f;
        scratchBuffer.clear();
    }

    void setSourceMode(int mode) noexcept
    {
        currentSourceMode = std::clamp(mode, 0, 2);

        if (currentSourceMode == RawDiFullRig)
        {
            stompMixSmoothed.setTargetValue(1.0f);
            levelCompSmoothed.setTargetValue(1.0f); // 0.0 dB Unity
        }
        else if (currentSourceMode == PedalInLine)
        {
            stompMixSmoothed.setTargetValue(0.0f); // Bypass internal pedal
            levelCompSmoothed.setTargetValue(0.630957f); // -4.0 dB level compensation for hot external pedal
        }
        else // MicAmpReady
        {
            stompMixSmoothed.setTargetValue(0.0f); // Bypass internal pedal
            levelCompSmoothed.setTargetValue(1.0f); // 0.0 dB Unity Gain
        }
    }

    int getSourceMode() const noexcept { return currentSourceMode; }

    void setGenrePreset(int presetIdx) noexcept
    {
        int clamped = std::clamp(presetIdx, 0, 5);
        if (clamped != currentPreset)
        {
            currentPreset = clamped;
            updateFilters();
        }
    }

    int getGenrePreset() const noexcept { return currentPreset; }

    void process(juce::AudioBuffer<float>& buffer, int numSamples) noexcept
    {
        if (numSamples <= 0 || buffer.getNumChannels() <= 0)
            return;

        const int numCh = std::min(buffer.getNumChannels(), 2);

        // Fast path: if internal pedal is completely bypassed and level is static
        const bool isBypassed = (stompMixSmoothed.getCurrentValue() <= 0.0001f && !stompMixSmoothed.isSmoothing());
        const bool levelSmoothing = levelCompSmoothed.isSmoothing();
        const float currentLevel = levelCompSmoothed.getCurrentValue();

        if (isBypassed)
        {
            if (levelSmoothing)
            {
                for (int i = 0; i < numSamples; ++i)
                {
                    const float gain = levelCompSmoothed.getNextValue();
                    for (int ch = 0; ch < numCh; ++ch)
                        buffer.getWritePointer(ch)[i] *= gain;
                }
            }
            else if (std::abs(currentLevel - 1.0f) > 0.001f)
            {
                buffer.applyGain(currentLevel);
            }
            return;
        }

        // =====================================================================
        // 1. DI Input Auto-Conditioner (Strictly in Mode 0: RawDiFullRig)
        // +6.0 dB RMS lift + gentle optical sustainer (max GR ~2.5 - 3.0 dB)
        // Ensures passive guitar pickups drive pedals & tube amps as solidly as in a studio!
        // =====================================================================
        if (currentSourceMode == RawDiFullRig)
        {
            constexpr float kDiBoost = 1.99526f; // +6.0 dB
            for (int i = 0; i < numSamples; ++i)
            {
                for (int ch = 0; ch < numCh; ++ch)
                {
                    float* chData = buffer.getWritePointer(ch);
                    float x = chData[i] * kDiBoost;
                    float absX = std::abs(x);
                    float& env = (ch == 0) ? diOptoEnvL : diOptoEnvR;
                    env += (absX > env) ? (absX - env) * diOptoAttackCoeff : (absX - env) * diOptoReleaseCoeff;

                    // Smooth optical leveling above -18 dBFS (0.125f)
                    float gr = 1.0f;
                    if (env > 0.125f)
                    {
                        float over = env - 0.125f;
                        gr = 1.0f - (0.28f * over) / (over + 0.18f); // ~2.5-3.0 dB max GR
                    }
                    chData[i] = x * gr;
                }
            }
        }

        // Copy input to scratchBuffer for parallel processing & smooth crossfading
        scratchBuffer.setSize(numCh, numSamples, false, false, true);
        for (int ch = 0; ch < numCh; ++ch)
            scratchBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

        // Pre-shaping filters before overdrive (HPF & Mid Boost)
        for (int ch = 0; ch < numCh; ++ch)
        {
            float* data = scratchBuffer.getWritePointer(ch);
            auto& hpf = (ch == 0) ? preHpfL[currentPreset] : preHpfR[currentPreset];
            auto& mid = (ch == 0) ? midBoostL[currentPreset] : midBoostR[currentPreset];

            for (int i = 0; i < numSamples; ++i)
                data[i] = mid.process(hpf.process(data[i]));
        }

        // =====================================================================
        // 2. 2x Oversampled Non-Linear Stompbox Clipping
        // =====================================================================
        juce::dsp::AudioBlock<float> baseBlock(scratchBuffer);
        auto subBlock = baseBlock.getSubBlock(0, (size_t)numSamples);
        auto osBlock = oversampler2x.processSamplesUp(subBlock);

        const int osSamples = (int)osBlock.getNumSamples();
        for (int ch = 0; ch < numCh; ++ch)
        {
            float* osData = osBlock.getChannelPointer((size_t)ch);
            float& gateEnv = (ch == 0) ? gateEnvelopeL : gateEnvelopeR;
            float& compEnv = (ch == 0) ? compEnvelopeL : compEnvelopeR;

            for (int i = 0; i < osSamples; ++i)
            {
                float x = osData[i];

                switch (currentPreset)
                {
                    case 0: // Studio Tight: Maxon OD808 Diode Clipper + Staccato Gate
                    {
                        float driven = std::tanh(2.4f * x);
                        x = driven * 0.88f;

                        // Noise Gate (-52 dBFS, 1ms attack, 20ms release)
                        float envIn = std::abs(x);
                        gateEnv += (envIn > gateEnv) ? (envIn - gateEnv) * gateAttackCoeff : (envIn - gateEnv) * gateReleaseCoeff;
                        float gateGain = (gateEnv > 0.0025f) ? 1.0f : (gateEnv / 0.0025f);
                        x *= gateGain;
                        break;
                    }
                    case 1: // Modern Rock: Ibanez TS9 Symmetrical Overdrive
                    {
                        float driven = std::tanh(2.1f * x);
                        x = driven * 0.85f;
                        break;
                    }
                    case 2: // Punchy Metal: Fortin 33 / Horizon Precision Drive + Hard Staccato Gate
                    {
                        float driven = std::tanh(2.8f * x);
                        x = driven * 0.82f;

                        // Surgical gate for tight djent / metalcore chugs
                        float envIn = std::abs(x);
                        gateEnv += (envIn > gateEnv) ? (envIn - gateEnv) * gateAttackCoeff : (envIn - gateEnv) * gateReleaseCoeff;
                        float gateGain = (gateEnv > 0.0035f) ? 1.0f : std::pow(gateEnv / 0.0035f, 2.0f);
                        x *= gateGain;
                        break;
                    }
                    case 3: // Pop-Punk: Boss SD-1 / RAT Asymmetrical Silicon Clipper
                    {
                        float xDrive = 2.5f * x;
                        float asym = (xDrive >= 0.0f) ? std::tanh(xDrive * 1.2f) : (std::tanh(xDrive * 2.2f) * 0.72f);
                        x = asym * 0.86f;
                        break;
                    }
                    case 4: // Vintage Warm: Dallas Rangemaster / Big Muff Germanium Clipping + Blend
                    {
                        float clean = x * 0.30f;
                        float clipped = std::tanh(2.2f * x) * 0.70f;
                        x = (clean + clipped) * 0.90f;
                        break;
                    }
                    case 5: // Acoustic / Clean: Optical Leveler + Warm Clean Boost
                    default:
                    {
                        float envIn = std::abs(x);
                        compEnv += (envIn > compEnv) ? (envIn - compEnv) * optoAttackCoeff : (envIn - compEnv) * optoReleaseCoeff;
                        float compGain = (compEnv > 0.20f) ? (0.20f + 0.80f * (compEnv - 0.20f) * 0.35f) / compEnv : 1.0f;
                        x = std::tanh(x * compGain * 1.35f) * 0.92f;
                        break;
                    }
                }

                osData[i] = x;
            }
        }

        oversampler2x.processSamplesDown(subBlock);

        // Post-LPF Tone Shaping
        for (int ch = 0; ch < numCh; ++ch)
        {
            float* data = scratchBuffer.getWritePointer(ch);
            auto& lpf = (ch == 0) ? postLpfL[currentPreset] : postLpfR[currentPreset];

            for (int i = 0; i < numSamples; ++i)
                data[i] = lpf.process(data[i]);
        }

        // Crossfade scratchBuffer with dry buffer using smoothed values
        for (int i = 0; i < numSamples; ++i)
        {
            const float mix = stompMixSmoothed.getNextValue();
            const float level = levelCompSmoothed.getNextValue();

            for (int ch = 0; ch < numCh; ++ch)
            {
                float dry = buffer.getSample(ch, i);
                float wet = scratchBuffer.getSample(ch, i);
                buffer.getWritePointer(ch)[i] = (dry * (1.0f - mix) + wet * mix) * level;
            }
        }
    }

private:
    void updateFilters()
    {
        const double fs = currentSampleRate;

        // Preset 0 (Studio Tight): Maxon OD808 (HPF 140 Hz, +6.0 dB @ 1.35 kHz, LPF 5.5 kHz)
        preHpfL[0]  = preHpfR[0]  = Biquad::makeHPF(fs, 140.0f, 0.7071f);
        midBoostL[0]= midBoostR[0]= Biquad::makePeak(fs, 1350.0f, 1.35f, +6.0f);
        postLpfL[0] = postLpfR[0] = Biquad::makeLPF(fs, 5500.0f, 0.7071f);

        // Preset 1 (Modern Rock): Ibanez TS9 (HPF 120 Hz, +5.5 dB @ 1.1 kHz, LPF 5.0 kHz)
        preHpfL[1]  = preHpfR[1]  = Biquad::makeHPF(fs, 120.0f, 0.7071f);
        midBoostL[1]= midBoostR[1]= Biquad::makePeak(fs, 1100.0f, 1.20f, +5.5f);
        postLpfL[1] = postLpfR[1] = Biquad::makeLPF(fs, 5000.0f, 0.7071f);

        // Preset 2 (Punchy Metal): Fortin 33 / Precision Drive (HPF 175 Hz, +7.5 dB @ 1.55 kHz, LPF 6.2 kHz)
        preHpfL[2]  = preHpfR[2]  = Biquad::makeHPF(fs, 175.0f, 0.85f);
        midBoostL[2]= midBoostR[2]= Biquad::makePeak(fs, 1550.0f, 1.55f, +7.5f);
        postLpfL[2] = postLpfR[2] = Biquad::makeLPF(fs, 6200.0f, 0.7071f);

        // Preset 3 (Pop-Punk): Boss SD-1 / RAT (HPF 130 Hz, +5.0 dB @ 1.25 kHz, LPF 5.0 kHz)
        preHpfL[3]  = preHpfR[3]  = Biquad::makeHPF(fs, 130.0f, 0.7071f);
        midBoostL[3]= midBoostR[3]= Biquad::makePeak(fs, 1250.0f, 1.25f, +5.0f);
        postLpfL[3] = postLpfR[3] = Biquad::makeLPF(fs, 5000.0f, 0.7071f);

        // Preset 4 (Vintage Warm): Dallas Rangemaster / Big Muff (HPF 110 Hz, +4.0 dB @ 2.2 kHz, LPF 4.5 kHz)
        preHpfL[4]  = preHpfR[4]  = Biquad::makeHPF(fs, 110.0f, 0.7071f);
        midBoostL[4]= midBoostR[4]= Biquad::makePeak(fs, 2200.0f, 1.10f, +4.0f);
        postLpfL[4] = postLpfR[4] = Biquad::makeLPF(fs, 4500.0f, 0.7071f);

        // Preset 5 (Acoustic / Clean): Optical Leveler (HPF 90 Hz, +2.0 dB @ 1.8 kHz, LPF 7.0 kHz)
        preHpfL[5]  = preHpfR[5]  = Biquad::makeHPF(fs, 90.0f, 0.7071f);
        midBoostL[5]= midBoostR[5]= Biquad::makePeak(fs, 1800.0f, 1.0f, +2.0f);
        postLpfL[5] = postLpfR[5] = Biquad::makeLPF(fs, 7000.0f, 0.7071f);

        // Ballistics coefficients for gates and compressors
        gateAttackCoeff   = (float)(1.0 - std::exp(-1.0 / (0.001 * fs))); // 1ms
        gateReleaseCoeff  = (float)(1.0 - std::exp(-1.0 / (0.020 * fs))); // 20ms
        compAttackCoeff   = (float)(1.0 - std::exp(-1.0 / (0.0015 * fs))); // 1.5ms
        compReleaseCoeff  = (float)(1.0 - std::exp(-1.0 / (0.035 * fs))); // 35ms
        optoAttackCoeff   = (float)(1.0 - std::exp(-1.0 / (0.008 * fs))); // 8ms
        optoReleaseCoeff  = (float)(1.0 - std::exp(-1.0 / (0.090 * fs))); // 90ms
        diOptoAttackCoeff = (float)(1.0 - std::exp(-1.0 / (0.012 * fs))); // 12ms
        diOptoReleaseCoeff= (float)(1.0 - std::exp(-1.0 / (0.150 * fs))); // 150ms
    }

    double currentSampleRate = 48000.0;
    int currentBlockSize = 512;
    int currentSourceMode = RawDiFullRig;
    int currentPreset = 0;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> stompMixSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> levelCompSmoothed;
    juce::AudioBuffer<float> scratchBuffer;

    juce::dsp::Oversampling<float> oversampler2x { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple };

    std::array<Biquad, 6> preHpfL, preHpfR;
    std::array<Biquad, 6> midBoostL, midBoostR;
    std::array<Biquad, 6> postLpfL, postLpfR;

    float diOptoEnvL = 0.0f, diOptoEnvR = 0.0f;
    float diOptoAttackCoeff = 0.05f, diOptoReleaseCoeff = 0.005f;

    float gateEnvelopeL = 0.0f, gateEnvelopeR = 0.0f;
    float compEnvelopeL = 0.0f, compEnvelopeR = 0.0f;
    float gateAttackCoeff = 0.1f, gateReleaseCoeff = 0.01f;
    float compAttackCoeff = 0.1f, compReleaseCoeff = 0.01f;
    float optoAttackCoeff = 0.05f, optoReleaseCoeff = 0.005f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StompboxPedalboardEngine)
};

} // namespace GuitarFixDSP
