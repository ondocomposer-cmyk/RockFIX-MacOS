#pragma once
#include <juce_core/juce_core.h>
#include <array>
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
struct DrumBusChannelRing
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

        // If sender hasn't sent audio in the last 500 ms, channel is inactive
        if (nowMs - lastPush > 500)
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
};

/**
 * Shared memory layout for InterPluginDrumBus.
 * Accessible across all instances of DrumFIX within the DAW process.
 */
struct SharedDrumBusMemory
{
    static constexpr uint32_t MagicHeader = 0x44525533; // 'DRM3'

    uint32_t magic { MagicHeader };
    std::atomic<bool> isRoomGeneratorListening { false };
    std::atomic<int64_t> lastPushTimestampMs { 0 };
    std::atomic<float> latestPeakL { 0.0f };
    std::atomic<float> latestPeakR { 0.0f };

    // Dedicated per-sender lock-free channels (ZERO thread contention):
    DrumBusChannelRing kickRing;      // Slot 0 (80%)
    DrumBusChannelRing snareRing;     // Slot 1 (100%)
    DrumBusChannelRing tomsRing;      // Slot 2 (90%)
    DrumBusChannelRing hatRing;       // Slot 3 (35%)
    DrumBusChannelRing overRing;      // Slot 4 (35%)
};

/**
 * InterPluginDrumBus: Lock-free Process-Wide Drum Summing Bus
 *
 * Architecture:
 * - Dedicated per-sender circular channels (Kick, Snare, Toms, Hat, Overheads)
 * - Zero thread contention, zero spinlocks, zero atomic CAS per sample
 * - Receiver (Room in GENERATE ROOM mode) sums channels safely 1 buffer behind
 * - If Room is in REAL MIC mode (default), receiver flag is false and senders bypass completely (0% CPU)
 */
class InterPluginDrumBus
{
public:
    static InterPluginDrumBus& getInstance()
    {
        static InterPluginDrumBus instance;
        return instance;
    }

    // Push audio block with studio gain coefficient from drum senders
    void pushDrumAudioBlock(const float* inL, const float* inR, int numSamples, float gainCoeff, int64_t /*timelineSamplePos*/ = -1) noexcept
    {
        if (sharedMem == nullptr || inL == nullptr || numSamples <= 0 || gainCoeff <= 0.0001f)
            return;

        // If RoomFix is not in GENERATE ROOM mode, no one is listening -> zero CPU!
        if (!sharedMem->isRoomGeneratorListening.load(std::memory_order_relaxed))
            return;

        // Determine sender channel by gain coefficient
        if (std::abs(gainCoeff - 0.80f) < 0.02f)
            sharedMem->kickRing.writeBlock(inL, inR, numSamples, 1.0f);
        else if (std::abs(gainCoeff - 1.00f) < 0.02f)
            sharedMem->snareRing.writeBlock(inL, inR, numSamples, 1.0f);
        else if (std::abs(gainCoeff - 0.90f) < 0.02f)
            sharedMem->tomsRing.writeBlock(inL, inR, numSamples, 1.0f);
        else if (std::abs(gainCoeff - 0.35f) < 0.02f)
            sharedMem->overRing.writeBlock(inL, inR, numSamples, 1.0f);
        else
            sharedMem->snareRing.writeBlock(inL, inR, numSamples, gainCoeff);

        sharedMem->lastPushTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    }

    // Specific slot push for explicit routing
    void pushSlotAudioBlock(int slot, const float* inL, const float* inR, int numSamples, float gainCoeff) noexcept
    {
        if (sharedMem == nullptr || inL == nullptr || numSamples <= 0 || gainCoeff <= 0.0001f)
            return;

        if (!sharedMem->isRoomGeneratorListening.load(std::memory_order_relaxed))
            return;

        switch (slot)
        {
            case 0: sharedMem->kickRing.writeBlock(inL, inR, numSamples, gainCoeff); break;
            case 1: sharedMem->snareRing.writeBlock(inL, inR, numSamples, gainCoeff); break;
            case 2: sharedMem->tomsRing.writeBlock(inL, inR, numSamples, gainCoeff); break;
            case 3: sharedMem->hatRing.writeBlock(inL, inR, numSamples, gainCoeff); break;
            case 4: sharedMem->overRing.writeBlock(inL, inR, numSamples, gainCoeff); break;
            default: break;
        }

        sharedMem->lastPushTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    }

