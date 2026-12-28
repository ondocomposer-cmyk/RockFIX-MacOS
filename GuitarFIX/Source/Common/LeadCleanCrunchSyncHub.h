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
 * Shared memory layout for LEAD CLEAN / CRUNCH instances across the DAW project.
 * Synchronizes Solo Tone Presets, 5-band Lead EQ, and Opto Sustain Compressor parameters.
 * Note: Master Output volume and Vocal Role Mode (Solo Only vs Wide Duet) are individual per track (Immunity).
 */
struct SharedLeadCleanCrunchMemory
{
    static constexpr uint32_t MagicHeader = 0x4C434C52; // 'LCLR'

    uint32_t magic { MagicHeader };

    std::atomic<uint32_t> syncEpoch { 0 };
    std::atomic<uint64_t> lastSenderId { 0 };
    std::atomic<int64_t> lastSyncTickMs { 0 };

    // Preset Index (0..5)
    std::atomic<int> presetIndex { 0 };

    // 5-Band Lead Clean EQ (0 to 100%)
    std::atomic<float> hpfLowCut   { 0.0f };   // 120..170 Hz (HPF 18 dB/oct)
    std::atomic<float> leadBody    { 0.0f };   // 320 Hz (0..+4.5 dB, Q=1.3)
    std::atomic<float> noseCut     { 0.0f };   // 650 Hz (0..-4.0 dB, Q=2.0)
    std::atomic<float> vocalSing   { 0.0f };   // 1.8 kHz (0..+4.0 dB, Q=1.5)
    std::atomic<float> airSilk     { 0.0f };   // 8.5 kHz (0..+3.5 dB, High Shelf)

    // Opto Sustain Compressor Parameters
    std::atomic<float> compSustain { 0.0f };   // 0..100% (0 .. -8.0 dB GR)
    std::atomic<float> compRelease { 280.0f }; // 140..450 ms (default 280 ms)

    // Solo Space & Delay Parameters
    std::atomic<bool>  delayEnable { false };  // 1/8 L / 1/4 R Ping-Pong Delay
    std::atomic<float> delayMix    { 25.0f };  // Mix (0..100%)
    std::atomic<bool>  reverbSend  { true };   // MasterFIX Long Plate Reverb Send (-15 dB)
};

/**
 * LeadCleanCrunchSyncHub: Process-Wide & Inter-Plugin Synchronizer for LEAD CLEAN / CRUNCH instances.
 * Implements anti-feedback sender ID checking and lock-free atomic shared state.
 */
class LeadCleanCrunchSyncHub
{
public:
    struct SharedState
    {
        int presetIndex { 0 };
        float hpfLowCut { 0.0f };
        float leadBody { 0.0f };
        float noseCut { 0.0f };
        float vocalSing { 0.0f };
        float airSilk { 0.0f };
        float compSustain { 0.0f };
        float compRelease { 280.0f };
        bool delayEnable { false };
        float delayMix { 25.0f };
        bool reverbSend { true };
    };

    static LeadCleanCrunchSyncHub& getInstance()
    {
        static LeadCleanCrunchSyncHub instance;
        return instance;
    }

    void broadcastChange(const SharedState& newState, uint64_t senderInstanceId) noexcept
    {
        auto* mem = getMemory();
        if (mem == nullptr)
            return;

        mem->lastSenderId.store(senderInstanceId, std::memory_order_release);
        mem->presetIndex.store(newState.presetIndex, std::memory_order_relaxed);
        mem->hpfLowCut.store(newState.hpfLowCut, std::memory_order_relaxed);
        mem->leadBody.store(newState.leadBody, std::memory_order_relaxed);
        mem->noseCut.store(newState.noseCut, std::memory_order_relaxed);
        mem->vocalSing.store(newState.vocalSing, std::memory_order_relaxed);
        mem->airSilk.store(newState.airSilk, std::memory_order_relaxed);
        mem->compSustain.store(newState.compSustain, std::memory_order_relaxed);
        mem->compRelease.store(newState.compRelease, std::memory_order_relaxed);
        mem->delayEnable.store(newState.delayEnable, std::memory_order_relaxed);
        mem->delayMix.store(newState.delayMix, std::memory_order_relaxed);
        mem->reverbSend.store(newState.reverbSend, std::memory_order_relaxed);

        mem->lastSyncTickMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
        mem->syncEpoch.fetch_add(1, std::memory_order_acq_rel);
    }

