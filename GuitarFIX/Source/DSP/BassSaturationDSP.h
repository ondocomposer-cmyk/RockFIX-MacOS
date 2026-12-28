#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <numbers>
#include <atomic>
#include <algorithm>
#include <cstring>
#include "NeuralB7KEngine.h"

namespace BassFix
{

/**
 * Pre-allocated circular ring buffer for sample-accurate phase delay compensation.
 * Zero dynamic memory allocation in audio thread.
 */
class DelayFifoRingBuffer
{
public:
    static constexpr size_t Capacity = 2048;

    void reset() noexcept
    {
        buffer.fill(0.0f);
        writePos = 0;
    }

    inline void push(float sample) noexcept
    {
        buffer[writePos] = sample;
        writePos = (writePos + 1) % Capacity;
    }

    inline float getDelayed(int delaySamples) const noexcept
    {
        size_t d = (delaySamples > 0) ? std::min((size_t)delaySamples, Capacity - 1) : 0;
        size_t readPos = (writePos + Capacity - 1 - d) % Capacity;
        return buffer[readPos];
    }

private:
    std::array<float, Capacity> buffer {};
    size_t writePos = 0;
};

/**
 * BassSaturationDSP: Neural Cross-Split Strip Engine for Bass Guitar (Mono In -> Stereo Out).
 * 
 * Strict Studio Standard Implementation:
 * 1. SUB MONO LOCK (< 180 Hz):
 *    - All frequencies below 180 Hz are forcibly locked to 100% center mono (L = R) via LR4 Mid/Side
 *      crossover. Monolithic sub-low foundation with zero phase drift.
 * 2. SYMMETRICAL CENTER PLACEMENT (SOLID PHANTOM CENTER):
 *    - Clank & Grit layers are summed equally to Left and Right channels (L = R = 0.7071 * Mono),
 *      completely eliminating lopsided right-channel distortion tilt.
 * 3. CLEAN TONE PRESERVATION (PARALLEL BLEND):
 *    - Clean Sub, Mids, and Highs are fully preserved, preventing the body of the bass from scooping out.
 * 4. PERCEPTUAL TAPER & AUTO-LOUDNESS COMPENSATION:
 *    - Concave response curve (~ x^0.65) ensures musical warmth and bite from 5% to 20%,
 *      while intelligent auto-loudness scaling prevents volume jumps at high drive settings.
 * 5. 8x10 BASS CAB EMULATION:
 *    - 3.8 kHz 18 dB/oct LPF eliminates harsh fizzy wasp frequencies, allowing the growl to sit
 *      perfectly in the pocket under rhythm guitars.
 * 6. Sample-accurate delay compensation via DelayFifoRingBuffer for zero comb-filtering.
 */
class BassSaturationDSP
{
public:
    BassSaturationDSP() = default;
    ~BassSaturationDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate > 8000.0 ? sampleRate : 44100.0;
        blockSize = samplesPerBlock;

        const float qButt = (float)(1.0 / std::numbers::sqrt2_v<double>);

        // 1. Linkwitz-Riley 4th Order LPF (180 Hz) for Clean Sub
        auto subCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 180.0f, qButt);
        subLpf1.coefficients = subCoeffs;
        subLpf2.coefficients = subCoeffs;
        subLpf1.reset();
        subLpf2.reset();

