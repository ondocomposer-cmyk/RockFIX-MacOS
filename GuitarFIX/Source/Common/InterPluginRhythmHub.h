#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <string>
#include <algorithm>
#include <cmath>

#include "RockFixPlatformSHM.h"

namespace AsanovSound
{

/**
 * Shared memory layout for Rhythm Distortion instances across the DAW project.
 * Synchronizes Master Output, 5-band EQ, and Left/Right loudness balancing.
 */
struct SharedRhythmMemory
{
    static constexpr uint32_t MagicHeader = 0x52485954; // 'RHYT'

    uint32_t magic { MagicHeader };

    // Parameter Synchronization Epoch
    std::atomic<uint32_t> syncEpoch { 0 };
    std::atomic<int64_t> lastSyncTickMs { 0 };

    // Master Output Gain (-60.0 to +6.0 dB)
    std::atomic<float> masterOutputGain { 0.0f };

    // Snare Sidechain Ducking Depth (0% to 100%)
    std::atomic<float> rhythmDuck { 50.0f };

    // 5-Band Surgical EQ Parameters
    std::atomic<float> eqClarity { 0.0f }; // 280 Hz Bell (0 to 4 dB cut)
    std::atomic<float> eqTight   { 0.0f }; // 105 Hz Dynamic Bell (0 to 5 dB reduction)
    std::atomic<float> eqDepth   { 0.0f }; // 1.3 kHz Bell (-3 to +3.5 dB)
    std::atomic<float> eqBite    { 0.0f }; // 2.8 kHz Bell (0 to 3 dB boost)
    std::atomic<float> eqSmooth  { 0.0f }; // 4.1 kHz Notch (0 to 5.5 dB cut)

    // Active Guitar Tone Rig Preset (0..5: Modern Metal, Heavy/Thrash, Classic Rock, Punk/Alt Rock, Indie/Garage, Doom/Stoner)
    std::atomic<int> rhythmPresetIndex { 0 };
    std::atomic<uint32_t> rhythmPresetEpoch { 0 };

    // Separate Tracks Level Balancer Telemetry (RMS energy & timestamps)
    std::atomic<float> leftRmsEnergy { 0.0f };
    std::atomic<float> rightRmsEnergy { 0.0f };
    std::atomic<int64_t> lastLeftTickMs { 0 };
    std::atomic<int64_t> lastRightTickMs { 0 };
};

/**
 * InterPluginRhythmHub: Lock-free Process-Wide Rhythm Sync & Loudness State Machine.
 * Shared across all instances of GuitarFIX running in Rhythm Distortion mode.
 */
class InterPluginRhythmHub
{
public:
    static InterPluginRhythmHub& getInstance()
    {
        static InterPluginRhythmHub instance;
        return instance;
    }

    // -------------------------------------------------------------------------
    // Loudness Balancer Telemetry (Lock-free)
    // -------------------------------------------------------------------------
    void postLeftRms(float rmsPower) noexcept
    {
        auto* mem = getMemory();
        if (mem != nullptr)
        {
            mem->leftRmsEnergy.store(rmsPower, std::memory_order_relaxed);
            mem->lastLeftTickMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
        }
    }

    void postRightRms(float rmsPower) noexcept
    {
        auto* mem = getMemory();
        if (mem != nullptr)
        {
            mem->rightRmsEnergy.store(rmsPower, std::memory_order_relaxed);
            mem->lastRightTickMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
        }
    }

    /**
     * Calculates the differential trim in dB to equalize loudness between Left and Right tracks.
     * Returns 0.0 dB if only one guitar is currently active.
     */
    float getDifferentialTrimDb(bool isLeft) noexcept
    {
        auto* mem = getMemory();
        if (mem == nullptr)
            return 0.0f;

        const int64_t now = juce::Time::currentTimeMillis();
        const int64_t lTick = mem->lastLeftTickMs.load(std::memory_order_relaxed);
        const int64_t rTick = mem->lastRightTickMs.load(std::memory_order_relaxed);

        // Require both tracks to have been active within the last 400 ms
        if ((now - lTick) > 400 || (now - rTick) > 400)
            return 0.0f;

        const float lPower = mem->leftRmsEnergy.load(std::memory_order_relaxed);
        const float rPower = mem->rightRmsEnergy.load(std::memory_order_relaxed);

        // Check minimum gate floor (-60 dBFS)
        if (lPower < 1e-6f || rPower < 1e-6f)
            return 0.0f;

        const float lDb = 10.0f * std::log10(lPower + 1e-12f);
        const float rDb = 10.0f * std::log10(rPower + 1e-12f);
        const float diffDb = std::clamp(lDb - rDb, -3.0f, 3.0f);

        // Evenly balance: hotter track trimmed down, quieter track gently lifted
        return isLeft ? (-0.5f * diffDb) : (+0.5f * diffDb);
    }