    bool hasUpdate(uint32_t& localEpoch) const noexcept
    {
        auto* mem = const_cast<LeadCleanCrunchSyncHub*>(this)->getMemory();
        if (mem == nullptr)
            return false;

        const uint32_t current = mem->syncEpoch.load(std::memory_order_acquire);
        if (current != localEpoch)
        {
            localEpoch = current;
            return true;
        }
        return false;
    }

    SharedState getState() const noexcept
    {
        SharedState s;
        auto* mem = const_cast<LeadCleanCrunchSyncHub*>(this)->getMemory();
        if (mem == nullptr)
            return s;

        s.presetIndex = mem->presetIndex.load(std::memory_order_relaxed);
        s.hpfLowCut   = mem->hpfLowCut.load(std::memory_order_relaxed);
        s.leadBody    = mem->leadBody.load(std::memory_order_relaxed);
        s.noseCut     = mem->noseCut.load(std::memory_order_relaxed);
        s.vocalSing   = mem->vocalSing.load(std::memory_order_relaxed);
        s.airSilk     = mem->airSilk.load(std::memory_order_relaxed);
        s.compSustain = mem->compSustain.load(std::memory_order_relaxed);
        s.compRelease = mem->compRelease.load(std::memory_order_relaxed);
        s.delayEnable = mem->delayEnable.load(std::memory_order_relaxed);
        s.delayMix    = mem->delayMix.load(std::memory_order_relaxed);
        s.reverbSend  = mem->reverbSend.load(std::memory_order_relaxed);
        return s;
    }

    uint64_t getLastSenderId() const noexcept
    {
        auto* mem = const_cast<LeadCleanCrunchSyncHub*>(this)->getMemory();
        return mem ? mem->lastSenderId.load(std::memory_order_relaxed) : 0;
    }

    uint32_t getSyncEpoch() const noexcept
    {
        auto* mem = const_cast<LeadCleanCrunchSyncHub*>(this)->getMemory();
        return mem ? mem->syncEpoch.load(std::memory_order_relaxed) : 0;
    }

private:
    LeadCleanCrunchSyncHub()
    {
        initSharedMemory();
    }

    ~LeadCleanCrunchSyncHub()
    {
        closeSharedMemory();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_LeadCleanCrunch_", "lc1", sizeof(SharedLeadCleanCrunchMemory), isFirst);
        if (pView != nullptr)
        {
            pSharedMemory = static_cast<SharedLeadCleanCrunchMemory*>(pView);
            if (isFirst || pSharedMemory->magic != SharedLeadCleanCrunchMemory::MagicHeader)
            {
                new (pSharedMemory) SharedLeadCleanCrunchMemory();
            }
        }
        if (pSharedMemory == nullptr)
        {
            fallbackMemory = std::make_unique<SharedLeadCleanCrunchMemory>();
            pSharedMemory = fallbackMemory.get();
        }
    }

    void closeSharedMemory()
    {
        if (pSharedMemory != nullptr && fallbackMemory == nullptr)
        {
            shmRegion.close();
            pSharedMemory = nullptr;
        }
    }

    SharedLeadCleanCrunchMemory* getMemory() noexcept
    {
        return pSharedMemory;
    }

    RockFixSharedMemoryRegion shmRegion;
    SharedLeadCleanCrunchMemory* pSharedMemory { nullptr };
    std::unique_ptr<SharedLeadCleanCrunchMemory> fallbackMemory;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadCleanCrunchSyncHub)
};

} // namespace AsanovSound
