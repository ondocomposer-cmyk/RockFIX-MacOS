#pragma once
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <string>
#include <algorithm>
#include <cmath>

#include "RockFixPlatformSHM.h"

namespace AsanovSound
{

/**
 * Lock-free, zero-contention stereo ring buffer dedicated to a single sender channel.
 */
struct ReverbBusChannelRing
{
    static constexpr size_t Capacity = 16384;
    static constexpr size_t Mask = Capacity - 1;

    std::atomic<uint32_t> writePos { 0 };
    std::atomic<int64_t> lastPushTimestampMs { 0 };
    float left[Capacity] {};
    float right[Capacity] {};

    void writeBlock(const float* inL, const float* inR, int numSamples, float gainCoeff) noexcept
    {
        if (inL == nullptr || numSamples <= 0 || gainCoeff <= 0.0001f)
            return;

        const float* srcR = (inR != nullptr) ? inR : inL;

        // Silence gate (-100 dBFS): prevents silent multi-track instances (e.g. gated Toms 2..4)
        // from advancing writePos with zeros and overwriting active hits in the same ring.
        float blockPeak = 0.0f;
        for (int i = 0; i < numSamples; ++i)
            blockPeak = std::max(blockPeak, std::max(std::abs(inL[i]), std::abs(srcR[i])));
        if (blockPeak * gainCoeff < 1e-5f)
            return;

        uint32_t w = writePos.load(std::memory_order_relaxed);

        for (int i = 0; i < numSamples; ++i)
        {
            uint32_t idx = (w + (uint32_t)i) & Mask;
            float rawL = inL[i] * gainCoeff;
            float rawR = srcR[i] * gainCoeff;
            left[idx] = (std::isnan(rawL) || std::isinf(rawL)) ? 0.0f : std::clamp(rawL, -4.0f, 4.0f);
            right[idx] = (std::isnan(rawR) || std::isinf(rawR)) ? 0.0f : std::clamp(rawR, -4.0f, 4.0f);
        }

        writePos.store((w + (uint32_t)numSamples) & Mask, std::memory_order_release);
        lastPushTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    }

    void readBlock(float* outL, float* outR, int numSamples, int safetyDelaySamples, float weight = 1.0f) const noexcept
    {
        if (outL == nullptr || numSamples <= 0)
            return;

        float* destR = (outR != nullptr) ? outR : outL;
        const int64_t nowMs = juce::Time::currentTimeMillis();
        const int64_t lastPush = lastPushTimestampMs.load(std::memory_order_relaxed);

        // If sender hasn't sent audio in the last 400 ms, channel is inactive
        if (nowMs - lastPush > 400)
            return;

        uint32_t w = writePos.load(std::memory_order_acquire);
        uint32_t r = (w + Capacity - (uint32_t)numSamples - (uint32_t)std::max(0, safetyDelaySamples)) & Mask;

        for (int i = 0; i < numSamples; ++i)
        {
            uint32_t idx = (r + (uint32_t)i) & Mask;
            outL[i] += left[idx] * weight;
            destR[i] += right[idx] * weight;
        }
    }

    void clear() noexcept
    {
        writePos.store(0, std::memory_order_relaxed);
        lastPushTimestampMs.store(0, std::memory_order_relaxed);
        std::fill_n(left, Capacity, 0.0f);
        std::fill_n(right, Capacity, 0.0f);
    }
};

/**
 * Shared memory layout for InterPluginReverbBus (V3) - 100% Binary Compatible with DrumFIX and GuitarFIX.
 * Hosts dedicated per-sender ring buffers:
 *  1. snareRing: DrumFIX Snare (100%)
 *  2. guitarSnareRing: GuitarFIX Lead/Crunch snare-reverb send
 *  3. tomsRing: DrumFIX Toms (100%)
 *  4. hatRing: DrumFIX Hi-Hat (25%)
 *  5. overRing: DrumFIX Overheads (25%)
 *  6. guitarShortRing: GuitarFIX short-reverb send
 */
struct SharedReverbBusMemory
{
    static constexpr uint32_t MagicHeader = 0x52455634; // 'REV4'

