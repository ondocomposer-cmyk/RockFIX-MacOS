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
 * Shared memory layout for LEAD DISTORTION instances across the DAW project.
 * Synchronizes Rig Presets, 4-band Lead EQ, Opto Sustain Compressor, and Space Delay/Reverb.
 * Note: Master Output volume and Vocal Role Mode (Solo Only vs Wide Duet) are strictly individual per track.
 */
struct SharedLeadDistMemory
{
    static constexpr uint32_t MagicHeader = 0x4C445354; // 'LDST'

    uint32_t magic { MagicHeader };

    std::atomic<uint32_t> syncEpoch { 0 };
    std::atomic<uint64_t> lastSenderId { 0 };
    std::atomic<int64_t> lastSyncTickMs { 0 };

    // Preset Index (0..5)
    std::atomic<int> presetIndex { 0 };

    // 4-Band Lead Distortion EQ
    std::atomic<float> eqHpf        { 140.0f }; // 120..200 Hz (HPF 18 dB/oct)
    std::atomic<float> eqBody       { 0.0f };   // 320 Hz Bell (0..+4.0 dB, Q=1.3)
    std::atomic<float> eqAggression { 0.0f };   // 2.5 kHz Bell (0..+4.0 dB, Q=1.6)
    std::atomic<float> eqBright     { 0.0f };   // 5.5 kHz Bell (0..+4.5 dB, Q=1.8)

    // Opto / FET Compressor Parameters
    std::atomic<float> compSustain  { 0.0f };   // 0..100% (0 .. -5.0 dB max GR)
    std::atomic<float> compRelease  { 180.0f }; // 60..350 ms (default 180 ms)

    // Space: Delay, Reverb & Auto-Duck FX
    std::atomic<float> spaceDelay   { 30.0f };  // 0..100% (default 30%)
    std::atomic<float> spaceReverb  { 15.0f };  // 0..100% (default 15%)
    std::atomic<bool>  spaceDuck    { true };   // Auto-Duck FX (default ON)
};

/**
 * LeadDistSyncHub: Process-Wide & Inter-Plugin Synchronizer for LEAD DIST instances.
 * Implements anti-feedback sender ID checking and lock-free atomic shared state.
 */
class LeadDistSyncHub
{
public:
    struct SharedState
    {
        int presetIndex { 0 };
        float eqHpf { 140.0f };
        float eqBody { 0.0f };
        float eqAggression { 0.0f };
        float eqBright { 0.0f };
        float compSustain { 0.0f };
        float compRelease { 180.0f };
        float spaceDelay { 30.0f };
        float spaceReverb { 15.0f };
        bool spaceDuck { true };
    };

    static LeadDistSyncHub& getInstance()
    {
        static LeadDistSyncHub instance;
        return instance;
    }

    void broadcastChange(const SharedState& newState, uint64_t senderInstanceId) noexcept
    {
        auto* mem = getMemory();
        if (mem == nullptr)
            return;

        mem->lastSenderId.store(senderInstanceId, std::memory_order_release);
        mem->presetIndex.store(newState.presetIndex, std::memory_order_relaxed);
        mem->eqHpf.store(newState.eqHpf, std::memory_order_relaxed);
        mem->eqBody.store(newState.eqBody, std::memory_order_relaxed);
        mem->eqAggression.store(newState.eqAggression, std::memory_order_relaxed);
        mem->eqBright.store(newState.eqBright, std::memory_order_relaxed);
        mem->compSustain.store(newState.compSustain, std::memory_order_relaxed);
        mem->compRelease.store(newState.compRelease, std::memory_order_relaxed);
        mem->spaceDelay.store(newState.spaceDelay, std::memory_order_relaxed);
        mem->spaceReverb.store(newState.spaceReverb, std::memory_order_relaxed);
        mem->spaceDuck.store(newState.spaceDuck, std::memory_order_relaxed);

        mem->lastSyncTickMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
        mem->syncEpoch.fetch_add(1, std::memory_order_release);
    }

    SharedState getState() const noexcept
    {
        SharedState s;
        auto* mem = getMemory();
        if (mem != nullptr)
        {
            s.presetIndex = mem->presetIndex.load(std::memory_order_relaxed);
            s.eqHpf = mem->eqHpf.load(std::memory_order_relaxed);
            s.eqBody = mem->eqBody.load(std::memory_order_relaxed);
            s.eqAggression = mem->eqAggression.load(std::memory_order_relaxed);
            s.eqBright = mem->eqBright.load(std::memory_order_relaxed);
            s.compSustain = mem->compSustain.load(std::memory_order_relaxed);
            s.compRelease = mem->compRelease.load(std::memory_order_relaxed);
            s.spaceDelay = mem->spaceDelay.load(std::memory_order_relaxed);
            s.spaceReverb = mem->spaceReverb.load(std::memory_order_relaxed);
            s.spaceDuck = mem->spaceDuck.load(std::memory_order_relaxed);
        }
        return s;
    }

    uint32_t getSyncEpoch() const noexcept
    {
        auto* mem = getMemory();
        return mem ? mem->syncEpoch.load(std::memory_order_acquire) : 0;
    }

    uint64_t getLastSenderId() const noexcept
    {
        auto* mem = getMemory();
        return mem ? mem->lastSenderId.load(std::memory_order_acquire) : 0;
    }

private:
    LeadDistSyncHub()
    {
        initSharedMemory();
    }

    ~LeadDistSyncHub()
    {
        cleanupSharedMemory();
    }

    SharedLeadDistMemory* getMemory() const noexcept
    {
        return sharedMem != nullptr ? sharedMem : fallbackMem.get();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_LeadDistSync_", "ld1", sizeof(SharedLeadDistMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedLeadDistMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedLeadDistMemory::MagicHeader)
            {
                new (sharedMem) SharedLeadDistMemory();
            }
        }
        if (sharedMem == nullptr)
        {
            fallbackMem = std::make_unique<SharedLeadDistMemory>();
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
    SharedLeadDistMemory* sharedMem { nullptr };
    std::unique_ptr<SharedLeadDistMemory> fallbackMem;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadDistSyncHub)
};

} // namespace AsanovSound