    // Pull summed stereo audio block for Room Generator
    void pullDrumAudioBlock(float* outL, float* outR, int numSamples, int64_t /*timelineSamplePos*/ = -1, int lookaheadDelaySamples = 512) noexcept
    {
        if (outL == nullptr || numSamples <= 0)
            return;

        float* destR = (outR != nullptr) ? outR : outL;
        std::fill_n(outL, numSamples, 0.0f);
        std::fill_n(destR, numSamples, 0.0f);

        if (sharedMem == nullptr)
            return;

        // Mark Room Generator active so senders stream audio
        sharedMem->isRoomGeneratorListening.store(true, std::memory_order_relaxed);

        // Sum drum senders with studio balance coefficients
        sharedMem->kickRing.readBlock(outL, destR, numSamples, lookaheadDelaySamples, 0.80f);
        sharedMem->snareRing.readBlock(outL, destR, numSamples, lookaheadDelaySamples, 1.00f);
        sharedMem->tomsRing.readBlock(outL, destR, numSamples, lookaheadDelaySamples, 0.90f);
        sharedMem->hatRing.readBlock(outL, destR, numSamples, lookaheadDelaySamples, 0.35f);
        sharedMem->overRing.readBlock(outL, destR, numSamples, lookaheadDelaySamples, 0.35f);

        float maxL = 0.0f, maxR = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            maxL = std::max(maxL, std::abs(outL[i]));
            maxR = std::max(maxR, std::abs(destR[i]));
        }
        sharedMem->latestPeakL.store(maxL, std::memory_order_relaxed);
        sharedMem->latestPeakR.store(maxR, std::memory_order_relaxed);
    }

    void setRoomGeneratorListening(bool isListening) noexcept
    {
        if (sharedMem != nullptr)
            sharedMem->isRoomGeneratorListening.store(isListening, std::memory_order_relaxed);
    }

    bool isBusActive() const noexcept
    {
        if (sharedMem == nullptr)
            return false;

        const int64_t nowMs = juce::Time::currentTimeMillis();
        const int64_t lastPush = sharedMem->lastPushTimestampMs.load(std::memory_order_relaxed);
        return (nowMs - lastPush < 500);
    }

    float getLatestPeak() const noexcept
    {
        if (sharedMem == nullptr)
            return 0.0f;
        return std::max(sharedMem->latestPeakL.load(std::memory_order_relaxed),
                        sharedMem->latestPeakR.load(std::memory_order_relaxed));
    }

    uint32_t getLoopEpoch() const noexcept
    {
        return 1;
    }

private:
    InterPluginDrumBus()
    {
        initSharedMemory();
    }

    ~InterPluginDrumBus()
    {
        cleanupSharedMemory();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_DrumBus_V3_", "db3", sizeof(SharedDrumBusMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedDrumBusMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedDrumBusMemory::MagicHeader)
            {
                std::memset(sharedMem, 0, sizeof(SharedDrumBusMemory));
                sharedMem->magic = SharedDrumBusMemory::MagicHeader;
            }
            return;
        }
        localFallback = std::make_unique<SharedDrumBusMemory>();
        sharedMem = localFallback.get();
        std::memset(sharedMem, 0, sizeof(SharedDrumBusMemory));
        sharedMem->magic = SharedDrumBusMemory::MagicHeader;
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
    SharedDrumBusMemory* sharedMem { nullptr };
    std::unique_ptr<SharedDrumBusMemory> localFallback;

    JUCE_DECLARE_NON_COPYABLE(InterPluginDrumBus)
};

} // namespace AsanovSound
