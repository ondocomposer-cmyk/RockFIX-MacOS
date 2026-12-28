#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <array>

namespace OverFix
{

/**
 * OverheadsSyncBus: Lock-free Process-Wide Synchronization Hub for Overheads instances.
 * Synchronizes COMP (Attack, Pump/Body), SAT (Sparkle), and LIMIT (Mode, File) across all DrumFIX instances
 * operating in OVERHEADS mode (regardless of selected cymbal mode: ALL CYMBALS, CRASH L/R, RIDE, CHINA).
 */
class OverheadsSyncBus
{
public:
    static OverheadsSyncBus& getInstance()
    {
        static OverheadsSyncBus instance;
        return instance;
    }

    struct ParamSyncMessage
    {
        uint64_t senderId { 0 };
        juce::String paramId;
        float value { 0.0f };
        juce::String textData;
        uint64_t sequenceNumber { 0 };
    };

    void broadcastChange(uint64_t senderId, const juce::String& paramId, float value, const juce::String& textData = {})
    {
        if (paramId == "comp_style")
        {
            sharedCompStyle.store(juce::jlimit(0, 2, (int)std::round(value)), std::memory_order_release);
        }

        const juce::ScopedLock sl(lock);
        currentSeq++;
        size_t idx = currentSeq % ringBuffer.size();
        ringBuffer[idx] = { senderId, paramId, value, textData, currentSeq };
        hasNewMessage.store(true, std::memory_order_release);
    }

    bool checkUpdate(uint64_t myId, uint64_t& myLastSeq, juce::String& outParamId, float& outValue, juce::String& outTextData)
    {
        if (!hasNewMessage.load(std::memory_order_acquire))
            return false;

        const juce::ScopedLock sl(lock);
        if (currentSeq > myLastSeq)
        {
            // Find the next message after myLastSeq
            for (uint64_t seq = myLastSeq + 1; seq <= currentSeq; ++seq)
            {
                size_t idx = seq % ringBuffer.size();
                if (ringBuffer[idx].sequenceNumber == seq)
                {
                    myLastSeq = seq;
                    if (ringBuffer[idx].senderId != myId)
                    {
                        outParamId = ringBuffer[idx].paramId;
                        outValue = ringBuffer[idx].value;
                        outTextData = ringBuffer[idx].textData;
                        return true;
                    }
                }
            }
            myLastSeq = currentSeq;
        }
        return false;
    }

    void setSharedCompStyle(int styleIdx) noexcept
    {
        sharedCompStyle.store(juce::jlimit(0, 2, styleIdx), std::memory_order_release);
    }

    int getSharedCompStyle() const noexcept
    {
        return sharedCompStyle.load(std::memory_order_acquire);
    }

private:
    OverheadsSyncBus() = default;
    ~OverheadsSyncBus() = default;

    juce::CriticalSection lock;
    std::array<ParamSyncMessage, 64> ringBuffer {};
    uint64_t currentSeq { 0 };
    std::atomic<bool> hasNewMessage { false };
    std::atomic<int> sharedCompStyle { 1 }; // Default: 1 (Pump / ПАМП)

    JUCE_DECLARE_NON_COPYABLE(OverheadsSyncBus)
};

} // namespace OverFix
