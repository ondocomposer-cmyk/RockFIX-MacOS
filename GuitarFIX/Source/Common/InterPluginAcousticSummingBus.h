#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "RockFixPlatformSHM.h"

namespace AsanovSound
{

/**
 * Single lock-free stereo sample frame slot in the acoustic summing ring buffer.
 */
struct AcousticBusSampleSlot
{
    std::atomic<int64_t> frameIndex { -1 };
    std::atomic<float> left { 0.0f };
    std::atomic<float> right { 0.0f };
};

/**
 * Shared memory layout for InterPluginAcousticSummingBus.
 * Hosts lock-free summing audio ring buffer across all AC GTR tracks in the DAW.
 */
struct SharedAcousticBusMemory
{
    static constexpr size_t RingCapacity = 65536; // ~1.48 seconds at 44.1 kHz
    static constexpr uint32_t MagicHeader = 0x4143534D; // 'ACSM' (Acoustic Summing)

    uint32_t magic { MagicHeader };
    std::atomic<int64_t> lastPushTimestampMs { 0 };
    std::atomic<int64_t> fallbackWriteCounter { 0 };
    std::atomic<int64_t> latestWriteFrame { 0 };

    AcousticBusSampleSlot slots[RingCapacity];
};

/**
 * InterPluginAcousticSummingBus:
 * High-performance, lock-free process-wide audio routing coordinator connecting
 * all GuitarFIX [ AC GTR ] tracks with [ AC BUS ] (Acoustic Bus Master) engine.
 */
class InterPluginAcousticSummingBus
{
public:
    static InterPluginAcousticSummingBus& getInstance()
    {
        static InterPluginAcousticSummingBus instance;
        return instance;
    }

    static inline size_t frameToIndex(int64_t frame) noexcept
    {
        constexpr int64_t cap = (int64_t)SharedAcousticBusMemory::RingCapacity;
        int64_t m = frame % cap;
        if (m < 0) m += cap;
        return (size_t)m;
    }

    // -------------------------------------------------------------------------
    // Push processed audio block from [ AC GTR ] instance into summing bus
    // -------------------------------------------------------------------------
    void pushAcousticBus(const float* inL, const float* inR, int numSamples, float gainCoeff = 1.0f, int64_t timelineSamplePos = -1) noexcept
    {
        if (sharedMem == nullptr || inL == nullptr || numSamples <= 0 || gainCoeff <= 0.0001f)
            return;

        int64_t baseFrame = timelineSamplePos;
        if (baseFrame < 0)
            baseFrame = sharedMem->fallbackWriteCounter.fetch_add(numSamples, std::memory_order_relaxed);

        const float* srcR = (inR != nullptr) ? inR : inL;

        for (int i = 0; i < numSamples; ++i)
        {
            const int64_t frame = baseFrame + (int64_t)i;
            const size_t idx = frameToIndex(frame);
            const float sL = inL[i] * gainCoeff;
            const float sR = srcR[i] * gainCoeff;

            auto& slot = sharedMem->slots[idx];
            int64_t expectedFrame = slot.frameIndex.load(std::memory_order_relaxed);

            if (expectedFrame != frame)
            {
                if (slot.frameIndex.compare_exchange_strong(expectedFrame, frame,
                                                            std::memory_order_acq_rel,
                                                            std::memory_order_relaxed))
                {
                    slot.left.store(sL, std::memory_order_relaxed);
                    slot.right.store(sR, std::memory_order_relaxed);
                    continue;
                }
            }

            atomicAdd(slot.left, sL);
            atomicAdd(slot.right, sR);
        }

        sharedMem->latestWriteFrame.store(baseFrame + numSamples, std::memory_order_release);
        sharedMem->lastPushTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);
    }

    // -------------------------------------------------------------------------
    // Pull summed stereo audio block into [ AC BUS ] instance
    // -------------------------------------------------------------------------
    void readAcousticBus(float* outL, float* outR, int numSamples, int64_t timelineSamplePos = -1) noexcept
    {
        if (outL == nullptr || numSamples <= 0) return;
        float* destR = (outR != nullptr) ? outR : outL;

        if (sharedMem == nullptr)
        {
            std::fill_n(outL, numSamples, 0.0f);
            std::fill_n(destR, numSamples, 0.0f);
            return;
        }

        int64_t baseFrame = timelineSamplePos;
        if (baseFrame < 0)
            baseFrame = sharedMem->latestWriteFrame.load(std::memory_order_acquire) - (int64_t)numSamples;

        for (int i = 0; i < numSamples; ++i)
        {
            const int64_t frame = baseFrame + (int64_t)i;
            const size_t idx = frameToIndex(frame);
            auto& slot = sharedMem->slots[idx];

            if (slot.frameIndex.load(std::memory_order_acquire) == frame)
            {
                outL[i] = slot.left.load(std::memory_order_relaxed);
                destR[i] = slot.right.load(std::memory_order_relaxed);
            }
            else
            {
                outL[i] = 0.0f;
                destR[i] = 0.0f;
            }
        }
    }

    void readAcousticBus(juce::AudioBuffer<float>& buffer, int numSamples, int64_t timelineSamplePos = -1) noexcept
    {
        readAcousticBus(buffer.getWritePointer(0),
                        buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr,
                        numSamples, timelineSamplePos);
    }

    bool isAnySenderActive() const noexcept
    {
        if (sharedMem == nullptr) return false;
        const int64_t nowMs = juce::Time::currentTimeMillis();
        const int64_t lastPush = sharedMem->lastPushTimestampMs.load(std::memory_order_acquire);
        return (nowMs - lastPush < 350);
    }

private:
    InterPluginAcousticSummingBus()
    {
        initSharedMemory();
    }

    ~InterPluginAcousticSummingBus()
    {
        cleanupSharedMemory();
    }

    static inline void atomicAdd(std::atomic<float>& target, float val) noexcept
    {
        float current = target.load(std::memory_order_relaxed);
        while (!target.compare_exchange_weak(current, current + val,
                                             std::memory_order_relaxed,
                                             std::memory_order_relaxed))
        {
        }
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_AcousticBus_V1_", "ab1", sizeof(SharedAcousticBusMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedAcousticBusMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedAcousticBusMemory::MagicHeader)
            {
                std::memset(sharedMem, 0, sizeof(SharedAcousticBusMemory));
                sharedMem->magic = SharedAcousticBusMemory::MagicHeader;
            }
            return;
        }
        localFallback = std::make_unique<SharedAcousticBusMemory>();
        sharedMem = localFallback.get();
        std::memset(sharedMem, 0, sizeof(SharedAcousticBusMemory));
        sharedMem->magic = SharedAcousticBusMemory::MagicHeader;
    }

    void cleanupSharedMemory()
    {
        if (sharedMem != nullptr && sharedMem != localFallback.get())
        {
            shmRegion.close();
            sharedMem = nullptr;
        }
    }

    RockFixSharedMemoryRegion shmRegion;
    SharedAcousticBusMemory* sharedMem { nullptr };
    std::unique_ptr<SharedAcousticBusMemory> localFallback;

    JUCE_DECLARE_NON_COPYABLE(InterPluginAcousticSummingBus)
};

} // namespace AsanovSound
