#pragma once

#include <juce_dsp/juce_dsp.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <atomic>
#include <algorithm>

namespace AsanovSound
{

/**
 * OthersMasterOutputDSP:
 * 1. Hidden safety sub-filter: HPF 30 Hz (18 dB/oct)
 * 2. Mono-Maker 100 Hz on Side channel (mono bass lock below 100 Hz)
 * 3. Master Output Volume Fader (-inf .. +6 dB)
 * 4. Safety True-Peak ceiling (-1.0 dBFS, std::clamp(-0.89125f, 0.89125f))
 * 5. Fast/Decay Stereo Peak Meters (350 ms decay)
 */
class OthersMasterOutputDSP
{
public:
    OthersMasterOutputDSP() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        currentSampleRate = sampleRate;

        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sampleRate;
        spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
        spec.numChannels = 2;

        subCutHpf.prepare(spec);
        subCutHpf.get<0>().coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 30.0f, 0.7071f);
        subCutHpf.get<1>().coefficients = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass(sampleRate, 30.0f);

        juce::dsp::ProcessSpec monoSpec;
        monoSpec.sampleRate = sampleRate;
        monoSpec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
        monoSpec.numChannels = 1;

        sideMonoLockHpf.prepare(monoSpec);
        sideMonoLockHpf.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 100.0f, 0.7071f);
        sideBuffer.setSize(1, samplesPerBlock);

        smoothGain.reset(sampleRate, 0.02); // 20 ms gain smoothing
        smoothGain.setCurrentAndTargetValue(1.0f);

        // 350 ms decay coefficient
        decayCoeff = std::exp(-1.0f / (static_cast<float>(sampleRate) * 0.350f));
    }

    void reset()
    {
        subCutHpf.reset();
        sideMonoLockHpf.reset();
        peakL.store(0.0f, std::memory_order_relaxed);
        peakR.store(0.0f, std::memory_order_relaxed);
        smoothGain.setCurrentAndTargetValue(targetGain);
    }

    void setOutputGainDb(float gainDb) noexcept
    {
        if (gainDb <= -59.0f)
            targetGain = 0.0f;
        else
            targetGain = std::pow(10.0f, std::clamp(gainDb, -60.0f, 12.0f) / 20.0f);

        smoothGain.setTargetValue(targetGain);
    }

    float getPeakL() const noexcept { return peakL.load(std::memory_order_relaxed); }
    float getPeakR() const noexcept { return peakR.load(std::memory_order_relaxed); }

    void process(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if (numSamples == 0 || currentSampleRate <= 0.0)
            return;

        // 1. HPF 30 Hz Sub-Rumble Cut (18 dB/oct)
        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> context(block);
        subCutHpf.process(context);

        float* left = buffer.getWritePointer(0);
        float* right = (numChannels > 1) ? buffer.getWritePointer(1) : left;

        // 2. Mono-Maker below 100 Hz on Side channel (if stereo)
        if (numChannels > 1)
        {
            sideBuffer.setSize(1, numSamples, false, false, true);
            float* sideData = sideBuffer.getWritePointer(0);

            for (int i = 0; i < numSamples; ++i)
                sideData[i] = 0.5f * (left[i] - right[i]);

            juce::dsp::AudioBlock<float> sideBlock(sideBuffer);
            juce::dsp::ProcessContextReplacing<float> sideContext(sideBlock);
            sideMonoLockHpf.process(sideContext);

            for (int i = 0; i < numSamples; ++i)
            {
                const float mid = 0.5f * (left[i] + right[i]);
                const float sideHpf = sideData[i];

                left[i] = mid + sideHpf;
                right[i] = mid - sideHpf;
            }
        }

        // 3. Master Output Volume Fader ONLY (no premature clamp before VCA trim)
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = smoothGain.getNextValue();
            left[i] *= g;
            if (numChannels > 1)
                right[i] *= g;
        }
    }

    void applyFinalSoftClipAndTelemetry(juce::AudioBuffer<float>& buffer) noexcept
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();
        if (numSamples == 0 || numChannels == 0 || currentSampleRate <= 0.0)
            return;

        // 4. Transparent Soft-Clipper (-2.5 dBFS knee to -1.0 dBFS True-Peak ceiling = 0.8912509f)
        constexpr float truePeakCeiling = 0.8912509f; // -1.0 dBFS
        constexpr float softKnee        = 0.7498942f; // -2.5 dBFS
        constexpr float clipRange       = truePeakCeiling - softKnee;

        float* left = buffer.getWritePointer(0);
        float* right = (numChannels > 1) ? buffer.getWritePointer(1) : nullptr;

        float blockMaxL = 0.0f;
        float blockMaxR = 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            float sl = left[i];
            if (!std::isfinite(sl)) sl = 0.0f;
            const float axl = std::abs(sl);
            if (axl > softKnee)
                sl = std::copysign(std::min(truePeakCeiling, softKnee + clipRange * std::tanh((axl - softKnee) / clipRange)), sl);
            left[i] = sl;

            float sr = sl;
            if (right != nullptr)
            {
                sr = right[i];
                if (!std::isfinite(sr)) sr = 0.0f;
                const float axr = std::abs(sr);
                if (axr > softKnee)
                    sr = std::copysign(std::min(truePeakCeiling, softKnee + clipRange * std::tanh((axr - softKnee) / clipRange)), sr);
                right[i] = sr;
            }

            blockMaxL = std::max(blockMaxL, std::abs(sl));
            blockMaxR = std::max(blockMaxR, std::abs(sr));
        }

        // Stereo Peak Telemetry with 350 ms decay
        float curL = peakL.load(std::memory_order_relaxed);
        float curR = peakR.load(std::memory_order_relaxed);

        curL = std::max(blockMaxL, curL * std::pow(decayCoeff, static_cast<float>(numSamples)));
        curR = std::max(blockMaxR, curR * std::pow(decayCoeff, static_cast<float>(numSamples)));

        peakL.store(curL, std::memory_order_relaxed);
        peakR.store(curR, std::memory_order_relaxed);
    }

private:
    double currentSampleRate { 44100.0 };
    float targetGain { 1.0f };
    float decayCoeff { 0.999f };

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothGain;

    // Sub Cut HPF (18 dB/oct)
    juce::dsp::ProcessorChain<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Filter<float>> subCutHpf;

    // Side channel 100 Hz HPF (Mono-Maker)
    juce::dsp::IIR::Filter<float> sideMonoLockHpf;
    juce::AudioBuffer<float> sideBuffer;

    std::atomic<float> peakL { 0.0f };
    std::atomic<float> peakR { 0.0f };
};

} // namespace AsanovSound