    uint32_t magic { MagicHeader };
    std::atomic<bool> isMasterReverbListening { false };
    std::atomic<int64_t> lastPushTimestampMs { 0 };

    ReverbBusChannelRing snareRing;
    ReverbBusChannelRing guitarSnareRing;
    ReverbBusChannelRing tomsRing;
    ReverbBusChannelRing hatRing;
    ReverbBusChannelRing overRing;
    ReverbBusChannelRing guitarShortRing;

    // Pre-solo post-fader/post-mute VCA send levels for Aux/Reverb sends (Solo-Safe)
    std::atomic<float> vcaSendGainDb[10];
};

/**
 * Shared memory layout for VocalReverbBus (V2) - Dedicated VocalFIX <-> MasterFIX Reverb & Space Synchronization.
 */
struct SharedVocalReverbBusMemory
{
    static constexpr uint32_t MagicHeader = 0x564F4332; // 'VOC2'

    uint32_t magic { MagicHeader };
    std::atomic<bool> isMasterReverbListening { false };
    std::atomic<bool> isMasterReverbEnabled { true };
    std::atomic<float> masterSpaceAmountDb { -14.0f };
    std::atomic<float> masterSpaceScale { 1.0f };
    std::atomic<int64_t> lastMasterUpdateTimestampMs { 0 };
    std::atomic<int64_t> lastPushTimestampMs { 0 };

    ReverbBusChannelRing vocalRing;
};

/**
 * InterPluginReverbBus:
 * Dual-mapped process-wide audio routing coordinator connecting:
 * 1. DrumFIX & GuitarFIX via Local\Asanov_ReverbBus_V3_{PID} (Binary Compatible)
 * 2. VocalFIX via Local\Asanov_VocalReverbBus_V1_{PID} (Zero-UI Vocal Send)
 */
class InterPluginReverbBus
{
public:
    static InterPluginReverbBus& getInstance()
    {
        static InterPluginReverbBus instance;
        return instance;
    }

    // -------------------------------------------------------------------------
    // SNARE BUS: DrumFIX Snare (100%) + GuitarFIX Lead -> Long Plate Reverb
    // -------------------------------------------------------------------------
    void pushSnareBus(const float* inL, const float* inR, int numSamples, float gainCoeff, int64_t /*timelineSamplePos*/ = -1) noexcept
    {
        if (sharedMem == nullptr || inL == nullptr || numSamples <= 0 || gainCoeff <= 0.0001f)
            return;

        if (!sharedMem->isMasterReverbListening.load(std::memory_order_relaxed))
            return;

        sharedMem->snareRing.writeBlock(inL, inR, numSamples, gainCoeff);
        sharedMem->lastPushTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    }

    void pushGuitarSnareBus(const float* inL, const float* inR, int numSamples, float gainCoeff) noexcept
    {
        if (sharedMem == nullptr || inL == nullptr || numSamples <= 0 || gainCoeff <= 0.0001f)
            return;

        if (!sharedMem->isMasterReverbListening.load(std::memory_order_relaxed))
            return;

        sharedMem->guitarSnareRing.writeBlock(inL, inR, numSamples, gainCoeff);
        sharedMem->lastPushTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    }

    void readSnareBus(float* outL, float* outR, int numSamples, int64_t /*timelineSamplePos*/ = -1, int safetyDelaySamples = 512) noexcept
    {
        if (outL == nullptr || numSamples <= 0) return;
        float* destR = (outR != nullptr) ? outR : outL;
        std::fill_n(outL, numSamples, 0.0f);
        std::fill_n(destR, numSamples, 0.0f);

        if (sharedMem == nullptr)
            return;

        // Signal that Master Reverb is actively listening on V3
        sharedMem->isMasterReverbListening.store(true, std::memory_order_relaxed);

        sharedMem->snareRing.readBlock(outL, destR, numSamples, safetyDelaySamples, 1.0f);
        sharedMem->guitarSnareRing.readBlock(outL, destR, numSamples, safetyDelaySamples, 1.0f);
    }

