#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <cmath>
#include <algorithm>

namespace AsanovSound
{

/**
 * RingBufferDelay:
 * High-performance, click-free ring buffer delay with linear interpolation,
 * 0% CPU bit-exact bypass, and zero heap allocations during audio processing.
 */
class RingBufferDelay
{
public:
    static constexpr int MaxDelaySamples = 8192; // Up to ~85 ms at 96 kHz, ~185 ms at 44.1 kHz

    RingBufferDelay() = default;

    void prepare(double sampleRate, int maxBlockSize, int numChannels)
    {
        currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
        channels = std::clamp(numChannels, 1, 2);
        
        buffer.setSize(channels, MaxDelaySamples);
        buffer.clear();
        
        writePos = 0;
        currentDelay = targetDelay.load(std::memory_order_relaxed);
        smoothedDelay = currentDelay;
    }

    void reset() noexcept
    {
        buffer.clear();
        writePos = 0;
        smoothedDelay = targetDelay.load(std::memory_order_relaxed);
    }

    void setTargetDelaySamples(float samples) noexcept
    {
        targetDelay.store(std::clamp(samples, 0.0f, static_cast<float>(MaxDelaySamples - 16)), std::memory_order_release);
    }

    void setInvertPolarity(bool invert) noexcept
    {
        invertPolarity.store(invert, std::memory_order_release);
    }

    bool getInvertPolarity() const noexcept
    {
        return invertPolarity.load(std::memory_order_relaxed);
    }

    float getTargetDelaySamples() const noexcept
    {
        return targetDelay.load(std::memory_order_relaxed);
    }

    // Process a block of samples in-place
    void process(juce::AudioBuffer<float>& ioBuffer) noexcept
    {
        const int numSamples = ioBuffer.getNumSamples();
        const int numChannels = std::min(ioBuffer.getNumChannels(), buffer.getNumChannels());

        if (numSamples == 0 || numChannels == 0)
            return;

        const float target = targetDelay.load(std::memory_order_relaxed);
        const bool invert = invertPolarity.load(std::memory_order_relaxed);
        const float polarityMult = invert ? -1.0f : 1.0f;

        // Bit-exact fast-path bypass when no delay and no inversion is needed
        if (target <= 0.0f && smoothedDelay < 0.0001f && !invert)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float* in = ioBuffer.getReadPointer(ch);
                for (int i = 0; i < numSamples; ++i)
                {
                    buffer.setSample(ch, (writePos + i) % MaxDelaySamples, in[i]);
                }
            }
            writePos = (writePos + numSamples) % MaxDelaySamples;
            return;
        }

        // Smoothing coefficient for parameter transition (approx 10 ms ramp)
        const float smoothCoeff = 0.005f;

        for (int i = 0; i < numSamples; ++i)
        {
            // Smooth delay parameter
            smoothedDelay += (target - smoothedDelay) * smoothCoeff;
            const float delay = smoothedDelay;

            // Compute read position relative to writePos
            float rPos = static_cast<float>(writePos) - delay;
            while (rPos < 0.0f)
                rPos += static_cast<float>(MaxDelaySamples);
            while (rPos >= static_cast<float>(MaxDelaySamples))
                rPos -= static_cast<float>(MaxDelaySamples);

            const int rIndex0 = static_cast<int>(rPos);
            const int rIndex1 = (rIndex0 + 1) % MaxDelaySamples;
            const float frac = rPos - static_cast<float>(rIndex0);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float* ioData = ioBuffer.getWritePointer(ch);
                float inSample = ioData[i];

                // Write current input into circular delay line
                buffer.setSample(ch, writePos, inSample);

                // Read interpolated delayed sample
                float s0 = buffer.getSample(ch, rIndex0);
                float s1 = buffer.getSample(ch, rIndex1);
                float delayedSample = s0 + frac * (s1 - s0);

                // Apply polarity inversion
                ioData[i] = delayedSample * polarityMult;
            }

            writePos = (writePos + 1) % MaxDelaySamples;
        }
    }

private:
    juce::AudioBuffer<float> buffer;
    double currentSampleRate { 44100.0 };
    int channels { 2 };
    int writePos { 0 };

    std::atomic<float> targetDelay { 0.0f };
    std::atomic<bool> invertPolarity { false };
    float currentDelay { 0.0f };
    float smoothedDelay { 0.0f };
};

} // namespace AsanovSound
