#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "RockFixPlatformSHM.h"

namespace AsanovSound
{

/**
 * Shared memory layout for CLEAN / CRUNCH instances across the DAW project.
 * Synchronizes Tone Rig Presets, 5-band Clean EQ, Optical Compressor parameters, and Master Output volume.
 * Note: Track Mode (Left/Right/Doubler) remains individual per track.
 */
struct SharedCleanCrunchMemory
{
    static constexpr uint32_t MagicHeader = 0x434C4353; // 'CLCS'

    uint32_t magic { MagicHeader };

    std::atomic<uint32_t> syncEpoch { 0 };
    std::atomic<uint64_t> lastSenderId { 0 };
    std::atomic<int64_t> lastSyncTickMs { 0 };

    // Preset Index (0..5)
    std::atomic<int> presetIndex { 0 };

    // 5-Band Clean EQ (0 to 100%)
    std::atomic<float> hpfTight    { 0.0f }; // 100..140 Hz
    std::atomic<float> bodyWarmth  { 0.0f }; // 250 Hz (0..+4 dB)
    std::atomic<float> boxDip      { 0.0f }; // 450 Hz (0..-4 dB)
    std::atomic<float> biteAttack  { 0.0f }; // 2.8 kHz (0..+4 dB)
    std::atomic<float> sparkleAir  { 0.0f }; // 11 kHz (0..+4 dB)

    // Optical Compressor Parameters
    std::atomic<float> compDensity { 0.0f };   // 0..100%
    std::atomic<float> compRelease { 120.0f }; // 80..160 ms (default 120 ms)

    // Master Output Gain (dB)
    std::atomic<float> outputGainDb { 0.0f };
};

/**
 * CleanCrunchSyncHub: Process-Wide & Inter-Plugin Synchronizer for CLEAN / CRUNCH instances.
 * Implements anti-feedback sender ID checking and lock-free atomic shared state.
 */
class CleanCrunchSyncHub
{
public:
    struct SharedState
    {
        int presetIndex { 0 };
        float hpfTight { 0.0f };
        float bodyWarmth { 0.0f };
        float boxDip { 0.0f };
        float biteAttack { 0.0f };
        float sparkleAir { 0.0f };
        float compDensity { 0.0f };
        float compRelease { 120.0f };
        float outputGainDb { 0.0f };
    };

    static CleanCrunchSyncHub& getInstance()
    {
        static CleanCrunchSyncHub instance;
        return instance;
    }

    void broadcastChange(const SharedState& newState, uint64_t senderInstanceId) noexcept
    {
        auto* mem = getMemory();
        if (mem == nullptr)
            return;

        mem->lastSenderId.store(senderInstanceId, std::memory_order_release);
        mem->presetIndex.store(newState.presetIndex, std::memory_order_relaxed);
        mem->hpfTight.store(newState.hpfTight, std::memory_order_relaxed);
        mem->bodyWarmth.store(newState.bodyWarmth, std::memory_order_relaxed);
        mem->boxDip.store(newState.boxDip, std::memory_order_relaxed);
        mem->biteAttack.store(newState.biteAttack, std::memory_order_relaxed);
        mem->sparkleAir.store(newState.sparkleAir, std::memory_order_relaxed);
        mem->compDensity.store(newState.compDensity, std::memory_order_relaxed);
        mem->compRelease.store(newState.compRelease, std::memory_order_relaxed);
        mem->outputGainDb.store(newState.outputGainDb, std::memory_order_relaxed);

        mem->lastSyncTickMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
        mem->syncEpoch.fetch_add(1, std::memory_order_acq_rel);
    }

    bool hasUpdate(uint32_t& localEpoch) const noexcept
    {
        auto* mem = const_cast<CleanCrunchSyncHub*>(this)->getMemory();
        if (mem == nullptr)
            return false;

        const uint32_t current = mem->syncEpoch.load(std::memory_order_acquire);
        if (localEpoch != current)
        {
            localEpoch = current;
            return true;
        }
        return false;
    }

    SharedState getState() const noexcept
    {
        SharedState s;
        auto* mem = const_cast<CleanCrunchSyncHub*>(this)->getMemory();
        if (mem != nullptr)
        {
            s.presetIndex = mem->presetIndex.load(std::memory_order_relaxed);
            s.hpfTight    = mem->hpfTight.load(std::memory_order_relaxed);
            s.bodyWarmth  = mem->bodyWarmth.load(std::memory_order_relaxed);
            s.boxDip      = mem->boxDip.load(std::memory_order_relaxed);
            s.biteAttack  = mem->biteAttack.load(std::memory_order_relaxed);
            s.sparkleAir  = mem->sparkleAir.load(std::memory_order_relaxed);
            s.compDensity = mem->compDensity.load(std::memory_order_relaxed);
            s.compRelease = mem->compRelease.load(std::memory_order_relaxed);
            s.outputGainDb = mem->outputGainDb.load(std::memory_order_relaxed);
        }
        return s;
    }

    uint64_t getLastSenderId() const noexcept
    {
        auto* mem = const_cast<CleanCrunchSyncHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->lastSenderId.load(std::memory_order_acquire) : 0;
    }

    uint32_t getSyncEpoch() const noexcept
    {
        auto* mem = const_cast<CleanCrunchSyncHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->syncEpoch.load(std::memory_order_acquire) : 0;
    }

private:
    CleanCrunchSyncHub()
    {
        initSharedMemory();
    }

    ~CleanCrunchSyncHub()
    {
        cleanupSharedMemory();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_GuitarCleanCrunch_v2_", "cc2", sizeof(SharedCleanCrunchMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedCleanCrunchMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedCleanCrunchMemory::MagicHeader)
            {
                std::memset(sharedMem, 0, sizeof(SharedCleanCrunchMemory));
                sharedMem->magic = SharedCleanCrunchMemory::MagicHeader;
                sharedMem->compRelease.store(120.0f, std::memory_order_relaxed);
            }
            return;
        }
        localFallbackMem = std::make_unique<SharedCleanCrunchMemory>();
        localFallbackMem->compRelease.store(120.0f, std::memory_order_relaxed);
    }

    void cleanupSharedMemory()
    {
        if (sharedMem != nullptr)
        {
            shmRegion.close();
            sharedMem = nullptr;
        }
    }

    SharedCleanCrunchMemory* getMemory() noexcept
    {
        if (sharedMem != nullptr)
            return sharedMem;
        return localFallbackMem.get();
    }

    RockFixSharedMemoryRegion shmRegion;
    SharedCleanCrunchMemory* sharedMem { nullptr };
    std::unique_ptr<SharedCleanCrunchMemory> localFallbackMem;

    JUCE_DECLARE_NON_COPYABLE(CleanCrunchSyncHub)
};

} // namespace AsanovSound