    void readSnareBus(juce::AudioBuffer<float>& buffer, int numSamples, int64_t timelineSamplePos = -1, int safetyDelaySamples = 512) noexcept
    {
        readSnareBus(buffer.getWritePointer(0),
                     buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr,
                     numSamples, timelineSamplePos, safetyDelaySamples);
    }

    // -------------------------------------------------------------------------
    // VOCAL BUS: Dedicated Vocal Send -> Long Plate Reverb (with HPF 250 / LPF 6.5k)
    // -------------------------------------------------------------------------
    void pushVocalReverbBus(const float* inL, const float* inR, int numSamples, float gainCoeff) noexcept
    {
        if (vocalSharedMem == nullptr || inL == nullptr || numSamples <= 0 || gainCoeff <= 0.0001f)
            return;

        if (!vocalSharedMem->isMasterReverbListening.load(std::memory_order_relaxed))
            return;

        if (hasActiveMasterReverb() && !vocalSharedMem->isMasterReverbEnabled.load(std::memory_order_relaxed))
            return;

        vocalSharedMem->vocalRing.writeBlock(inL, inR, numSamples, gainCoeff);
        vocalSharedMem->lastPushTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    }

    void readVocalReverbBus(float* outL, float* outR, int numSamples, int safetyDelaySamples = 512) noexcept
    {
        if (outL == nullptr || numSamples <= 0) return;
        float* destR = (outR != nullptr) ? outR : outL;
        std::fill_n(outL, numSamples, 0.0f);
        std::fill_n(destR, numSamples, 0.0f);

        if (vocalSharedMem == nullptr)
            return;

        vocalSharedMem->isMasterReverbListening.store(true, std::memory_order_relaxed);
        vocalSharedMem->vocalRing.readBlock(outL, destR, numSamples, safetyDelaySamples, 1.0f);
    }

    void readVocalReverbBus(juce::AudioBuffer<float>& buffer, int numSamples, int safetyDelaySamples = 512) noexcept
    {
        readVocalReverbBus(buffer.getWritePointer(0),
                           buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr,
                           numSamples, safetyDelaySamples);
    }

    // -------------------------------------------------------------------------
    // SHORT BUS: Toms (100%), Hat/OH (25%), RhyDist (8%) -> Short Plate Reverb
    // -------------------------------------------------------------------------
    void pushShortBus(const float* inL, const float* inR, int numSamples, float gainCoeff, int64_t /*timelineSamplePos*/ = -1) noexcept
    {
        if (sharedMem == nullptr || inL == nullptr || numSamples <= 0 || gainCoeff <= 0.0001f)
            return;

        if (!sharedMem->isMasterReverbListening.load(std::memory_order_relaxed))
            return;

        if (gainCoeff > 0.5f)
            sharedMem->tomsRing.writeBlock(inL, inR, numSamples, gainCoeff);
        else
            sharedMem->overRing.writeBlock(inL, inR, numSamples, gainCoeff);

        sharedMem->lastPushTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    }

    void pushTomsBus(const float* inL, const float* inR, int numSamples, float gainCoeff = 1.0f) noexcept
    {
        if (sharedMem == nullptr || inL == nullptr || numSamples <= 0) return;
        if (!sharedMem->isMasterReverbListening.load(std::memory_order_relaxed)) return;
        sharedMem->tomsRing.writeBlock(inL, inR, numSamples, gainCoeff);
        sharedMem->lastPushTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    }

