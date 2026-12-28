#pragma once

#include <array>
#include <atomic>
#include <algorithm>
#include <cstddef>

namespace GuitarFixUI
{

/**
 * DualVisualizerBuffer: Lock-free circular ring buffer for real-time waveform telemetry
 * Zero dynamic heap allocations in audio thread. Thread-safe single-producer / single-consumer.
 */
class DualVisualizerBuffer
{
public:
    static constexpr size_t Capacity = 4096;

    void push(const float* inL, const float* inR, const float* outL, const float* outR, int numSamples) noexcept
    {
        if (numSamples <= 0)
            return;

        size_t w = writePos.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            float inS = inL ? inL[i] : 0.0f;
            if (inR) inS = 0.5f * (inS + inR[i]);

            float outS = outL ? outL[i] : 0.0f;
            if (outR) outS = 0.5f * (outS + outR[i]);

            size_t idx = (w + (size_t)i) % Capacity;
            inBuffer[idx]  = inS;
            outBuffer[idx] = outS;
        }
        writePos.store((w + (size_t)numSamples) % Capacity, std::memory_order_release);
    }

    void getSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        if (numSamples == 0)
            return;

        size_t count = std::min(numSamples, Capacity);
        size_t w = writePos.load(std::memory_order_acquire);

        for (size_t i = 0; i < count; ++i)
        {
            size_t idx = (w + Capacity - count + i) % Capacity;
            if (inDest)  inDest[i]  = inBuffer[idx];
            if (outDest) outDest[i] = outBuffer[idx];
        }
        for (size_t i = count; i < numSamples; ++i)
        {
            if (inDest)  inDest[i]  = 0.0f;
            if (outDest) outDest[i] = 0.0f;
        }
    }

private:
    std::array<float, Capacity> inBuffer {};
    std::array<float, Capacity> outBuffer {};
    std::atomic<size_t> writePos { 0 };
};

} // namespace GuitarFixUI
