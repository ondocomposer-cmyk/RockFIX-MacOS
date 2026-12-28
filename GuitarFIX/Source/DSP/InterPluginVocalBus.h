#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <string>
#include <algorithm>

#include "RockFixPlatformSHM.h"

namespace AsanovSound
{

struct SharedVocalBusMemory
{
    static constexpr uint32_t MagicHeader = 0x564F434C; // 'VOCL'

    uint32_t magic { MagicHeader };
    std::atomic<int64_t> lastPushTimestampMs { 0 };
    std::atomic<float> latestRms { 0.0f };
    std::atomic<float> latestPeak { 0.0f };
    std::atomic<bool> vocalConnected { false };
    std::atomic<int> instanceCount { 0 };

    // Multi-Lead peak tracking for Backing / Harmony ducking
    std::atomic<float> currentBlockLeadEnvelope { 0.0f };
    std::atomic<int64_t> lastLeadPushTimestampMs { 0 };
    std::atomic<int> leadInstanceCount { 0 };
};

/**
 * InterPluginVocalBus: Process-wide IPC shared memory bus for Vocal Lead audio telemetry.
 * Connects VocalFIX Lead tracks to GuitarFIX and VocalFIX Backing / Harmony sidechain duckers.
 */
class InterPluginVocalBus
{
public:
    static InterPluginVocalBus& getInstance()
    {
        static InterPluginVocalBus instance;
        return instance;
    }

    // Called from VocalFIX: register when vocal instance is active
    void registerVocalActive()
    {
        if (sharedMem != nullptr)
        {
            sharedMem->instanceCount.fetch_add(1, std::memory_order_relaxed);
            sharedMem->vocalConnected.store(true, std::memory_order_release);
        }
    }

    // Called from VocalFIX: unregister when destroyed
    void unregisterVocal()
    {
        if (sharedMem != nullptr)
        {
            int remaining = sharedMem->instanceCount.fetch_sub(1, std::memory_order_relaxed) - 1;
            if (remaining <= 0)
            {
                sharedMem->vocalConnected.store(false, std::memory_order_release);
            }
        }
    }

    // Lead-specific registration
    void registerLeadVocalActive()
    {
        if (sharedMem != nullptr)
        {
            sharedMem->leadInstanceCount.fetch_add(1, std::memory_order_relaxed);
        }
    }

    void unregisterLeadVocal()
    {
        if (sharedMem != nullptr)
        {
            sharedMem->leadInstanceCount.fetch_sub(1, std::memory_order_relaxed);
        }
    }

    // Called from Vocal Lead track (AGGRESSIVE or MELODIC): push audio envelope metrics
    // Uses atomic compare-exchange for Multi-Lead Peak Maxing across parallel/concurrent lead tracks.
    void pushLeadVocalBlock(float peakAmp, float rmsPower)
    {
        if (sharedMem == nullptr)
            return;

        const int64_t nowMs = juce::Time::currentTimeMillis();
        const int64_t lastPush = sharedMem->lastLeadPushTimestampMs.load(std::memory_order_relaxed);

        // New audio block cycle if > 15 ms has passed since previous push
        if ((nowMs - lastPush) > 15)
        {
            sharedMem->lastLeadPushTimestampMs.store(nowMs, std::memory_order_release);
            sharedMem->currentBlockLeadEnvelope.store(peakAmp, std::memory_order_relaxed);
        }
        else
        {
            // Concurrent or successive lead tracks within same audio block: take the maximum peak
            float cur = sharedMem->currentBlockLeadEnvelope.load(std::memory_order_relaxed);
            while (peakAmp > cur && !sharedMem->currentBlockLeadEnvelope.compare_exchange_weak(cur, peakAmp, std::memory_order_relaxed))
            {
            }
        }

        // Also update legacy metrics for GuitarFIX
        sharedMem->lastPushTimestampMs.store(nowMs, std::memory_order_release);
        sharedMem->latestRms.store(rmsPower, std::memory_order_relaxed);
        sharedMem->latestPeak.store(peakAmp, std::memory_order_relaxed);
        sharedMem->vocalConnected.store(true, std::memory_order_release);
    }

    // Legacy method for backward compatibility
    void pushVocalMetrics(float rmsPower, float peakAmp)
    {
        pushLeadVocalBlock(peakAmp, rmsPower);
    }

    // Called from VocalFIX Backing Receiver: query whether any lead vocal instance is currently active
    bool isLeadVocalActive() const noexcept
    {
        if (sharedMem == nullptr)
            return false;

        const int64_t lastPush = sharedMem->lastLeadPushTimestampMs.load(std::memory_order_acquire);
        const int64_t nowMs = juce::Time::currentTimeMillis();

        // 200 ms activity timeout (if lead track is stopped or muted in DAW)
        return (nowMs - lastPush) <= 200;
    }

    // Called from Backing Ducker: get current block peak envelope of lead vocal
    float getLeadVocalEnvelope() const noexcept
    {
        if (!isLeadVocalActive())
            return 0.0f;

        return sharedMem->currentBlockLeadEnvelope.load(std::memory_order_relaxed);
    }

    // Called from GuitarFIX: query whether vocal lead is currently active and sending signal
    bool isVocalActive()
    {
        if (sharedMem == nullptr)
            return false;

        if (!sharedMem->vocalConnected.load(std::memory_order_relaxed))
            return false;

        const int64_t lastPush = sharedMem->lastPushTimestampMs.load(std::memory_order_acquire);
        const int64_t nowMs = juce::Time::currentTimeMillis();

        // 1.5 second activity timeout
        if ((nowMs - lastPush) > 1500)
        {
            sharedMem->vocalConnected.store(false, std::memory_order_relaxed);
            return false;
        }

        return true;
    }

    float getLatestVocalRms() const noexcept
    {
        if (sharedMem == nullptr)
            return 0.0f;
        return sharedMem->latestRms.load(std::memory_order_relaxed);
    }

    float getFreshVocalRms(int64_t maxAgeMs = 200) const noexcept
    {
        if (sharedMem == nullptr || !sharedMem->vocalConnected.load(std::memory_order_relaxed))
            return 0.0f;

        const int64_t lastPush = sharedMem->lastPushTimestampMs.load(std::memory_order_acquire);
        const int64_t nowMs = juce::Time::currentTimeMillis();
        if ((nowMs - lastPush) > maxAgeMs)
            return 0.0f;

        return sharedMem->latestRms.load(std::memory_order_relaxed);
    }

    float getLatestVocalPeak() const noexcept
    {
        if (sharedMem == nullptr)
            return 0.0f;
        return sharedMem->latestPeak.load(std::memory_order_relaxed);
    }

private:
    InterPluginVocalBus()
    {
        initSharedMemory();
    }

    ~InterPluginVocalBus()
    {
        cleanupSharedMemory();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_VocalFix_Bus_", "vb1", sizeof(SharedVocalBusMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedVocalBusMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedVocalBusMemory::MagicHeader)
            {
                new (sharedMem) SharedVocalBusMemory();
            }
            return;
        }
        localFallback = std::make_unique<SharedVocalBusMemory>();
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
    SharedVocalBusMemory* sharedMem = nullptr;
    std::unique_ptr<SharedVocalBusMemory> localFallback;
};

} // namespace AsanovSound