    void pushHatBus(const float* inL, const float* inR, int numSamples, float gainCoeff = 0.25f) noexcept
    {
        if (sharedMem == nullptr || inL == nullptr || numSamples <= 0) return;
        if (!sharedMem->isMasterReverbListening.load(std::memory_order_relaxed)) return;
        sharedMem->hatRing.writeBlock(inL, inR, numSamples, gainCoeff);
        sharedMem->lastPushTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    }

    void pushOverheadsBus(const float* inL, const float* inR, int numSamples, float gainCoeff = 0.25f) noexcept
    {
        if (sharedMem == nullptr || inL == nullptr || numSamples <= 0) return;
        if (!sharedMem->isMasterReverbListening.load(std::memory_order_relaxed)) return;
        sharedMem->overRing.writeBlock(inL, inR, numSamples, gainCoeff);
        sharedMem->lastPushTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    }

    void pushGuitarShortBus(const float* inL, const float* inR, int numSamples, float gainCoeff) noexcept
    {
        if (sharedMem == nullptr || inL == nullptr || numSamples <= 0 || gainCoeff <= 0.0001f) return;
        if (!sharedMem->isMasterReverbListening.load(std::memory_order_relaxed)) return;
        sharedMem->guitarShortRing.writeBlock(inL, inR, numSamples, gainCoeff);
        sharedMem->lastPushTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    }

    void readShortBus(float* outL, float* outR, int numSamples, int64_t /*timelineSamplePos*/ = -1, int safetyDelaySamples = 512) noexcept
    {
        if (outL == nullptr || numSamples <= 0) return;
        float* destR = (outR != nullptr) ? outR : outL;
        std::fill_n(outL, numSamples, 0.0f);
        std::fill_n(destR, numSamples, 0.0f);

        if (sharedMem == nullptr)
            return;

        sharedMem->isMasterReverbListening.store(true, std::memory_order_relaxed);

        sharedMem->tomsRing.readBlock(outL, destR, numSamples, safetyDelaySamples, 1.0f);
        sharedMem->hatRing.readBlock(outL, destR, numSamples, safetyDelaySamples, 1.0f);
        sharedMem->overRing.readBlock(outL, destR, numSamples, safetyDelaySamples, 1.0f);
        sharedMem->guitarShortRing.readBlock(outL, destR, numSamples, safetyDelaySamples, 1.0f);
    }

    void readShortBus(juce::AudioBuffer<float>& buffer, int numSamples, int64_t timelineSamplePos = -1, int safetyDelaySamples = 512) noexcept
    {
        readShortBus(buffer.getWritePointer(0),
                     buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr,
                     numSamples, timelineSamplePos, safetyDelaySamples);
    }

    void setMasterReverbListening(bool isListening) noexcept
    {
        if (sharedMem != nullptr)
            sharedMem->isMasterReverbListening.store(isListening, std::memory_order_relaxed);
        if (vocalSharedMem != nullptr)
            vocalSharedMem->isMasterReverbListening.store(isListening, std::memory_order_relaxed);
    }

    void clearAllSlots() noexcept
    {
        if (sharedMem != nullptr)
        {
            sharedMem->snareRing.clear();
            sharedMem->guitarSnareRing.clear();
            sharedMem->tomsRing.clear();
            sharedMem->hatRing.clear();
            sharedMem->overRing.clear();
            sharedMem->guitarShortRing.clear();
        }
        if (vocalSharedMem != nullptr)
        {
            vocalSharedMem->vocalRing.clear();
        }
    }

    bool isAnySenderActive() const noexcept
    {
        const int64_t nowMs = juce::Time::currentTimeMillis();
        if (sharedMem != nullptr)
        {
            if (nowMs - sharedMem->lastPushTimestampMs.load(std::memory_order_relaxed) < 400)
                return true;
        }
        if (vocalSharedMem != nullptr)
        {
            if (nowMs - vocalSharedMem->lastPushTimestampMs.load(std::memory_order_relaxed) < 400)
                return true;
        }
        return false;
    }

