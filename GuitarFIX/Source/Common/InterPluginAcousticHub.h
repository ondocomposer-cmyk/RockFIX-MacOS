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
 * Shared memory layout for Acoustic Guitar (AC GTR) instances across the DAW project.
 * Synchronizes Tone Rig Presets, Master Output Gain, 5-band Acoustic EQ, Sidechain Ducking,
 * and Ping-Pong Delay across all open AC GTR tracks.
 */
struct SharedAcousticMemory
{
    static constexpr uint32_t MagicHeader = 0x41434754; // 'ACGT'

    uint32_t magic { MagicHeader };

    // Parameter Synchronization Epochs
    std::atomic<uint32_t> syncEpoch { 0 };
    std::atomic<uint64_t> lastSenderId { 0 };
    std::atomic<int64_t> lastSyncTickMs { 0 };

    // Master Output Gain (-60.0 to +6.0 dB)
    std::atomic<float> masterOutputGain { 0.0f };

    // Active Tone Rig Preset Index (0..5) and Preset Epoch
    std::atomic<int> acousticPresetIndex { 0 };
    std::atomic<uint32_t> acousticPresetEpoch { 0 };

    // Snare Sidechain Ducking Depth (0% to 100%)
    std::atomic<float> acousticDuck { 50.0f };

    // 5-Band Surgical Acoustic EQ Parameters (0 to 100%)
    std::atomic<float> eqBodyWarmth { 0.0f }; // 140 Hz Warmth (0 to 100%)
    std::atomic<float> eqBodyNotch  { 0.0f }; // 190 Hz Boom Notch (0 to 100%)
    std::atomic<float> eqDebox      { 0.0f }; // 420 Hz Box Dip (0 to 100%)
    std::atomic<float> eqStrum      { 0.0f }; // 3.5 kHz Pick Attack (0 to 100%)
    std::atomic<float> eqSparkle    { 0.0f }; // 10.5 kHz Air Shelf (0 to 100%)

    // Ping-Pong Delay Macro Parameters
    std::atomic<float> delayEnable  { 0.0f }; // 0.0 (OFF) or 1.0 (ON)
    std::atomic<float> delayMix     { 25.0f }; // 0 to 100%
};

/**
 * InterPluginAcousticHub: Lock-free Process-Wide & Inter-Plugin Acoustic State Machine.
 * Shared across all instances of GuitarFIX running in Acoustic Guitar [ AC GTR ] mode.
 */
class InterPluginAcousticHub
{
public:
    static InterPluginAcousticHub& getInstance()
    {
        static InterPluginAcousticHub instance;
        return instance;
    }

    // -------------------------------------------------------------------------
    // Synchronized Parameters Broadcast & Retrieval
    // -------------------------------------------------------------------------
    void broadcastParam(const juce::String& paramId, float value, uint64_t senderId = 0) noexcept
    {
        auto* mem = getMemory();
        if (mem == nullptr)
            return;

        if (senderId != 0)
            mem->lastSenderId.store(senderId, std::memory_order_release);

        if (paramId == "output_gain")
        {
            mem->masterOutputGain.store(value, std::memory_order_relaxed);
        }
        else if (paramId == "ac_gtr_preset_idx")
        {
            mem->acousticPresetIndex.store((int)std::round(value), std::memory_order_relaxed);
            mem->acousticPresetEpoch.fetch_add(1, std::memory_order_release);
        }
        else if (paramId == "ac_gtr_duck")
        {
            mem->acousticDuck.store(value, std::memory_order_relaxed);
        }
        else if (paramId == "ac_gtr_body_warmth")
        {
            mem->eqBodyWarmth.store(value, std::memory_order_relaxed);
        }
        else if (paramId == "ac_gtr_body_notch")
        {
            mem->eqBodyNotch.store(value, std::memory_order_relaxed);
        }
        else if (paramId == "ac_gtr_debox")
        {
            mem->eqDebox.store(value, std::memory_order_relaxed);
        }
        else if (paramId == "ac_gtr_strum")
        {
            mem->eqStrum.store(value, std::memory_order_relaxed);
        }
        else if (paramId == "ac_gtr_sparkle")
        {
            mem->eqSparkle.store(value, std::memory_order_relaxed);
        }
        else if (paramId == "ac_gtr_delay_enable")
        {
            mem->delayEnable.store(value, std::memory_order_relaxed);
        }
        else if (paramId == "ac_gtr_delay_mix")
        {
            mem->delayMix.store(value, std::memory_order_relaxed);
        }
        else
        {
            return;
        }

        mem->lastSyncTickMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
        mem->syncEpoch.fetch_add(1, std::memory_order_release);
    }

