#include "SnapshotBalanceManager.h"
#include "PluginProcessor.h"
#include "SubPlugins/KickFixer/PluginProcessor.h"
#include "SubPlugins/SnareFix/PluginProcessor.h"
#include "SubPlugins/TomFix/PluginProcessor.h"
#include "SubPlugins/HatFix/PluginProcessor.h"
#include "SubPlugins/OverFix/PluginProcessor.h"
#include "SubPlugins/RoomFix/PluginProcessor.h"
#include "SubPlugins/DrumBusFix/PluginProcessor.h"

namespace AsanovSound
{

static float getSlotOutputGainDb(juce::AudioProcessor* subProc, int slot)
{
    if (subProc == nullptr) return 0.0f;
    if (slot == 4) // OverFix (-60 to +6 dB)
    {
        if (auto* over = dynamic_cast<OverFix::OverFixAudioProcessor*>(subProc))
            if (auto* p = over->getAPVTS().getRawParameterValue("outputGain"))
                return p->load();
    }
    else if (slot == 5) // RoomFix (-60 to +6 dB)
    {
        if (auto* room = dynamic_cast<RoomFix::RoomFixAudioProcessor*>(subProc))
            if (auto* p = room->getAPVTS().getRawParameterValue("level"))
                return p->load();
    }
    else
    {
        juce::AudioProcessorValueTreeState* pAp = nullptr;
        if (slot == 0) pAp = &(dynamic_cast<KickFixer::KickFixerAudioProcessor*>(subProc)->getAPVTS());
        else if (slot == 1) pAp = &(dynamic_cast<SnareFix::SnareFixAudioProcessor*>(subProc)->getAPVTS());
        else if (slot == 2) pAp = &(dynamic_cast<TomFix::TomFixAudioProcessor*>(subProc)->getAPVTS());
        else if (slot == 3) pAp = &(dynamic_cast<HatFix::HatFixAudioProcessor*>(subProc)->getAPVTS());
        else if (slot == 6) pAp = &(dynamic_cast<DrumBusFix::DrumBusFixAudioProcessor*>(subProc)->getAPVTS());

        if (pAp != nullptr && pAp->getRawParameterValue("output_gain") != nullptr)
        {
            float pct = pAp->getRawParameterValue("output_gain")->load();
            return (pct < 75.0f) ? (-60.0f * (1.0f - pct / 75.0f)) : (+12.0f * (pct - 75.0f) / 25.0f);
        }
    }
    return 0.0f;
}

static void setSlotOutputGainDb(juce::AudioProcessor* subProc, int slot, float newDb)
{
    if (subProc == nullptr) return;
    if (slot == 4) // OverFix
    {
        if (auto* over = dynamic_cast<OverFix::OverFixAudioProcessor*>(subProc))
        {
            if (auto* param = over->getAPVTS().getParameter("outputGain"))
            {
                float clamped = std::clamp(newDb, -60.0f, +6.0f);
                param->setValueNotifyingHost(param->convertTo0to1(clamped));
            }
        }
    }
    else if (slot == 5) // RoomFix
    {
        if (auto* room = dynamic_cast<RoomFix::RoomFixAudioProcessor*>(subProc))
        {
            if (auto* param = room->getAPVTS().getParameter("level"))
            {
                float clamped = std::clamp(newDb, -60.0f, +6.0f);
                param->setValueNotifyingHost(param->convertTo0to1(clamped));
            }
        }
    }
    else
    {
        juce::AudioProcessorValueTreeState* pAp = nullptr;
        if (slot == 0) pAp = &(dynamic_cast<KickFixer::KickFixerAudioProcessor*>(subProc)->getAPVTS());
        else if (slot == 1) pAp = &(dynamic_cast<SnareFix::SnareFixAudioProcessor*>(subProc)->getAPVTS());
        else if (slot == 2) pAp = &(dynamic_cast<TomFix::TomFixAudioProcessor*>(subProc)->getAPVTS());
        else if (slot == 3) pAp = &(dynamic_cast<HatFix::HatFixAudioProcessor*>(subProc)->getAPVTS());
        else if (slot == 6) pAp = &(dynamic_cast<DrumBusFix::DrumBusFixAudioProcessor*>(subProc)->getAPVTS());

        if (pAp != nullptr)
        {
            if (auto* param = pAp->getParameter("output_gain"))
            {
                float clampedDb = std::clamp(newDb, -60.0f, +12.0f);
                float pct = (clampedDb <= 0.0f)
                    ? std::clamp(75.0f * (1.0f + clampedDb / 60.0f), 0.0f, 75.0f)
                    : std::clamp(75.0f + 25.0f * (clampedDb / 12.0f), 75.0f, 100.0f);
                param->setValueNotifyingHost(param->convertTo0to1(pct));
            }
        }
    }
}

void SnapshotBalanceManager::startSession()
{
    auto instances = DrumFixContainer::InstanceRegistry::getInstance().getAllInstances();
    for (auto* proc : instances)
    {
        if (proc != nullptr)
            proc->resetHitDetector();
    }

    accumulatedSamples.store(0, std::memory_order_relaxed);
    secondsRemaining.store(5.0f, std::memory_order_relaxed);
    state.store((int)SnapshotBalanceState::WaitingForPlayback, std::memory_order_release);
}

void SnapshotBalanceManager::applyBalanceCorrections()
{
    auto instances = DrumFixContainer::InstanceRegistry::getInstance().getAllInstances();

    float peakKick = -100.0f;
    float peakSnare = -100.0f;
    std::vector<float> tomHits;
    float peakHat = -100.0f;
    float peakOh = -100.0f;
    float peakRoom = -100.0f;

    for (auto* proc : instances)
    {
        if (proc == nullptr) continue;
        int slot = proc->getActiveSlot();
        auto& hd = proc->getHitDetector();

        if (slot == 0) // KICK
        {
            float p = hd.getPercentilePeakDb(0.95f);
            if (p > -55.0f) peakKick = std::max(peakKick, p);
        }
        else if (slot == 1) // SNARE
        {
            float p = hd.getPercentilePeakDb(0.95f);
            if (p > -55.0f) peakSnare = std::max(peakSnare, p);
        }
        else if (slot == 2) // TOMS
        {
            int c = hd.hitCount.load(std::memory_order_relaxed);
            for (int i = 0; i < c; ++i)
                tomHits.push_back(hd.hitsDb[i]);
        }
        else if (slot == 3) // HI-HAT
        {
            float p = hd.getPercentilePeakDb(0.95f);
            if (p > -55.0f) peakHat = std::max(peakHat, p);
        }
        else if (slot == 4) // OVERHEADS
        {
            float p = hd.getPercentilePeakDb(0.95f);
            if (p > -55.0f) peakOh = std::max(peakOh, p);
        }
        else if (slot == 5) // ROOM
        {
            float p = hd.getPercentilePeakDb(0.70f);
            if (p > -55.0f) peakRoom = std::max(peakRoom, p);
        }
    }

    // Toms composite 95th percentile
    float peakToms = -100.0f;
    if (!tomHits.empty())
    {
        std::sort(tomHits.begin(), tomHits.end());
        int idx = std::clamp((int)std::floor(0.95f * (float)(tomHits.size() - 1)), 0, (int)tomHits.size() - 1);
        if (tomHits[(size_t)idx] > -55.0f)
            peakToms = tomHits[(size_t)idx];
    }

    bool hasKickAnchor = (peakKick > -55.0f);
    bool hasSnareAnchor = (peakSnare > -55.0f);

    if (!hasKickAnchor && !hasSnareAnchor)
        return;

    std::map<int, float> deltaOutDb;

    if (hasKickAnchor)
    {
        deltaOutDb[0] = 0.0f; // Kick is reference anchor

        if (hasSnareAnchor)
        {
            float targetSnare = peakKick - 0.5f;
            deltaOutDb[1] = std::clamp(targetSnare - peakSnare, -10.0f, +10.0f);
        }
        if (peakToms > -55.0f)
        {
            float targetToms = peakKick - 2.5f;
            deltaOutDb[2] = std::clamp(targetToms - peakToms, -10.0f, +10.0f);
        }
        if (peakOh > -55.0f)
        {
            float targetOh = hasSnareAnchor ? (peakSnare - 6.0f) : (peakKick - 6.5f);
            deltaOutDb[4] = std::clamp(targetOh - peakOh, -10.0f, +10.0f);
        }
        if (peakHat > -55.0f)
        {
            float targetHat = hasSnareAnchor ? (peakSnare - 8.5f) : (peakKick - 9.0f);
            deltaOutDb[3] = std::clamp(targetHat - peakHat, -10.0f, +10.0f);
        }
        if (peakRoom > -55.0f)
        {
            float targetRoom = peakKick - 7.0f;
            deltaOutDb[5] = std::clamp(targetRoom - peakRoom, -10.0f, +10.0f);
        }
    }
    else // Snare is fallback anchor
    {
        deltaOutDb[1] = 0.0f; // Snare is reference anchor
        if (peakToms > -55.0f)
            deltaOutDb[2] = std::clamp((peakSnare - 2.0f) - peakToms, -10.0f, +10.0f);
        if (peakOh > -55.0f)
            deltaOutDb[4] = std::clamp((peakSnare - 6.0f) - peakOh, -10.0f, +10.0f);
        if (peakHat > -55.0f)
            deltaOutDb[3] = std::clamp((peakSnare - 8.5f) - peakHat, -10.0f, +10.0f);
        if (peakRoom > -55.0f)
            deltaOutDb[5] = std::clamp((peakSnare - 6.5f) - peakRoom, -10.0f, +10.0f);
    }

    // Apply calculated delta gains to all registered instances
    for (auto* proc : instances)
    {
        if (proc == nullptr) continue;
        int slot = proc->getActiveSlot();
        auto it = deltaOutDb.find(slot);
        if (it != deltaOutDb.end() && std::abs(it->second) > 0.05f)
        {
            auto* subProc = proc->getActiveSubProcessor();
            float curDb = getSlotOutputGainDb(subProc, slot);
            float newDb = curDb + it->second;
            setSlotOutputGainDb(subProc, slot, newDb);
        }
    }
}

} // namespace AsanovSound
