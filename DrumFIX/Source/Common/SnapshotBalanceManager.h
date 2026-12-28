#pragma once
#include <juce_core/juce_core.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Common/InstanceRegistry.h"
#include <atomic>
#include <vector>
#include <map>
#include <algorithm>
#include <cmath>

namespace AsanovSound
{

enum class SnapshotBalanceState : int
{
    Idle = 0,
    WaitingForPlayback = 1,
    Measuring = 2,
    Balanced = 3
};

/**
 * HitDetector: Real-time safe, non-allocating transient hit peak accumulator.
 */
struct HitDetector
{
    static constexpr int maxHits = 128;
    float hitsDb[maxHits] {};
    std::atomic<int> hitCount { 0 };
    float currentHitPeak = 0.0f;
    int samplesSinceLastHit = 999999;

    void reset() noexcept
    {
        hitCount.store(0, std::memory_order_relaxed);
        currentHitPeak = 0.0f;
        samplesSinceLastHit = 999999;
    }

    void processBlock(const float* l, const float* r, int numSamples, double sampleRate) noexcept
    {
        if (numSamples <= 0 || l == nullptr) return;
        const int minHoldoffSamples = (int)(sampleRate * 0.045); // 45 ms holdoff between hits

        for (int i = 0; i < numSamples; ++i)
        {
            float s = std::abs(l[i]);
            if (r != nullptr) s = std::max(s, std::abs(r[i]));

            samplesSinceLastHit++;

            if (s > currentHitPeak)
            {
                currentHitPeak = s;
            }

            // Peak confirmation: signal drops below 65% of peak and holdoff passed
            if (samplesSinceLastHit >= minHoldoffSamples && currentHitPeak > 0.003f /* -50 dBFS */)
            {
                if (s < currentHitPeak * 0.65f)
                {
                    int count = hitCount.load(std::memory_order_relaxed);
                    if (count < maxHits)
                    {
                        float db = 20.0f * std::log10(std::max(0.00001f, currentHitPeak));
                        hitsDb[count] = db;
                        hitCount.store(count + 1, std::memory_order_relaxed);
                    }
                    currentHitPeak = 0.0f;
                    samplesSinceLastHit = 0;
                }
            }
        }
    }

    float getPercentilePeakDb(float percentile = 0.95f) const noexcept
    {
        int count = hitCount.load(std::memory_order_relaxed);
        if (count <= 0) return -100.0f;
        std::vector<float> sorted(hitsDb, hitsDb + count);
        std::sort(sorted.begin(), sorted.end());
        int idx = std::clamp((int)std::floor(percentile * (float)(count - 1)), 0, count - 1);
        return sorted[(size_t)idx];
    }
};

/**
 * SnapshotBalanceManager: Static One-Shot Snapshot Balancer for Drum Bus
 */
class SnapshotBalanceManager
{
public:
    static SnapshotBalanceManager& getInstance()
    {
        static SnapshotBalanceManager instance;
        return instance;
    }

    SnapshotBalanceState getState() const noexcept
    {
        return static_cast<SnapshotBalanceState>(state.load(std::memory_order_relaxed));
    }

    bool isMeasuring() const noexcept
    {
        return getState() == SnapshotBalanceState::Measuring;
    }

    float getSecondsRemaining() const noexcept
    {
        return secondsRemaining.load(std::memory_order_relaxed);
    }

    void toggleSession()
    {
        auto curr = getState();
        if (curr == SnapshotBalanceState::Measuring || curr == SnapshotBalanceState::WaitingForPlayback)
        {
            // Cancel session
            state.store((int)SnapshotBalanceState::Idle, std::memory_order_release);
        }
        else
        {
            startSession();
        }
    }

    void startSession();

    void advanceAudioBlock(int numSamples, double sampleRate, bool isPlaying) noexcept
    {
        auto currState = getState();
        if (currState == SnapshotBalanceState::WaitingForPlayback)
        {
            if (isPlaying)
            {
                state.store((int)SnapshotBalanceState::Measuring, std::memory_order_release);
                accumulatedSamples.store(0, std::memory_order_relaxed);
            }
        }
        else if (currState == SnapshotBalanceState::Measuring)
        {
            if (isPlaying)
            {
                int64_t acc = accumulatedSamples.fetch_add(numSamples, std::memory_order_relaxed) + numSamples;
                double totalSec = (double)acc / std::max(1.0, sampleRate);
                float rem = std::max(0.0f, 5.0f - (float)totalSec);
                secondsRemaining.store(rem, std::memory_order_relaxed);

                if (totalSec >= 5.0)
                {
                    // 5-second measurement completed!
                    state.store((int)SnapshotBalanceState::Balanced, std::memory_order_release);
                    finishTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);

                    pendingApplyCorrections.store(true, std::memory_order_release);
                }
            }
        }
    }

    void checkTimerTick() noexcept
    {
        if (pendingApplyCorrections.exchange(false, std::memory_order_acq_rel))
        {
            applyBalanceCorrections();
        }

        if (getState() == SnapshotBalanceState::Balanced)
        {
            int64_t now = juce::Time::currentTimeMillis();
            if (now - finishTimeMs.load(std::memory_order_relaxed) >= 3000)
            {
                state.store((int)SnapshotBalanceState::Idle, std::memory_order_release);
            }
        }
    }

    void applyBalanceCorrections();

private:
    SnapshotBalanceManager() = default;

    std::atomic<bool> pendingApplyCorrections { false };
    std::atomic<int> state { (int)SnapshotBalanceState::Idle };
    std::atomic<int64_t> accumulatedSamples { 0 };
    std::atomic<float> secondsRemaining { 5.0f };
    std::atomic<int64_t> finishTimeMs { 0 };

    JUCE_DECLARE_NON_COPYABLE(SnapshotBalanceManager)
};

} // namespace AsanovSound