    void setGroupSendGainDb(int groupIdx, float gainDb) noexcept
    {
        if (sharedMem == nullptr || groupIdx < 0 || groupIdx >= 10)
            return;
        sharedMem->vcaSendGainDb[groupIdx].store(std::clamp(gainDb, -144.0f, 6.0f), std::memory_order_relaxed);
    }

    float getGroupSendGainDb(int groupIdx) const noexcept
    {
        if (sharedMem == nullptr || groupIdx < 0 || groupIdx >= 10)
            return 0.0f;
        return sharedMem->vcaSendGainDb[groupIdx].load(std::memory_order_relaxed);
    }

    // -------------------------------------------------------------------------
    // MASTER REVERB STATUS & SPACE AMOUNT SYNCHRONIZATION
    // -------------------------------------------------------------------------
    void updateMasterReverbStatus(bool isEnabled, float amountDb, float scaleFactor) noexcept
    {
        if (sharedMem != nullptr)
            sharedMem->isMasterReverbListening.store(isEnabled, std::memory_order_relaxed);

        if (vocalSharedMem != nullptr)
        {
            vocalSharedMem->isMasterReverbListening.store(isEnabled, std::memory_order_relaxed);
            vocalSharedMem->isMasterReverbEnabled.store(isEnabled, std::memory_order_relaxed);
            vocalSharedMem->masterSpaceAmountDb.store(amountDb, std::memory_order_relaxed);
            vocalSharedMem->masterSpaceScale.store(scaleFactor, std::memory_order_relaxed);
            vocalSharedMem->lastMasterUpdateTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
        }
    }

    bool hasActiveMasterReverb() const noexcept
    {
        if (vocalSharedMem == nullptr)
            return false;
        const int64_t nowMs = juce::Time::currentTimeMillis();
        const int64_t lastUpdate = vocalSharedMem->lastMasterUpdateTimestampMs.load(std::memory_order_relaxed);
        return (nowMs - lastUpdate < 1000);
    }

    bool isMasterReverbEnabled() const noexcept
    {
        if (vocalSharedMem == nullptr)
            return true;
        if (!hasActiveMasterReverb())
            return true;
        return vocalSharedMem->isMasterReverbEnabled.load(std::memory_order_relaxed);
    }

    float getMasterSpaceScale() const noexcept
    {
        if (vocalSharedMem == nullptr)
            return 1.0f;
        if (!hasActiveMasterReverb())
            return 1.0f;
        if (!vocalSharedMem->isMasterReverbEnabled.load(std::memory_order_relaxed))
            return 0.0f;
        return vocalSharedMem->masterSpaceScale.load(std::memory_order_relaxed);
    }

    float getMasterSpaceAmountDb() const noexcept
    {
        if (vocalSharedMem == nullptr)
            return -14.0f;
        if (!hasActiveMasterReverb())
            return -14.0f;
        return vocalSharedMem->masterSpaceAmountDb.load(std::memory_order_relaxed);
    }

private:
    InterPluginReverbBus()
    {
        initSharedMemory();
    }

    ~InterPluginReverbBus()
    {
        cleanupSharedMemory();
    }

