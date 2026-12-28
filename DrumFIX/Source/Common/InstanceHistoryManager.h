#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <deque>
#include <functional>

namespace AsanovSound
{

/**
 * Per-instance bounded Undo/Redo history manager (max 3 undo steps, max 3 redo steps).
 * Owned by each AudioProcessor instance so history survives editor close/reopen
 * and remains completely isolated per track/plugin instance.
 * All state capture/restore operations execute on the JUCE Message Thread.
 */
class InstanceHistoryManager : private juce::Timer
{
public:
    static constexpr size_t MaxSteps = 3;
    static constexpr int64_t CoalesceDelayMs = 360;

    InstanceHistoryManager() = default;

    ~InstanceHistoryManager() override
    {
        stopTimer();
    }

    void bind(std::function<void(juce::MemoryBlock&)> captureFn,
              std::function<void(const void*, int)> restoreFn)
    {
        captureStateFn = std::move(captureFn);
        restoreStateFn = std::move(restoreFn);
        resetBaseline();
        startTimer(50);
    }

    void unbind()
    {
        stopTimer();
        captureStateFn = nullptr;
        restoreStateFn = nullptr;
    }

    // Lock-free and real-time safe: may be called from any thread on parameter change.
    void markDirty() noexcept
    {
        if (isRestoring.load(std::memory_order_acquire))
            return;

        const int64_t now = juce::Time::currentTimeMillis();
        if (now < suppressedUntilMs.load(std::memory_order_acquire))
            return;

        lastDirtyMs.store(now, std::memory_order_release);
        dirty.store(true, std::memory_order_release);
    }

    void resetBaseline()
    {
        if (!captureStateFn)
            return;

        dirty.store(false, std::memory_order_release);
        suppressedUntilMs.store(juce::Time::currentTimeMillis() + 120, std::memory_order_release);
        undoStack.clear();
        redoStack.clear();

        juce::MemoryBlock mb;
        captureStateFn(mb);
        if (mb.getSize() > 0)
        {
            currentBaseline = std::move(mb);
            hasBaseline = true;
        }
        stateRevision.fetch_add(1, std::memory_order_relaxed);
    }

    void flushPendingChange()
    {
        if (!dirty.load(std::memory_order_acquire) || !captureStateFn)
            return;

        dirty.store(false, std::memory_order_release);
        commitCurrentStateIfChanged();
    }

    bool canUndo() const noexcept
    {
        return !undoStack.empty() || dirty.load(std::memory_order_acquire);
    }

    bool canRedo() const noexcept
    {
        return !redoStack.empty();
    }

    int getUndoCount() const noexcept
    {
        size_t count = undoStack.size();
        if (dirty.load(std::memory_order_acquire) && count < MaxSteps)
            ++count;
        return static_cast<int>(count);
    }

    int getRedoCount() const noexcept
    {
        return static_cast<int>(redoStack.size());
    }

    uint32_t getRevision() const noexcept
    {
        return stateRevision.load(std::memory_order_relaxed);
    }

    bool isCurrentlyRestoring() const noexcept
    {
        return isRestoring.load(std::memory_order_acquire);
    }

    bool undo()
    {
        if (!captureStateFn || !restoreStateFn)
            return false;

        flushPendingChange();

        if (undoStack.empty())
            return false;

        if (hasBaseline && currentBaseline.getSize() > 0)
        {
            redoStack.push_back(currentBaseline);
            while (redoStack.size() > MaxSteps)
                redoStack.pop_front();
        }

        juce::MemoryBlock target = undoStack.back();
        undoStack.pop_back();

        applySnapshot(target);
        return true;
    }

    bool redo()
    {
        if (!captureStateFn || !restoreStateFn)
            return false;

        if (redoStack.empty())
            return false;

        if (hasBaseline && currentBaseline.getSize() > 0)
        {
            undoStack.push_back(currentBaseline);
            while (undoStack.size() > MaxSteps)
                undoStack.pop_front();
        }

        juce::MemoryBlock target = redoStack.back();
        redoStack.pop_back();

        applySnapshot(target);
        return true;
    }

private:
    void timerCallback() override
    {
        if (!dirty.load(std::memory_order_acquire))
            return;

        const int64_t now = juce::Time::currentTimeMillis();
        const int64_t last = lastDirtyMs.load(std::memory_order_acquire);
        if (now - last < CoalesceDelayMs)
            return;

        dirty.store(false, std::memory_order_release);
        commitCurrentStateIfChanged();
    }

    void commitCurrentStateIfChanged()
    {
        if (!captureStateFn)
            return;

        juce::MemoryBlock latest;
        captureStateFn(latest);
        if (latest.getSize() == 0)
            return;

        if (!hasBaseline)
        {
            currentBaseline = std::move(latest);
            hasBaseline = true;
            return;
        }

        if (latest == currentBaseline)
            return;

        undoStack.push_back(currentBaseline);
        while (undoStack.size() > MaxSteps)
            undoStack.pop_front();

        redoStack.clear();
        currentBaseline = std::move(latest);
        stateRevision.fetch_add(1, std::memory_order_relaxed);
    }

    void applySnapshot(const juce::MemoryBlock& target)
    {
        isRestoring.store(true, std::memory_order_release);
        dirty.store(false, std::memory_order_release);

        restoreStateFn(target.getData(), static_cast<int>(target.getSize()));

        juce::MemoryBlock normalized;
        captureStateFn(normalized);
        currentBaseline = normalized.getSize() > 0 ? std::move(normalized) : target;
        hasBaseline = true;

        dirty.store(false, std::memory_order_release);
        suppressedUntilMs.store(juce::Time::currentTimeMillis() + 120, std::memory_order_release);
        isRestoring.store(false, std::memory_order_release);
        stateRevision.fetch_add(1, std::memory_order_relaxed);
    }

    std::function<void(juce::MemoryBlock&)> captureStateFn;
    std::function<void(const void*, int)> restoreStateFn;

    std::deque<juce::MemoryBlock> undoStack;
    std::deque<juce::MemoryBlock> redoStack;
    juce::MemoryBlock currentBaseline;
    bool hasBaseline = false;

    std::atomic<bool> dirty { false };
    std::atomic<int64_t> lastDirtyMs { 0 };
    std::atomic<int64_t> suppressedUntilMs { 0 };
    std::atomic<bool> isRestoring { false };
    std::atomic<uint32_t> stateRevision { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InstanceHistoryManager)
};

} // namespace AsanovSound