    // -------------------------------------------------------------------------
    // Synchronized Parameters Broadcast & Retrieval
    // -------------------------------------------------------------------------
    void broadcastParam(const juce::String& paramId, float value) noexcept
    {
        auto* mem = getMemory();
        if (mem == nullptr)
            return;

        if (paramId == "output_gain")
            mem->masterOutputGain.store(value, std::memory_order_relaxed);
        else if (paramId == "rhythm_duck")
            mem->rhythmDuck.store(value, std::memory_order_relaxed);
        else if (paramId == "rhythm_eq_clarity")
            mem->eqClarity.store(value, std::memory_order_relaxed);
        else if (paramId == "rhythm_eq_tight")
            mem->eqTight.store(value, std::memory_order_relaxed);
        else if (paramId == "rhythm_eq_depth")
            mem->eqDepth.store(value, std::memory_order_relaxed);
        else if (paramId == "rhythm_eq_bite")
            mem->eqBite.store(value, std::memory_order_relaxed);
        else if (paramId == "rhythm_eq_smooth")
            mem->eqSmooth.store(value, std::memory_order_relaxed);
        else if (paramId == "rhy_dist_preset")
        {
            mem->rhythmPresetIndex.store((int)std::round(value), std::memory_order_relaxed);
            mem->rhythmPresetEpoch.fetch_add(1, std::memory_order_release);
        }
        else
            return;

        mem->lastSyncTickMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
        mem->syncEpoch.fetch_add(1, std::memory_order_release);
    }

    uint32_t getSyncEpoch() const noexcept
    {
        auto* mem = const_cast<InterPluginRhythmHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->syncEpoch.load(std::memory_order_acquire) : 0;
    }

    float getMasterOutputGain() const noexcept
    {
        auto* mem = const_cast<InterPluginRhythmHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->masterOutputGain.load(std::memory_order_relaxed) : 0.0f;
    }

    float getRhythmDuck() const noexcept
    {
        auto* mem = const_cast<InterPluginRhythmHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->rhythmDuck.load(std::memory_order_relaxed) : 50.0f;
    }

    float getEqClarity() const noexcept
    {
        auto* mem = const_cast<InterPluginRhythmHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->eqClarity.load(std::memory_order_relaxed) : 0.0f;
    }

    float getEqTight() const noexcept
    {
        auto* mem = const_cast<InterPluginRhythmHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->eqTight.load(std::memory_order_relaxed) : 0.0f;
    }

    float getEqDepth() const noexcept
    {
        auto* mem = const_cast<InterPluginRhythmHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->eqDepth.load(std::memory_order_relaxed) : 0.0f;
    }

    float getEqBite() const noexcept
    {
        auto* mem = const_cast<InterPluginRhythmHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->eqBite.load(std::memory_order_relaxed) : 0.0f;
    }

    float getEqSmooth() const noexcept
    {
        auto* mem = const_cast<InterPluginRhythmHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->eqSmooth.load(std::memory_order_relaxed) : 0.0f;
    }

    int getRhythmPresetIndex() const noexcept
    {
        auto* mem = const_cast<InterPluginRhythmHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->rhythmPresetIndex.load(std::memory_order_relaxed) : 0;
    }

    uint32_t getRhythmPresetEpoch() const noexcept
    {
        auto* mem = const_cast<InterPluginRhythmHub*>(this)->getMemory();
        return (mem != nullptr) ? mem->rhythmPresetEpoch.load(std::memory_order_acquire) : 0;
    }

private:
    InterPluginRhythmHub()
    {
        initSharedMemory();
    }

    ~InterPluginRhythmHub()
    {
        cleanupSharedMemory();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_GuitarRhythm_", "gr1", sizeof(SharedRhythmMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedRhythmMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedRhythmMemory::MagicHeader)
            {
                std::memset(sharedMem, 0, sizeof(SharedRhythmMemory));
                sharedMem->magic = SharedRhythmMemory::MagicHeader;
            }
            return;
        }
        // Fallback to process-local memory if IPC fails
        localFallbackMem = std::make_unique<SharedRhythmMemory>();
    }

    void cleanupSharedMemory()
    {
        if (sharedMem != nullptr)
        {
            shmRegion.close();
            sharedMem = nullptr;
        }
    }

    SharedRhythmMemory* getMemory() noexcept
    {
        if (sharedMem != nullptr)
            return sharedMem;
        return localFallbackMem.get();
    }

    RockFixSharedMemoryRegion shmRegion;
    SharedRhythmMemory* sharedMem { nullptr };
    std::unique_ptr<SharedRhythmMemory> localFallbackMem;

    JUCE_DECLARE_NON_COPYABLE(InterPluginRhythmHub)
};

} // namespace AsanovSound
