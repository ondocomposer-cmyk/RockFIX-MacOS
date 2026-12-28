#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <cstdint>
#include <string>
#include <memory>
#include <algorithm>

#include "RockFixPlatformSHM.h"

namespace AsanovSound
{

/**
 * Shared memory layout for lock-free snare transient hit trigger broadcast.
 * Isolated per DAW process ID.
 */
struct SharedSnareHitBusMemory
{
    static constexpr uint32_t MagicHeader = 0x534E4854; // 'SNHT'
    uint32_t magic { MagicHeader };
    std::atomic<uint64_t> hitCounter { 0 };
    std::atomic<float> latestVelocity { 0.0f };
    std::atomic<int64_t> lastPushTimestampMs { 0 };
};

/**
 * InterPluginSnareHitBus: Lock-Free high-speed snare trigger bus.
 * Transmits transient hit onsets and velocity from DrumFIX Snare to DrumFIX Overheads
 * (and any other cymbal tracks) across different tracks in the DAW.
 */
class InterPluginSnareHitBus
{
public:
    static InterPluginSnareHitBus& getInstance()
    {
        static InterPluginSnareHitBus instance;
        return instance;
    }

    // Called from any DrumFIX instance in SNARE mode upon transient attack detection
    void registerSnareHit(float normalizedVelocity) noexcept
    {
        float vel = juce::jlimit(0.0f, 1.0f, normalizedVelocity);
        if (sharedMem != nullptr)
        {
            sharedMem->latestVelocity.store(vel, std::memory_order_relaxed);
            sharedMem->hitCounter.fetch_add(1, std::memory_order_release);
            sharedMem->lastPushTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
        }
        else
        {
            latestVelocity.store(vel, std::memory_order_relaxed);
            hitCounter.fetch_add(1, std::memory_order_release);
        }
    }

    // Polled by each DrumFIX instance in OVERHEADS mode
    bool consumeHitIfUpdated(uint64_t& lastSeenCounter, float& outVelocity) noexcept
    {
        if (sharedMem != nullptr)
        {
            uint64_t current = sharedMem->hitCounter.load(std::memory_order_acquire);
            if (current != lastSeenCounter)
            {
                lastSeenCounter = current;
                outVelocity = sharedMem->latestVelocity.load(std::memory_order_relaxed);
                return true;
            }
            return false;
        }

        uint64_t current = hitCounter.load(std::memory_order_acquire);
        if (current != lastSeenCounter)
        {
            lastSeenCounter = current;
            outVelocity = latestVelocity.load(std::memory_order_relaxed);
            return true;
        }
        return false;
    }

    uint64_t getHitCount() const noexcept
    {
        if (sharedMem != nullptr)
            return sharedMem->hitCounter.load(std::memory_order_relaxed);
        return hitCounter.load(std::memory_order_relaxed);
    }

    float getLatestVelocity() const noexcept
    {
        if (sharedMem != nullptr)
            return sharedMem->latestVelocity.load(std::memory_order_relaxed);
        return latestVelocity.load(std::memory_order_relaxed);
    }

private:
    InterPluginSnareHitBus()
    {
        initSharedMemory();
    }

    ~InterPluginSnareHitBus()
    {
        cleanupSharedMemory();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_SnareHitBus_V1_", "sh1", sizeof(SharedSnareHitBusMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedSnareHitBusMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedSnareHitBusMemory::MagicHeader)
            {
                new (sharedMem) SharedSnareHitBusMemory();
            }
            return;
        }
        localFallback = std::make_unique<SharedSnareHitBusMemory>();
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
    SharedSnareHitBusMemory* sharedMem = nullptr;
    std::unique_ptr<SharedSnareHitBusMemory> localFallback;

    std::atomic<uint64_t> hitCounter { 0 };
    std::atomic<float> latestVelocity { 0.0f };
};

} // namespace AsanovSound

using InterPluginSnareHitBus = AsanovSound::InterPluginSnareHitBus;