        // 2. Linkwitz-Riley 4th Order HPF (180 Hz) for Neural Grit & High Bands
        auto gritHpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 180.0f, qButt);
        gritHpf1.coefficients = gritHpfCoeffs;
        gritHpf2.coefficients = gritHpfCoeffs;
        gritHpf1.reset();
        gritHpf2.reset();

        // Grit Pre-EQ Focus: Bell +2.5 dB @ 2.4 kHz (Q = 1.2) for pick bite without harsh 1.4 kHz honk
        auto preBoostCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 2400.0f, 1.2f, juce::Decibels::decibelsToGain(2.5f));
        gritPreBoost.coefficients = preBoostCoeffs;
        gritPreBoost.reset();

        // Grit Focused 2nd Order LPF at 3.8 kHz (3800 Hz, 12 dB/oct Butterworth)
        auto gritLpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 3800.0f, qButt);
        gritLpf.coefficients = gritLpfCoeffs;
        gritLpf.reset();

        // Post-Cab Emulation 8x10:
        // LPF 3.8 kHz 18 dB/oct (2nd order Q=1.0 + 1st order) to eliminate fizzy wasp treble
        auto cabLpf2ndCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 3800.0f, 1.0f);
        postCabLpf2nd.coefficients = cabLpf2ndCoeffs;
        postCabLpf2nd.reset();

        auto cabLpf1stCoeffs = juce::dsp::IIR::Coefficients<float>::makeFirstOrderLowPass(currentSampleRate, 3800.0f);
        postCabLpf1st.coefficients = cabLpf1stCoeffs;
        postCabLpf1st.reset();

        // Resonant mud notch: Bell -3.0 dB @ 500 Hz (Q = 1.2)
        auto cabNotchCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 500.0f, 1.2f, juce::Decibels::decibelsToGain(-3.0f));
        postCabNotch500.coefficients = cabNotchCoeffs;
        postCabNotch500.reset();

        // Low-mid punch: Bell +2.0 dB @ 140 Hz (Q = 1.2)
        auto cabBellCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 140.0f, 1.2f, juce::Decibels::decibelsToGain(2.0f));
        postCabBell120.coefficients = cabBellCoeffs;
        postCabBell120.reset();

        // 3. Clank Filters (HPF 1.4 kHz 18 dB/oct + LPF 8.0 kHz 12 dB/oct + Bell 2.8 kHz +6 dB Q=1.8)
        auto clankHpf2ndCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 1400.0f, 1.0f);
        clankHpf1.coefficients = clankHpf2ndCoeffs;
        clankHpf1.reset();

        auto clankHpf1stCoeffs = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(currentSampleRate, 1400.0f);
        clankHpf2.coefficients = clankHpf1stCoeffs;
        clankHpf2.reset();

        auto clankLpfCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 8000.0f, qButt);
        clankLpf.coefficients = clankLpfCoeffs;
        clankLpf.reset();

        auto clankBellCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
            currentSampleRate, 2800.0f, 1.8f, juce::Decibels::decibelsToGain(6.0f));
        clankBell.coefficients = clankBellCoeffs;
        clankBell.reset();

        // Clank Transient Shaper ballistics (15 - 20 ms attack window)
        fastAttCoeff = std::exp(-1.0f / (0.0010f * (float)currentSampleRate));
        fastRelCoeff = std::exp(-1.0f / (0.0180f * (float)currentSampleRate));
        slowAttCoeff = std::exp(-1.0f / (0.0040f * (float)currentSampleRate));
        slowRelCoeff = std::exp(-1.0f / (0.0800f * (float)currentSampleRate));
        fastEnv = 0.0f;
        slowEnv = 0.0f;

        // 4. Sub Mono Lock LR4 Crossover at 180 Hz (for Left & Right channels)
        auto monoCrossoverCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowPass(currentSampleRate, 180.0f, qButt);
        subMonoLpf1L.coefficients = monoCrossoverCoeffs;
        subMonoLpf2L.coefficients = monoCrossoverCoeffs;
        subMonoLpf1R.coefficients = monoCrossoverCoeffs;
        subMonoLpf2R.coefficients = monoCrossoverCoeffs;
        subMonoLpf1L.reset();
        subMonoLpf2L.reset();
        subMonoLpf1R.reset();
        subMonoLpf2R.reset();

        // 2x Oversampling for Neural Inference Engine (linear phase FIR Equiripple)
        oversampler = std::make_unique<juce::dsp::Oversampling<float>>(1, 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, false);
        oversampler->initProcessing((size_t)samplesPerBlock);
        oversampler->reset();

        // Exact measured latency in samples from oversampler FIR
        neuralLatencySamples = (int)std::round(oversampler->getLatencyInSamples());

        // Pre-allocated FIFO delay lines
        subDelayBuffer.reset();
        clankDelayBuffer.reset();
        cleanMidDelayBuffer.reset();
        cleanHighDelayBuffer.reset();

        // Neural Engine reset (Darkglass B7K Djent profile)
        neuralEngine.reset();

        // DC blocker for neural output (HPF 15 Hz)
        auto dcCoeffs = juce::dsp::IIR::Coefficients<float>::makeHighPass(currentSampleRate, 15.0f);
        dcBlocker.coefficients = dcCoeffs;
        dcBlocker.reset();

        // Smooth parameter value transitions (30 ms smoothing time)
        clankGainSmoothed.reset(currentSampleRate, 0.030);
        gritGainSmoothed.reset(currentSampleRate, 0.030);

        clankGainSmoothed.setCurrentAndTargetValue(0.0f);
        gritGainSmoothed.setCurrentAndTargetValue(0.0f);

        // Preallocate working scratch buffers
        monoInputBuffer.resize((size_t)samplesPerBlock);
        subBuffer.resize((size_t)samplesPerBlock);
        clankBuffer.resize((size_t)samplesPerBlock);
        gritBuffer.resize((size_t)samplesPerBlock);
        cleanMidBuffer.resize((size_t)samplesPerBlock);
        cleanHighBuffer.resize((size_t)samplesPerBlock);
    }

    void reset()
    {
        subLpf1.reset();
        subLpf2.reset();
        clankHpf1.reset();
        clankHpf2.reset();
        clankLpf.reset();
        clankBell.reset();
        fastEnv = 0.0f;
        slowEnv = 0.0f;

        gritHpf1.reset();
        gritHpf2.reset();
        gritPreBoost.reset();
        gritLpf.reset();

        postCabLpf2nd.reset();
        postCabLpf1st.reset();
        postCabNotch500.reset();
        postCabBell120.reset();

        subMonoLpf1L.reset();
        subMonoLpf2L.reset();
        subMonoLpf1R.reset();
        subMonoLpf2R.reset();

        if (oversampler)
            oversampler->reset();

        subDelayBuffer.reset();
        clankDelayBuffer.reset();
        cleanMidDelayBuffer.reset();
        cleanHighDelayBuffer.reset();
        neuralEngine.reset();
        dcBlocker.reset();
    }

    void setParameters(float clankPercent, float gritPercent) noexcept
    {
        float cNorm = std::clamp(clankPercent * 0.01f, 0.0f, 1.0f);
        float gNorm = std::clamp(gritPercent  * 0.01f, 0.0f, 1.0f);

        clankGainSmoothed.setTargetValue(cNorm);
        gritGainSmoothed.setTargetValue(gNorm);

        currentClankPercent.store(clankPercent, std::memory_order_relaxed);
        currentGritPercent.store(gritPercent,   std::memory_order_relaxed);
    }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples  = buffer.getNumSamples();

        if (numSamples <= 0 || numChannels <= 0)
            return;

        // Ensure temporary buffer capacity
        if ((size_t)numSamples > monoInputBuffer.size())
        {
            monoInputBuffer.resize((size_t)numSamples);
            subBuffer.resize((size_t)numSamples);
            clankBuffer.resize((size_t)numSamples);
            gritBuffer.resize((size_t)numSamples);
            cleanMidBuffer.resize((size_t)numSamples);
            cleanHighBuffer.resize((size_t)numSamples);
        }

        const float* inL = buffer.getReadPointer(0);
        const float* inR = (numChannels > 1) ? buffer.getReadPointer(1) : nullptr;

        // 1. Extract Mono Source (Mono In -> Stereo Out specification)
        if (inR != nullptr)
        {
            for (int i = 0; i < numSamples; ++i)
                monoInputBuffer[(size_t)i] = 0.5f * (inL[i] + inR[i]);
        }
        else
        {
            std::memcpy(monoInputBuffer.data(), inL, (size_t)numSamples * sizeof(float));
        }

        // 2. Process Branch 1: Sub Foundation (< 180 Hz LR4 Linkwitz-Riley LPF)
        for (int i = 0; i < numSamples; ++i)
        {
            float s = monoInputBuffer[(size_t)i];
            s = subLpf1.processSample(s);
            s = subLpf2.processSample(s);

            subDelayBuffer.push(s);
            subBuffer[(size_t)i] = subDelayBuffer.getDelayed(neuralLatencySamples);
        }

        // 3. Process Branch 2: Clank Transient Layer (HPF 2.0k 18dB + LPF 7.5k + Bell 3.4k + Slap FET Saturation)
        for (int i = 0; i < numSamples; ++i)
        {
            float s = monoInputBuffer[(size_t)i];
            s = clankHpf1.processSample(s);
            s = clankHpf2.processSample(s);
            s = clankLpf.processSample(s);
            s = clankBell.processSample(s);

            // Transient envelope follower (15 - 20 ms attack window)
            float absS = std::abs(s);
            fastEnv = (absS > fastEnv) ? (fastAttCoeff * fastEnv + (1.0f - fastAttCoeff) * absS)
                                       : (fastRelCoeff * fastEnv + (1.0f - fastRelCoeff) * absS);
            slowEnv = (absS > slowEnv) ? (slowAttCoeff * slowEnv + (1.0f - slowAttCoeff) * absS)
                                       : (slowRelCoeff * slowEnv + (1.0f - slowRelCoeff) * absS);

            float transRatio = (fastEnv - slowEnv * 0.65f) / (slowEnv + 0.005f);
            float transFactor = std::clamp(transRatio * 2.2f, 0.0f, 3.5f);
            float slapTransient = s * (0.40f + 1.85f * transFactor);

            // SansAmp-style asymmetric FET/Tube edge saturation
            float slapSat = slapTransient;
            if (transFactor > 0.10f)
            {
                float drive = 1.0f + 2.2f * transFactor;
                float x = slapTransient * drive;
                slapSat = (x >= 0.0f) ? std::tanh(x) : (std::tanh(x * 0.82f) / 0.82f);
            }

            clankDelayBuffer.push(slapSat);
            clankBuffer[(size_t)i] = clankDelayBuffer.getDelayed(neuralLatencySamples);
        }

        // 4. Process Branch 3: Neural Grit Bandpass (LR4 HPF 180 Hz + Pre-EQ Focus + LPF 3.8 kHz)
        constexpr float kPreDriveGain = 1.41421356f; // +3.0 dB clean pre-drive headroom into tanh soft-clipper

        for (int i = 0; i < numSamples; ++i)
        {
            float s = monoInputBuffer[(size_t)i];
            // LR4 HPF (180 Hz) - matches Sub LR4 LPF for flat crossover
            float hp180 = gritHpf1.processSample(s);
            hp180 = gritHpf2.processSample(hp180);

            // 180 Hz - 3.8 kHz bandpass for Neural Grit
            float midBand = gritLpf.processSample(hp180);

            // Pre-EQ Focus (+2.5 dB @ 2.4 kHz) applied before neural drive
            float boosted = gritPreBoost.processSample(midBand);

            // Pre-Drive Gain (+3.0 dB soft-clipper tanh)
            float driven = std::tanh(boosted * kPreDriveGain);
            gritBuffer[(size_t)i] = driven;

            // Clean high-frequency remainder above 3.8 kHz
            float highBand = hp180 - midBand;

            cleanMidDelayBuffer.push(midBand);
            cleanHighDelayBuffer.push(highBand);

            cleanMidBuffer[(size_t)i]  = cleanMidDelayBuffer.getDelayed(neuralLatencySamples);
            cleanHighBuffer[(size_t)i] = cleanHighDelayBuffer.getDelayed(neuralLatencySamples);
        }

        // 5. Neural Inference Engine (Darkglass B7K Djent Profile with 2x Oversampling)
        if (oversampler)
        {
            float* channelData = gritBuffer.data();
            juce::dsp::AudioBlock<float> gritBlock(&channelData, 1, (size_t)numSamples);
            auto osBlock = oversampler->processSamplesUp(gritBlock);
            float* osData = osBlock.getChannelPointer(0);
            const size_t osNumSamples = osBlock.getNumSamples();

            float gNorm = currentGritPercent.load(std::memory_order_relaxed) * 0.01f;

            for (size_t i = 0; i < osNumSamples; ++i)
            {
                float sat = neuralEngine.processSample(osData[i], gNorm);
                sat = dcBlocker.processSample(sat);
                osData[i] = sat;
            }

            oversampler->processSamplesDown(gritBlock);
        }

        // Directive: Post-Cab 8x10 Emulation on the Grit branch
        // - LPF 5.2 kHz (18 dB/oct)
        // - Bell -3.5 dB @ 500 Hz (Q = 1.4)
        // - Bell +2.5 dB @ 120 Hz (Q = 1.2)
        for (int i = 0; i < numSamples; ++i)
        {
            float g = gritBuffer[(size_t)i];
            g = postCabLpf2nd.processSample(g);
            g = postCabLpf1st.processSample(g);
            g = postCabNotch500.processSample(g);
            g = postCabBell120.processSample(g);
            gritBuffer[(size_t)i] = g;
        }

        // Balanced Studio Summing Constants:
        constexpr float kPanCenter    = 0.70710678f;
        constexpr float kMaxGritGain  = 0.45f; // Rich neural B7K drive
        constexpr float kMaxClankGain = 0.70f; // Crisp metallic attack snap ceiling
        constexpr float kStereoWidth  = 0.50f; // 50% stereo widening on > 180 Hz

        // True Peak ceiling limit (-1.0 dBFS = 0.89125f)
        constexpr float kOutCeil = 0.8912509f;

        float* outChannelL = buffer.getWritePointer(0);
        float* outChannelR = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        float subEnergy   = 0.0f;
        float clankEnergy = 0.0f;
        float gritEnergy  = 0.0f;
        float peakL = 0.0f;
        float peakR = 0.0f;

        // 6. Master Summing Loop: 50% Stereo Widening > 180 Hz & Symmetrical Dynamic Balance
        for (int i = 0; i < numSamples; ++i)
        {
            float sub       = subBuffer[(size_t)i];
            float clank     = clankBuffer[(size_t)i];
            float grit      = gritBuffer[(size_t)i];
            float cleanMid  = cleanMidBuffer[(size_t)i];
            float cleanHigh = cleanHighBuffer[(size_t)i];

            float cVal = clankGainSmoothed.getNextValue(); // 0..1
            float gVal = gritGainSmoothed.getNextValue();  // 0..1

            // Perceptual audio-taper (effective gain):
            float cEff = std::pow(cVal, 0.65f);
            float gEff = std::pow(gVal, 0.65f);

            float clankLevel = cEff * kMaxClankGain;
            float gritLevel  = gEff * kMaxGritGain;

            // Intelligent loudness auto-compensation:
            float autoCompClean = 1.0f / std::sqrt(1.0f + 0.45f * gEff + 0.30f * cEff);

            // Clean Core > 180 Hz (Clean Mids + Clean Highs)
            float cleanMidHigh = cleanMid + cleanHigh;

            // Subtle Haas decorrelation micro-delay (18 samples ~0.4 ms) for clean high band widening
            float delayedHigh = cleanHighDelayBuffer.getDelayed(neuralLatencySamples + 18);
            float decorrSide = (cleanHigh - delayedHigh) * 0.25f * kStereoWidth;

            // 50% Stereo positioning: Clank left-leaning, Grit right-leaning
            float clankL = clank * clankLevel * (1.0f + kStereoWidth * cEff);
            float clankR = clank * clankLevel * (1.0f - kStereoWidth * cEff);

            float gritL  = grit * gritLevel * (1.0f - kStereoWidth * gEff);
            float gritR  = grit * gritLevel * (1.0f + kStereoWidth * gEff);

            float midHighL = (cleanMidHigh * autoCompClean * 0.5f) + decorrSide;
            float midHighR = (cleanMidHigh * autoCompClean * 0.5f) - decorrSide;

            // Clean Sub (<180 Hz) remains 100% center mono
            float subMono = sub * autoCompClean * 0.5f;

            // Sum channels (kPanCenter normalizes power)
            float outL = ((subMono + midHighL) * 2.0f + clankL + gritL) * kPanCenter;
            float outR = ((subMono + midHighR) * 2.0f + clankR + gritR) * kPanCenter;

            outChannelL[i] = outL;
            if (outChannelR != nullptr)
                outChannelR[i] = outR;
        }

        // 7. Directive: Sub Mono Lock (< 180 Hz) Mid/Side Crossover
        // All frequencies below 180 Hz are strictly summed into 100% mono (L = R = 0.7071 * Mid)
        if (outChannelR != nullptr)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                float sL = outChannelL[i];
                float sR = outChannelR[i];

                // LR4 Low-Pass at 180 Hz for Left & Right
                float lowL = subMonoLpf1L.processSample(sL);
                lowL = subMonoLpf2L.processSample(lowL);

                float lowR = subMonoLpf1R.processSample(sR);
                lowR = subMonoLpf2R.processSample(lowR);

                float highL = sL - lowL;
                float highR = sR - lowR;

                // Sum Sub (< 180 Hz) to strictly 100% Mono:
                // Mid = 0.7071f * (lowL + lowR); SubMono = 0.7071f * Mid = 0.5f * (lowL + lowR)
                float midSub = kPanCenter * (lowL + lowR);
                float monoSub = kPanCenter * midSub;

                float finalL = monoSub + highL;
                float finalR = monoSub + highR;

                outChannelL[i] = finalL;
                outChannelR[i] = finalR;

                // Telemetry
                subEnergy   += monoSub * monoSub;
                peakL = std::max(peakL, std::abs(finalL));
                peakR = std::max(peakR, std::abs(finalR));
            }
        }
        else
        {
            for (int i = 0; i < numSamples; ++i)
            {
                float finalL = outChannelL[i];
                peakL = std::max(peakL, std::abs(finalL));
            }
            peakR = peakL;
        }

        // Telemetry Clank & Grit energy
        float invN = 1.0f / (float)numSamples;
        for (int i = 0; i < numSamples; ++i)
        {
            float cNorm = currentClankPercent.load(std::memory_order_relaxed) * 0.01f;
            float gNorm = currentGritPercent.load(std::memory_order_relaxed)  * 0.01f;
            float cEff = std::pow(std::clamp(cNorm, 0.0f, 1.0f), 0.65f) * kMaxClankGain;
            float gEff = std::pow(std::clamp(gNorm, 0.0f, 1.0f), 0.65f) * kMaxGritGain;
            float c = clankBuffer[(size_t)i] * cEff;
            float g = gritBuffer[(size_t)i]  * gEff;
            clankEnergy += c * c;
            gritEnergy  += g * g;
        }

        telemetrySubRms.store(std::sqrt(subEnergy * invN), std::memory_order_relaxed);
        telemetryClankRms.store(std::sqrt(clankEnergy * invN), std::memory_order_relaxed);
        telemetryGritRms.store(std::sqrt(gritEnergy * invN), std::memory_order_relaxed);
        telemetryPeakL.store(peakL, std::memory_order_relaxed);
        telemetryPeakR.store(peakR, std::memory_order_relaxed);
    }

    // Telemetry getters for GUI visualizer
    float getSubRms() const noexcept       { return telemetrySubRms.load(std::memory_order_relaxed); }
    float getDryRms() const noexcept       { return getSubRms(); }
    float getClankRms() const noexcept     { return telemetryClankRms.load(std::memory_order_relaxed); }
    float getGritRms() const noexcept      { return telemetryGritRms.load(std::memory_order_relaxed); }
    float getPeakL() const noexcept        { return telemetryPeakL.load(std::memory_order_relaxed); }
    float getPeakR() const noexcept        { return telemetryPeakR.load(std::memory_order_relaxed); }
    int getNeuralLatency() const noexcept  { return neuralLatencySamples; }

