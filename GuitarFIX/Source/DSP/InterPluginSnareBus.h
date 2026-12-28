#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <string>
#include <algorithm>

#include "RockFixPlatformSHM.h"

namespace AsanovSound
{

struct SnareTriggerEvent
{
    int64_t samplePosition { 0 };
    float peakAmplitude { 0.0f };
    bool isHit { false };
};

struct SharedSnareBusMemory
{
    static constexpr size_t RingCapacity = 16384;
    static constexpr uint32_t MagicHeader = 0x534E4152; // 'SNAR'

    uint32_t magic { MagicHeader };
    std::atomic<uint32_t> writeIndex { 0 };
    std::atomic<int64_t> lastPushTimestampMs { 0 };
    std::atomic<int64_t> samplePosition { 0 };
    std::atomic<float> latestPeak { 0.0f };
    std::atomic<bool> hitTrigger { false };
    std::atomic<bool> snareConnected { false };
    std::atomic<int> instanceCount { 0 };
    float audioRingBuffer[RingCapacity] {};
};

class InterPluginSnareBus
{
public:
    static InterPluginSnareBus& getInstance()
    {
        static InterPluginSnareBus instance;
        return instance;
    }

    // Called from SnareFix / DrumFIX: register when active
    void registerSnareActive()
    {
        if (sharedMem != nullptr)
        {
            sharedMem->instanceCount.fetch_add(1, std::memory_order_relaxed);
            sharedMem->snareConnected.store(true, std::memory_order_release);
        }
    }

    // Called from SnareFix / DrumFIX: unregister when destroyed
    void unregisterSnare()
    {
        if (sharedMem != nullptr)
        {
            int remaining = sharedMem->instanceCount.fetch_sub(1, std::memory_order_relaxed) - 1;
            if (remaining <= 0)
            {
                sharedMem->snareConnected.store(false, std::memory_order_release);
            }
        }
    }

    // Called from DrumFIX Snare module: push hit event and audio energy
    void pushSnareAudioBlock(const float* channelData, int numSamples, bool hitDetected, float peakAmp)
    {
        if (sharedMem == nullptr || numSamples <= 0)
            return;

        int64_t nowMs = juce::Time::currentTimeMillis();
        sharedMem->lastPushTimestampMs.store(nowMs, std::memory_order_release);
        sharedMem->latestPeak.store(peakAmp, std::memory_order_relaxed);
        sharedMem->snareConnected.store(true, std::memory_order_release);

        if (hitDetected)
            sharedMem->hitTrigger.store(true, std::memory_order_release);

        if (channelData != nullptr)
        {
            uint32_t w = sharedMem->writeIndex.load(std::memory_order_relaxed);
            for (int i = 0; i < numSamples; ++i)
            {
                sharedMem->audioRingBuffer[(w + (uint32_t)i) % SharedSnareBusMemory::RingCapacity] = channelData[i];
            }
            sharedMem->writeIndex.store((w + (uint32_t)numSamples) % SharedSnareBusMemory::RingCapacity, std::memory_order_release);
        }
        sharedMem->samplePosition.fetch_add(numSamples, std::memory_order_relaxed);
    }

    // Called from GuitarFIX: check if Snare is currently active in project
    bool isSnareActive()
    {
        if (sharedMem == nullptr)
            return false;

        // If an instance of Snare is registered in the project, it is connected!
        if (sharedMem->instanceCount.load(std::memory_order_relaxed) > 0)
            return true;

        if (sharedMem->snareConnected.load(std::memory_order_relaxed))
        {
            int64_t lastPush = sharedMem->lastPushTimestampMs.load(std::memory_order_acquire);
            int64_t nowMs = juce::Time::currentTimeMillis();

            // 3 second timeout for audio push
            if ((nowMs - lastPush) <= 3000)
                return true;
        }

        return false;
    }

    // Called from GuitarFIX: pull snare trigger event
    void pullSnareTrigger(SnareTriggerEvent& lastEvent)
    {
        if (sharedMem == nullptr)
        {
            lastEvent.isHit = false;
            lastEvent.peakAmplitude = 0.0f;
            return;
        }

        lastEvent.isHit = sharedMem->hitTrigger.exchange(false, std::memory_order_acq_rel);
        lastEvent.peakAmplitude = sharedMem->latestPeak.load(std::memory_order_relaxed);
        lastEvent.samplePosition = sharedMem->samplePosition.load(std::memory_order_relaxed);
    }

    float getLatestPeak() const noexcept
    {
        if (sharedMem == nullptr)
            return 0.0f;
        return sharedMem->latestPeak.load(std::memory_order_relaxed);
    }

private:
    InterPluginSnareBus()
    {
        initSharedMemory();
    }

    ~InterPluginSnareBus()
    {
        cleanupSharedMemory();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_SnareFix_Bus_", "snb", sizeof(SharedSnareBusMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedSnareBusMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedSnareBusMemory::MagicHeader)
            {
                new (sharedMem) SharedSnareBusMemory();
            }
            return;
        }
        localFallback = std::make_unique<SharedSnareBusMemory>();
        sharedMem = localFallback.get();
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
    SharedSnareBusMemory* sharedMem = nullptr;
    std::unique_ptr<SharedSnareBusMemory> localFallback;
};

} // namespace AsanovSound
