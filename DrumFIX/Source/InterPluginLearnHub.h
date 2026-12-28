#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <string>
#include <algorithm>
#include <cmath>

#include "RockFixPlatformSHM.h"

namespace AsanovSound
{

enum class LearnState : int
{
    Idle = 0,
    WaitingForPlayback = 1,
    Listening = 2,
    Calibrated = 3
};

struct SharedLearnMemory
{
    static constexpr uint32_t MagicHeader = 0x4C45524E; // 'LERN'

    uint32_t magic { MagicHeader };
    std::atomic<int> state { 0 };               // LearnState enum
    std::atomic<uint32_t> sessionEpoch { 0 };   // Incremented on each new calibration trigger
    std::atomic<int64_t> listeningStartMs { 0 };
    std::atomic<int64_t> accumulatedListenMs { 0 };
    std::atomic<int64_t> lastPlaybackTickMs { 0 };
    std::atomic<int64_t> calibratedStartMs { 0 };
    std::atomic<float> secondsRemaining { 5.0f };
    std::atomic<bool> isDawPlaying { false };

    // Global Kit Preset Broadcast
    // 0 = CUSTOM (USER), 1 = SOFT, 2 = MEDIUM, 3 = AGGRESSIVE, >= 100 = USER PRESET
    std::atomic<int> globalPresetIndex { 0 }; // Default: 0 = Clean / Neutral
    std::atomic<uint32_t> presetEpoch { 1 };
    std::atomic<int64_t> lastPresetChangeMs { 0 };
    std::atomic<bool> isExplicitPresetSelection { false };
    char activePresetName[64] { 0 };

    // Toms Multi-Tracking Group Scaler
    std::atomic<int> activeTomsCount { 0 };

    // Language setting: 0 = Russian, 1 = English
    std::atomic<int> language { 0 };
};

/**
 * InterPluginLearnHub: Lock-free Process-Wide Auto-Calibration State Machine
 * Shared across all instances of DrumFIX within the DAW process.
 */
class InterPluginLearnHub
{
public:
    static InterPluginLearnHub& getInstance()
    {
        static InterPluginLearnHub instance;
        return instance;
    }

    LearnState getState() const noexcept
    {
        if (sharedMem == nullptr)
            return LearnState::Idle;
        return static_cast<LearnState>(sharedMem->state.load(std::memory_order_relaxed));
    }

    uint32_t getSessionEpoch() const noexcept
    {
        if (sharedMem == nullptr)
            return 0;
        return sharedMem->sessionEpoch.load(std::memory_order_relaxed);
    }

    float getSecondsRemaining() const noexcept
    {
        if (sharedMem == nullptr)
            return 5.0f;
        return sharedMem->secondsRemaining.load(std::memory_order_relaxed);
    }

    bool isPlaybackActive() const noexcept
    {
        if (sharedMem == nullptr)
            return false;
        return sharedMem->isDawPlaying.load(std::memory_order_relaxed);
    }

    int getPresetIndex() const noexcept
    {
        if (sharedMem == nullptr) return 2;
        return sharedMem->globalPresetIndex.load(std::memory_order_relaxed);
    }

    uint32_t getPresetEpoch() const noexcept
    {
        if (sharedMem == nullptr) return 0;
        return sharedMem->presetEpoch.load(std::memory_order_relaxed);
    }

    bool isExplicitSelection() const noexcept
    {
        if (sharedMem == nullptr) return false;
        return sharedMem->isExplicitPresetSelection.load(std::memory_order_relaxed);
    }

    juce::String getActivePresetName() const
    {
        if (sharedMem == nullptr) return {};
        return juce::String::fromUTF8(sharedMem->activePresetName);
    }

    int getLanguage() const noexcept
    {
        if (sharedMem == nullptr) return 0;
        return sharedMem->language.load(std::memory_order_relaxed);
    }

    void setLanguage(int lang) noexcept
    {
        if (sharedMem != nullptr)
            sharedMem->language.store(lang, std::memory_order_relaxed);
    }