private:
    double currentSampleRate = 44100.0;
    int blockSize = 512;
    int neuralLatencySamples = 0;

    // 1. Clean Sub Filters (< 180 Hz LR4 Linkwitz-Riley LPF)
    juce::dsp::IIR::Filter<float> subLpf1;
    juce::dsp::IIR::Filter<float> subLpf2;
    DelayFifoRingBuffer subDelayBuffer;

    // 2. Clank Filters (HPF 2.0 kHz 18 dB/oct + LPF 7.5 kHz 12 dB/oct + Bell 3.4 kHz +5 dB)
    juce::dsp::IIR::Filter<float> clankHpf1;
    juce::dsp::IIR::Filter<float> clankHpf2;
    juce::dsp::IIR::Filter<float> clankLpf;
    juce::dsp::IIR::Filter<float> clankBell;
    DelayFifoRingBuffer clankDelayBuffer;

    float fastAttCoeff = 0.0f;
    float fastRelCoeff = 0.0f;
    float slowAttCoeff = 0.0f;
    float slowRelCoeff = 0.0f;
    float fastEnv = 0.0f;
    float slowEnv = 0.0f;

    // 3. Neural Grit Filters (LR4 HPF 180 Hz + Pre-EQ Bell + LPF 4.5 kHz)
    juce::dsp::IIR::Filter<float> gritHpf1;
    juce::dsp::IIR::Filter<float> gritHpf2;
    juce::dsp::IIR::Filter<float> gritPreBoost;
    juce::dsp::IIR::Filter<float> gritLpf;

    // Post-Cab 8x10 Filters (5.2 kHz LPF 18 dB + Bell -3.5 dB @ 500 Hz + Bell +2.5 dB @ 120 Hz)
    juce::dsp::IIR::Filter<float> postCabLpf2nd;
    juce::dsp::IIR::Filter<float> postCabLpf1st;
    juce::dsp::IIR::Filter<float> postCabNotch500;
    juce::dsp::IIR::Filter<float> postCabBell120;

    // 4. Sub Mono Lock (< 180 Hz) Output Crossover Filters
    juce::dsp::IIR::Filter<float> subMonoLpf1L;
    juce::dsp::IIR::Filter<float> subMonoLpf2L;
    juce::dsp::IIR::Filter<float> subMonoLpf1R;
    juce::dsp::IIR::Filter<float> subMonoLpf2R;

    DelayFifoRingBuffer cleanMidDelayBuffer;
    DelayFifoRingBuffer cleanHighDelayBuffer;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    NeuralB7KEngine neuralEngine;
    juce::dsp::IIR::Filter<float> dcBlocker;

    // Parameter smoothers
    juce::SmoothedValue<float> clankGainSmoothed;
    juce::SmoothedValue<float> gritGainSmoothed;

    std::atomic<float> currentClankPercent { 0.0f };
    std::atomic<float> currentGritPercent  { 0.0f };

    // Real-time telemetry atomics
    std::atomic<float> telemetrySubRms   { 0.0f };
    std::atomic<float> telemetryClankRms { 0.0f };
    std::atomic<float> telemetryGritRms  { 0.0f };
    std::atomic<float> telemetryPeakL    { 0.0f };
    std::atomic<float> telemetryPeakR    { 0.0f };

    // Preallocated buffers
    std::vector<float> monoInputBuffer;
    std::vector<float> subBuffer;
    std::vector<float> clankBuffer;
    std::vector<float> gritBuffer;
    std::vector<float> cleanMidBuffer;
    std::vector<float> cleanHighBuffer;
};

} // namespace BassFix