    uint32_t getSyncEpoch() const noexcept
    {
        auto* mem = const_cast<InterPluginAcousticHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->syncEpoch.load(std::memory_order_acquire) : 0;
    }

    uint64_t getLastSenderId() const noexcept
    {
        auto* mem = const_cast<InterPluginAcousticHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->lastSenderId.load(std::memory_order_acquire) : 0;
    }

    float getMasterOutputGain() const noexcept
    {
        auto* mem = const_cast<InterPluginAcousticHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->masterOutputGain.load(std::memory_order_relaxed) : 0.0f;
    }

    int getAcousticPresetIndex() const noexcept
    {
        auto* mem = const_cast<InterPluginAcousticHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->acousticPresetIndex.load(std::memory_order_relaxed) : 0;
    }

    uint32_t getAcousticPresetEpoch() const noexcept
    {
        auto* mem = const_cast<InterPluginAcousticHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->acousticPresetEpoch.load(std::memory_order_acquire) : 0;
    }

    float getAcousticDuck() const noexcept
    {
        auto* mem = const_cast<InterPluginAcousticHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->acousticDuck.load(std::memory_order_relaxed) : 50.0f;
    }

    float getEqBodyWarmth() const noexcept
    {
        auto* mem = const_cast<InterPluginAcousticHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->eqBodyWarmth.load(std::memory_order_relaxed) : 0.0f;
    }

    float getEqBodyNotch() const noexcept
    {
        auto* mem = const_cast<InterPluginAcousticHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->eqBodyNotch.load(std::memory_order_relaxed) : 0.0f;
    }

    float getEqDebox() const noexcept
    {
        auto* mem = const_cast<InterPluginAcousticHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->eqDebox.load(std::memory_order_relaxed) : 0.0f;
    }

    float getEqStrum() const noexcept
    {
        auto* mem = const_cast<InterPluginAcousticHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->eqStrum.load(std::memory_order_relaxed) : 0.0f;
    }

    float getEqSparkle() const noexcept
    {
        auto* mem = const_cast<InterPluginAcousticHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->eqSparkle.load(std::memory_order_relaxed) : 0.0f;
    }

    float getDelayEnable() const noexcept
    {
        auto* mem = const_cast<InterPluginAcousticHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->delayEnable.load(std::memory_order_relaxed) : 0.0f;
    }

    float getDelayMix() const noexcept
    {
        auto* mem = const_cast<InterPluginAcousticHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->delayMix.load(std::memory_order_relaxed) : 25.0f;
    }

private:
    InterPluginAcousticHub()
    {
        initSharedMemory();
    }

    ~InterPluginAcousticHub()
    {
        cleanupSharedMemory();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_GuitarAcoustic_", "ga1", sizeof(SharedAcousticMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedAcousticMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedAcousticMemory::MagicHeader)
            {
                std::memset(sharedMem, 0, sizeof(SharedAcousticMemory));
                sharedMem->magic = SharedAcousticMemory::MagicHeader;
                sharedMem->acousticDuck.store(50.0f, std::memory_order_relaxed);
                sharedMem->delayMix.store(25.0f, std::memory_order_relaxed);
            }
            return;
        }
        // In-process fallback if IPC mapping fails
        localFallbackMem = std::make_unique<SharedAcousticMemory>();
        localFallbackMem->acousticDuck.store(50.0f, std::memory_order_relaxed);
        localFallbackMem->delayMix.store(25.0f, std::memory_order_relaxed);
    }

    void cleanupSharedMemory()
    {
        if (sharedMem != nullptr)
        {
            shmRegion.close();
            sharedMem = nullptr;
        }
    }

    SharedAcousticMemory* getMemory() noexcept
    {
        if (sharedMem != nullptr)
            return sharedMem;
        return localFallbackMem.get();
    }

    RockFixSharedMemoryRegion shmRegion;
    SharedAcousticMemory* sharedMem { nullptr };
    std::unique_ptr<SharedAcousticMemory> localFallbackMem;

    JUCE_DECLARE_NON_COPYABLE(InterPluginAcousticHub)
};

} // namespace AsanovSound