    void broadcastPreset(int presetIndex, bool isExplicit = true) noexcept
    {
        if (sharedMem == nullptr) return;
        sharedMem->isExplicitPresetSelection.store(isExplicit, std::memory_order_release);
        sharedMem->globalPresetIndex.store(presetIndex, std::memory_order_release);
        sharedMem->activePresetName[0] = '\0';
        sharedMem->presetEpoch.fetch_add(1, std::memory_order_release);
        sharedMem->lastPresetChangeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);
    }

    void broadcastUserPreset(const juce::String& presetName) noexcept
    {
        if (sharedMem == nullptr) return;
        sharedMem->isExplicitPresetSelection.store(true, std::memory_order_release);
        sharedMem->globalPresetIndex.store(100, std::memory_order_release);
        std::memset(sharedMem->activePresetName, 0, sizeof(sharedMem->activePresetName));
        presetName.copyToUTF8(sharedMem->activePresetName, sizeof(sharedMem->activePresetName) - 1);
        sharedMem->presetEpoch.fetch_add(1, std::memory_order_release);
        sharedMem->lastPresetChangeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);
    }

    void notifyUserTweak() noexcept
    {
        if (sharedMem == nullptr) return;
        if (sharedMem->globalPresetIndex.load(std::memory_order_relaxed) != 0)
        {
            sharedMem->isExplicitPresetSelection.store(false, std::memory_order_release);
            sharedMem->globalPresetIndex.store(0, std::memory_order_release);
            sharedMem->activePresetName[0] = '\0';
            sharedMem->presetEpoch.fetch_add(1, std::memory_order_release);
            sharedMem->lastPresetChangeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);
        }
    }

    // Toms Multi-Tracking Group Balancer API
    int getActiveTomsCount() const noexcept
    {
        if (sharedMem == nullptr) return 0;
        return std::max(0, sharedMem->activeTomsCount.load(std::memory_order_relaxed));
    }

    void registerTomInstance() noexcept
    {
        if (sharedMem == nullptr) return;
        sharedMem->activeTomsCount.fetch_add(1, std::memory_order_relaxed);
    }

    void unregisterTomInstance() noexcept
    {
        if (sharedMem == nullptr) return;
        int prev = sharedMem->activeTomsCount.fetch_sub(1, std::memory_order_relaxed);
        if (prev <= 1)
            sharedMem->activeTomsCount.store(0, std::memory_order_relaxed);
    }

    // Called on GUI [ LEARN ] button click in any instance
    void startLearnTrigger() noexcept
    {
        if (sharedMem == nullptr)
            return;

        auto curr = getState();
        if (curr == LearnState::Idle || curr == LearnState::Calibrated)
        {
            // Start fresh learning session
            sharedMem->sessionEpoch.fetch_add(1, std::memory_order_relaxed);
            sharedMem->accumulatedListenMs.store(0, std::memory_order_relaxed);
            sharedMem->secondsRemaining.store(5.0f, std::memory_order_relaxed);
            sharedMem->lastPlaybackTickMs.store(0, std::memory_order_relaxed);

            const int64_t nowMs = juce::Time::currentTimeMillis();
            if (sharedMem->isDawPlaying.load(std::memory_order_relaxed))
            {
                sharedMem->listeningStartMs.store(nowMs, std::memory_order_relaxed);
                sharedMem->state.store((int)LearnState::Listening, std::memory_order_release);
            }
            else
            {
                sharedMem->state.store((int)LearnState::WaitingForPlayback, std::memory_order_release);
            }
        }
        else
        {
            // Clicked while already active -> Cancel / reset back to Idle
            sharedMem->state.store((int)LearnState::Idle, std::memory_order_release);
            sharedMem->secondsRemaining.store(5.0f, std::memory_order_relaxed);
            sharedMem->accumulatedListenMs.store(0, std::memory_order_relaxed);
            sharedMem->lastPlaybackTickMs.store(0, std::memory_order_relaxed);
        }
    }

    // Audio thread heartbeat & time accumulator
    void reportPlayback(bool isPlaying) noexcept
    {
        if (sharedMem == nullptr)
            return;

        sharedMem->isDawPlaying.store(isPlaying, std::memory_order_relaxed);
        int currentState = sharedMem->state.load(std::memory_order_acquire);

        const int64_t nowMs = juce::Time::currentTimeMillis();

        if (currentState == (int)LearnState::WaitingForPlayback)
        {
            if (isPlaying)
            {
                sharedMem->listeningStartMs.store(nowMs, std::memory_order_relaxed);
                sharedMem->lastPlaybackTickMs.store(nowMs, std::memory_order_relaxed);
                sharedMem->state.store((int)LearnState::Listening, std::memory_order_release);
            }
        }
        else if (currentState == (int)LearnState::Listening)
        {
            if (isPlaying)
            {
                int64_t lastTick = sharedMem->lastPlaybackTickMs.exchange(nowMs, std::memory_order_relaxed);
                if (lastTick > 0 && nowMs > lastTick && (nowMs - lastTick) < 500)
                {
                    int64_t delta = nowMs - lastTick;
                    int64_t acc = sharedMem->accumulatedListenMs.fetch_add(delta, std::memory_order_relaxed) + delta;
                    float secRem = std::max(0.0f, (5000.0f - (float)acc) / 1000.0f);
                    sharedMem->secondsRemaining.store(secRem, std::memory_order_relaxed);

                    if (secRem <= 0.0f)
                    {
                        int expected = (int)LearnState::Listening;
                        if (sharedMem->state.compare_exchange_strong(expected, (int)LearnState::Calibrated,
                                                                     std::memory_order_acq_rel,
                                                                     std::memory_order_relaxed))
                        {
                            sharedMem->calibratedStartMs.store(nowMs, std::memory_order_release);
                        }
                    }
                }
            }
            else
            {
                // Playback paused during listening: reset tick so paused interval is not accumulated
                sharedMem->lastPlaybackTickMs.store(0, std::memory_order_relaxed);
            }
        }
    }

    // Called from UI timer: after 3 seconds in Calibrated, revert to Idle
    void checkCalibratedTimeout() noexcept
    {
        if (sharedMem == nullptr)
            return;

        if (sharedMem->state.load(std::memory_order_acquire) == (int)LearnState::Calibrated)
        {
            const int64_t nowMs = juce::Time::currentTimeMillis();
            const int64_t calibStart = sharedMem->calibratedStartMs.load(std::memory_order_relaxed);
            if (nowMs - calibStart >= 3000)
            {
                int expected = (int)LearnState::Calibrated;
                sharedMem->state.compare_exchange_strong(expected, (int)LearnState::Idle,
                                                         std::memory_order_acq_rel,
                                                         std::memory_order_relaxed);
            }
        }
    }

private:
    InterPluginLearnHub()
    {
        initSharedMemory();
    }

    ~InterPluginLearnHub()
    {
        cleanupSharedMemory();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_DrumLearn_", "dl1", sizeof(SharedLearnMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedLearnMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedLearnMemory::MagicHeader)
            {
                std::memset(sharedMem, 0, sizeof(SharedLearnMemory));
                sharedMem->magic = SharedLearnMemory::MagicHeader;
                sharedMem->secondsRemaining.store(5.0f);
                sharedMem->globalPresetIndex.store(0);
                sharedMem->presetEpoch.store(1);
            }
            return;
        }
        localFallback = std::make_unique<SharedLearnMemory>();
        sharedMem = localFallback.get();
        sharedMem->secondsRemaining.store(5.0f);
        sharedMem->globalPresetIndex.store(0);
        sharedMem->presetEpoch.store(1);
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
    SharedLearnMemory* sharedMem { nullptr };
    std::unique_ptr<SharedLearnMemory> localFallback;

    JUCE_DECLARE_NON_COPYABLE(InterPluginLearnHub)
};

} // namespace AsanovSound
