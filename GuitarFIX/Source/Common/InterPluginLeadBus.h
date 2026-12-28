#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <string>
#include <algorithm>

#include "RockFixPlatformSHM.h"

namespace AsanovSound
{

struct SharedLeadBusMemory
{
    static constexpr uint32_t MagicHeader = 0x4C454144; // 'LEAD'

    uint32_t magic { MagicHeader };
    std::atomic<int64_t> lastPushTimestampMs { 0 };
    std::atomic<float> latestRms { 0.0f };
    std::atomic<float> latestPeak { 0.0f };
    std::atomic<bool> leadSoloActive { false };
    std::atomic<bool> isSoloCenterMode { false };
    std::atomic<int> instanceCount { 0 };

    // Multi-Lead peak tracking for Rhythm ducking
    std::atomic<float> currentBlockLeadEnvelope { 0.0f };
    std::atomic<int64_t> lastLeadPushTimestampMs { 0 };
    std::atomic<int> leadInstanceCount { 0 };
};

/**
 * InterPluginLeadBus: Process-wide IPC shared memory bus for Lead Guitar Solo telemetry.
 * Connects Lead Guitars (LEAD DIST and LEAD CLEAN / CRUNCH) to Rhythm tracks (RHY DIST, CLEAN / CRUNCH).
 * Supports Multi-Lead Peak Maxing across parallel solo tracks and Pre-FX tapping.
 */
class InterPluginLeadBus
{
public:
    static InterPluginLeadBus& getInstance()
    {
        static InterPluginLeadBus instance;
        return instance;
    }

    void registerLeadActive()
    {
        if (sharedMem != nullptr)
        {
            sharedMem->instanceCount.fetch_add(1, std::memory_order_relaxed);
            sharedMem->leadInstanceCount.fetch_add(1, std::memory_order_relaxed);
        }
    }

    void unregisterLead()
    {
        if (sharedMem != nullptr)
        {
            int remaining = sharedMem->instanceCount.fetch_sub(1, std::memory_order_relaxed) - 1;
            sharedMem->leadInstanceCount.fetch_sub(1, std::memory_order_relaxed);
            if (remaining <= 0)
            {
                sharedMem->leadSoloActive.store(false, std::memory_order_release);
                sharedMem->currentBlockLeadEnvelope.store(0.0f, std::memory_order_relaxed);
            }
        }
    }

    // Called from Lead Guitar (LEAD DIST or LEAD CLEAN/CRUNCH) strictly pre-FX:
    // Uses atomic compare-exchange for Multi-Lead Peak Maxing across parallel lead tracks.
    void pushLeadBlock(float peakAmp, float rmsPower)
    {
        if (sharedMem == nullptr)
            return;

        const int64_t nowMs = juce::Time::currentTimeMillis();
        const int64_t lastPush = sharedMem->lastLeadPushTimestampMs.load(std::memory_order_relaxed);

        if ((nowMs - lastPush) > 15)
        {
            sharedMem->lastLeadPushTimestampMs.store(nowMs, std::memory_order_release);
            sharedMem->currentBlockLeadEnvelope.store(peakAmp, std::memory_order_relaxed);
        }
        else
        {
            float cur = sharedMem->currentBlockLeadEnvelope.load(std::memory_order_relaxed);
            while (peakAmp > cur && !sharedMem->currentBlockLeadEnvelope.compare_exchange_weak(cur, peakAmp, std::memory_order_relaxed))
            {
            }
        }

        sharedMem->lastPushTimestampMs.store(nowMs, std::memory_order_release);
        sharedMem->latestRms.store(rmsPower, std::memory_order_relaxed);
        sharedMem->latestPeak.store(peakAmp, std::memory_order_relaxed);
        sharedMem->leadSoloActive.store(peakAmp > 0.005f || rmsPower > 1.0e-3f, std::memory_order_release);
    }

    // Legacy method for backward compatibility
    void pushLeadMetrics(float rmsPower, float peakAmp, bool isSoloCenter, bool /*isPlaying*/)
    {
        if (sharedMem != nullptr)
            sharedMem->isSoloCenterMode.store(isSoloCenter, std::memory_order_relaxed);
        pushLeadBlock(peakAmp, rmsPower);
    }

    // Query whether any lead guitar instance is currently active (timeout 200 ms)
    bool isLeadActive() const noexcept
    {
        if (sharedMem == nullptr)
            return false;

        const int64_t lastPush = sharedMem->lastLeadPushTimestampMs.load(std::memory_order_acquire);
        const int64_t nowMs = juce::Time::currentTimeMillis();

        return (nowMs - lastPush) <= 200;
    }

    // Query whether solo is active and actively playing
    bool isLeadSoloActive() const noexcept
    {
        return isLeadActive() && (getLatestLeadRms() > 1.0e-3f || getLeadEnvelope() > 0.005f);
    }

    bool isSoloCenterMode() const noexcept
    {
        return sharedMem != nullptr && sharedMem->isSoloCenterMode.load(std::memory_order_relaxed);
    }

    float getLatestLeadRms() const noexcept
    {
        return sharedMem != nullptr ? sharedMem->latestRms.load(std::memory_order_relaxed) : 0.0f;
    }

    float getLatestLeadPeak() const noexcept
    {
        return sharedMem != nullptr ? sharedMem->latestPeak.load(std::memory_order_relaxed) : 0.0f;
    }

    float getLeadEnvelope() const noexcept
    {
        if (!isLeadActive())
            return 0.0f;
        return sharedMem->currentBlockLeadEnvelope.load(std::memory_order_relaxed);
    }

private:
    InterPluginLeadBus()
    {
        initSharedMemory();
    }

    ~InterPluginLeadBus()
    {
        cleanupSharedMemory();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_LeadBus_", "lb1", sizeof(SharedLeadBusMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedLeadBusMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedLeadBusMemory::MagicHeader)
            {
                new (sharedMem) SharedLeadBusMemory();
            }
        }
        if (sharedMem == nullptr)
        {
            fallbackMem = std::make_unique<SharedLeadBusMemory>();
            sharedMem = fallbackMem.get();
        }
    }

    void cleanupSharedMemory()
    {
        if (sharedMem != nullptr && sharedMem != fallbackMem.get())
        {
            shmRegion.close();
            sharedMem = nullptr;
        }
        fallbackMem.reset();
    }

    RockFixSharedMemoryRegion shmRegion;
    SharedLeadBusMemory* sharedMem { nullptr };
    std::unique_ptr<SharedLeadBusMemory> fallbackMem;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InterPluginLeadBus)
};

} // namespace AsanovSound