    void initSharedMemory()
    {
        // 1. Connect to V4 Shared Memory (DrumFIX + GuitarFIX + MasterFIX Solo-Safe)
        {
            bool isFirst = false;
            void* pView = shmRegion.openOrCreate("Local\\Asanov_ReverbBus_V4_", "rb4", sizeof(SharedReverbBusMemory), isFirst);
            if (pView != nullptr)
            {
                sharedMem = static_cast<SharedReverbBusMemory*>(pView);
                if (isFirst || sharedMem->magic != SharedReverbBusMemory::MagicHeader)
                {
                    std::memset(sharedMem, 0, sizeof(SharedReverbBusMemory));
                    sharedMem->magic = SharedReverbBusMemory::MagicHeader;
                    for (int i = 0; i < 10; ++i)
                        sharedMem->vcaSendGainDb[i].store(0.0f, std::memory_order_relaxed);
                }
            }
        }

        // 2. Connect to Dedicated Vocal Reverb Bus (V2)
        {
            bool isFirst = false;
            void* pView = vocalShmRegion.openOrCreate("Local\\Asanov_VocalReverbBus_V2_", "vr2", sizeof(SharedVocalReverbBusMemory), isFirst);
            if (pView != nullptr)
            {
                vocalSharedMem = static_cast<SharedVocalReverbBusMemory*>(pView);
                if (isFirst || vocalSharedMem->magic != SharedVocalReverbBusMemory::MagicHeader)
                {
                    std::memset(vocalSharedMem, 0, sizeof(SharedVocalReverbBusMemory));
                    vocalSharedMem->magic = SharedVocalReverbBusMemory::MagicHeader;
                    vocalSharedMem->isMasterReverbListening.store(false, std::memory_order_relaxed);
                    vocalSharedMem->isMasterReverbEnabled.store(true, std::memory_order_relaxed);
                    vocalSharedMem->masterSpaceAmountDb.store(-14.0f, std::memory_order_relaxed);
                    vocalSharedMem->masterSpaceScale.store(1.0f, std::memory_order_relaxed);
                    vocalSharedMem->lastMasterUpdateTimestampMs.store(0, std::memory_order_relaxed);
                    vocalSharedMem->lastPushTimestampMs.store(0, std::memory_order_relaxed);
                }
            }
        }

        if (sharedMem == nullptr)
        {
            localFallback = std::make_unique<SharedReverbBusMemory>();
            sharedMem = localFallback.get();
            std::memset(sharedMem, 0, sizeof(SharedReverbBusMemory));
            sharedMem->magic = SharedReverbBusMemory::MagicHeader;
            for (int i = 0; i < 10; ++i)
                sharedMem->vcaSendGainDb[i].store(0.0f, std::memory_order_relaxed);
        }

        if (vocalSharedMem == nullptr)
        {
            vocalLocalFallback = std::make_unique<SharedVocalReverbBusMemory>();
            vocalSharedMem = vocalLocalFallback.get();
            std::memset(vocalSharedMem, 0, sizeof(SharedVocalReverbBusMemory));
            vocalSharedMem->magic = SharedVocalReverbBusMemory::MagicHeader;
            vocalSharedMem->isMasterReverbListening.store(false, std::memory_order_relaxed);
            vocalSharedMem->isMasterReverbEnabled.store(true, std::memory_order_relaxed);
            vocalSharedMem->masterSpaceAmountDb.store(-14.0f, std::memory_order_relaxed);
            vocalSharedMem->masterSpaceScale.store(1.0f, std::memory_order_relaxed);
            vocalSharedMem->lastMasterUpdateTimestampMs.store(0, std::memory_order_relaxed);
            vocalSharedMem->lastPushTimestampMs.store(0, std::memory_order_relaxed);
        }
    }

    void cleanupSharedMemory()
    {
        if (sharedMem != nullptr && sharedMem != localFallback.get())
        {
            shmRegion.close();
            sharedMem = nullptr;
        }
        if (vocalSharedMem != nullptr && vocalSharedMem != vocalLocalFallback.get())
        {
            vocalShmRegion.close();
            vocalSharedMem = nullptr;
        }
    }

    RockFixSharedMemoryRegion shmRegion;
    RockFixSharedMemoryRegion vocalShmRegion;
    SharedReverbBusMemory* sharedMem { nullptr };
    std::unique_ptr<SharedReverbBusMemory> localFallback;

    SharedVocalReverbBusMemory* vocalSharedMem { nullptr };
    std::unique_ptr<SharedVocalReverbBusMemory> vocalLocalFallback;

    JUCE_DECLARE_NON_COPYABLE(InterPluginReverbBus)
};

} // namespace AsanovSound
