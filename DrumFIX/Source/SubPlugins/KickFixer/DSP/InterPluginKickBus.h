#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <string>
#include <algorithm>

#include "RockFixPlatformSHM.h"

namespace AsanovSound
{

struct KickTriggerEvent
{
    int64_t samplePosition { 0 };
    float peakAmplitude { 0.0f };
    bool isHit { false };
};

struct SharedKickBusMemory
{
    static constexpr size_t RingCapacity = 16384;
    static constexpr uint32_t MagicHeader = 0x4B49434B; // 'KICK'

    uint32_t magic { MagicHeader };
    std::atomic<uint32_t> writeIndex { 0 };
    std::atomic<int64_t> lastPushTimestampMs { 0 };
    std::atomic<int64_t> samplePosition { 0 };
    std::atomic<float> latestPeak { 0.0f };
    std::atomic<bool> hitTrigger { false };
    std::atomic<bool> kickConnected { false };
    std::atomic<int> instanceCount { 0 };
    std::atomic<uint64_t> hitCounter { 0 };
    float audioRingBuffer[RingCapacity] {};
};

class InterPluginKickBus
{
public:
    static InterPluginKickBus& getInstance()
    {
        static InterPluginKickBus instance;
        return instance;
    }

    // Called from KickFix: register when active
    void registerKickActive()
    {
        if (sharedMem != nullptr)
        {
            sharedMem->instanceCount.fetch_add(1, std::memory_order_relaxed);
            sharedMem->kickConnected.store(true, std::memory_order_release);
        }
    }

    // Called from KickFix: unregister when destroyed
    void unregisterKick()
    {
        if (sharedMem != nullptr)
        {
            int remaining = sharedMem->instanceCount.fetch_sub(1, std::memory_order_relaxed) - 1;
            if (remaining <= 0)
            {
                sharedMem->kickConnected.store(false, std::memory_order_release);
            }
        }
    }

    // Called from KickFix: push audio block & transient hit
    void pushKickAudioBlock(const float* channelData, int numSamples, bool hitDetected, float peakAmp)
    {
        if (sharedMem == nullptr || channelData == nullptr || numSamples <= 0)
            return;

        int64_t nowMs = juce::Time::currentTimeMillis();
        sharedMem->lastPushTimestampMs.store(nowMs, std::memory_order_release);
        sharedMem->latestPeak.store(peakAmp, std::memory_order_relaxed);
        sharedMem->kickConnected.store(true, std::memory_order_release);

        if (hitDetected)
        {
            sharedMem->hitTrigger.store(true, std::memory_order_release);
            sharedMem->hitCounter.fetch_add(1, std::memory_order_release);
        }

        uint32_t w = sharedMem->writeIndex.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            sharedMem->audioRingBuffer[(w + (uint32_t)i) % SharedKickBusMemory::RingCapacity] = channelData[i];
        }
        sharedMem->writeIndex.store((w + (uint32_t)numSamples) % SharedKickBusMemory::RingCapacity, std::memory_order_release);
        sharedMem->samplePosition.fetch_add(numSamples, std::memory_order_relaxed);
    }

    // Called from BassFix / GuitarFIX: check if KickFix is active
    bool isKickActive()
    {
        if (sharedMem == nullptr)
            return false;

        // 1. If a Kick instance is actively registered in the project, it is connected!
        if (sharedMem->instanceCount.load(std::memory_order_relaxed) > 0)
            return true;

        // 2. If recent kick audio was pushed within 5 seconds, it is connected!
        if (sharedMem->kickConnected.load(std::memory_order_relaxed))
        {
            int64_t lastPush = sharedMem->lastPushTimestampMs.load(std::memory_order_acquire);
            int64_t nowMs = juce::Time::currentTimeMillis();

            if ((nowMs - lastPush) <= 5000)
                return true;
        }

        return false;
    }

    bool consumeKickHitIfUpdated(uint64_t& lastSeenCounter, float& outPeak) noexcept
    {
        if (sharedMem == nullptr)
            return false;

        uint64_t current = sharedMem->hitCounter.load(std::memory_order_acquire);
        if (current != lastSeenCounter)
        {
            lastSeenCounter = current;
            outPeak = sharedMem->latestPeak.load(std::memory_order_relaxed);
            return true;
        }
        return false;
    }

    // Called from BassFix: pull kick block & hit event
    void pullKickAudioBlock(float* destinationBuffer, int numSamples, KickTriggerEvent& lastEvent)
    {
        if (sharedMem == nullptr)
        {
            lastEvent.isHit = false;
            lastEvent.peakAmplitude = 0.0f;
            if (destinationBuffer != nullptr && numSamples > 0)
                std::fill(destinationBuffer, destinationBuffer + numSamples, 0.0f);
            return;
        }

        lastEvent.isHit = sharedMem->hitTrigger.exchange(false, std::memory_order_acq_rel);
        lastEvent.peakAmplitude = sharedMem->latestPeak.load(std::memory_order_relaxed);
        lastEvent.samplePosition = sharedMem->samplePosition.load(std::memory_order_relaxed);

        if (destinationBuffer != nullptr && numSamples > 0)
        {
            uint32_t w = sharedMem->writeIndex.load(std::memory_order_acquire);
            size_t count = std::min((size_t)numSamples, SharedKickBusMemory::RingCapacity);
            for (size_t i = 0; i < count; ++i)
            {
                size_t idx = (w + SharedKickBusMemory::RingCapacity - count + i) % SharedKickBusMemory::RingCapacity;
                destinationBuffer[i] = sharedMem->audioRingBuffer[idx];
            }
            for (size_t i = count; i < (size_t)numSamples; ++i)
            {
                destinationBuffer[i] = 0.0f;
            }
        }
    }

private:
    InterPluginKickBus()
    {
        initSharedMemory();
    }

    ~InterPluginKickBus()
    {
        cleanupSharedMemory();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_KickFix_Bus_", "kb1", sizeof(SharedKickBusMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedKickBusMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedKickBusMemory::MagicHeader)
            {
                new (sharedMem) SharedKickBusMemory();
            }
            return;
        }
        localFallback = std::make_unique<SharedKickBusMemory>();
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
    SharedKickBusMemory* sharedMem = nullptr;
    std::unique_ptr<SharedKickBusMemory> localFallback;
};

} // namespace AsanovSound
