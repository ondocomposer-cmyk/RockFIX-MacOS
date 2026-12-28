#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include <array>
#include <string>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "RockFixPlatformSHM.h"

#include "InterPluginOfflineScanner.h"

namespace AsanovSound
{

/**
 * 11 VCA Group Identifiers in order of left-to-right display in MasterFIX [ MIX ] tab:
 * 1. Kick: DrumFIX (Slot 0)
 * 2. Snare: DrumFIX (Slot 1)
 * 3. DrumsRest: DrumFIX (Slots 2..5: Toms, Hi-Hat, Overheads, Room)
 * 4. Bass: GuitarFIX (BASS)
 * 5. RhyGtr: GuitarFIX (RHY DIST)
 * 6. RhyCrunch: GuitarFIX (CLEAN / CRUNCH RHYTHM)
 * 7. LeadGtr: GuitarFIX (LEAD DIST, LEAD CLEAN / CRUNCH)
 * 8. AcGtr: GuitarFIX (AC GTR)
 * 9. LeadVoc: VocalFIX ([ AGGRESSIVE ], [ MELODIC ])
 * 10. BackVoc: VocalFIX ([ BACKING / HARMONY ])
 * 11. Others: OthersFIX (PIANO, ORGAN, STRINGS, SYNTH PAD, SYNTH LEAD)
 */
enum class VcaGroupId : int
{
    Kick = 0,
    Snare = 1,
    DrumsRest = 2,
    Bass = 3,
    RhyGtr = 4,
    RhyCrunch = 5,
    LeadGtr = 6,
    AcGtr = 7,
    LeadVoc = 8,
    BackVoc = 9,
    Others = 10,
    Count = 11,
    None = -1
};

inline const char* getVcaGroupName(VcaGroupId id) noexcept
{
    switch (id)
    {
        case VcaGroupId::Kick:      return "KICK";
        case VcaGroupId::Snare:     return "SNARE";
        case VcaGroupId::DrumsRest: return "DRUMS";
        case VcaGroupId::Bass:      return "BASS";
        case VcaGroupId::RhyGtr:    return "RHY DIST";
        case VcaGroupId::RhyCrunch: return "RHY CRUNCH";
        case VcaGroupId::LeadGtr:   return "LEAD GTR";
        case VcaGroupId::AcGtr:     return "AC GTR";
        case VcaGroupId::LeadVoc:   return "LEAD VOC";
        case VcaGroupId::BackVoc:   return "BACK VOC";
        case VcaGroupId::Others:    return "OTHERS";
        default:                    return "";
    }
}

inline const char* getVcaParamId(VcaGroupId id) noexcept
{
    switch (id)
    {
        case VcaGroupId::Kick:      return "vca_gain_kick";
        case VcaGroupId::Snare:     return "vca_gain_snare";
        case VcaGroupId::DrumsRest: return "vca_gain_drums_rest";
        case VcaGroupId::Bass:      return "vca_gain_bass";
        case VcaGroupId::RhyGtr:    return "vca_gain_rhy_gtr";
        case VcaGroupId::RhyCrunch: return "vca_gain_rhy_crunch";
        case VcaGroupId::LeadGtr:   return "vca_gain_lead_gtr";
        case VcaGroupId::AcGtr:     return "vca_gain_ac_gtr";
        case VcaGroupId::LeadVoc:   return "vca_gain_lead_voc";
        case VcaGroupId::BackVoc:   return "vca_gain_back_voc";
        case VcaGroupId::Others:    return "vca_gain_others";
        default:                    return "";
    }
}

inline float getTargetGroupRmsDb(VcaGroupId id) noexcept
{
    switch (id)
    {
        case VcaGroupId::LeadVoc:   return -16.0f;
        case VcaGroupId::Snare:     return -16.5f;
        case VcaGroupId::LeadGtr:   return -16.5f;
        case VcaGroupId::Kick:      return -17.0f;
        case VcaGroupId::Bass:      return -17.5f;
        case VcaGroupId::RhyGtr:    return -18.0f;
        case VcaGroupId::RhyCrunch: return -18.5f;
        case VcaGroupId::AcGtr:     return -19.5f;
        case VcaGroupId::DrumsRest: return -20.0f;
        case VcaGroupId::BackVoc:   return -21.0f;
        case VcaGroupId::Others:    return -21.5f;
        default:                    return -18.0f;
    }
}

struct VcaGroupSlot
{
    std::atomic<int> activeInstanceCount { 0 };       // Количество открытых плагинов этой группы
    std::atomic<float> vcaGainDb { 0.0f };            // Положение группового фейдера из MasterFIX (-24.0 ... +6.0 dB)
    std::atomic<float> groupPeakLinear { 0.0f };      // Максимальный пик среди инстансов группы для индикации
    std::atomic<int64_t> lastHeartbeatMs { 0 };       // Таймстамп активности для защиты от зависших счетчиков
    std::atomic<float> preVcaRmsPowerSum { 0.0f };    // Накопитель суммы квадратов RMS (Sum of RMS^2) за текущий интервал
    std::atomic<uint32_t> rmsContributorCount { 0 };  // Счетчик обновлений для синхронизации кадра
};

struct InstanceSlot
{
    std::atomic<uint32_t> instanceId { 0 };         // 0 = free slot
    std::atomic<int32_t> suiteType { 0 };           // PluginSuiteType (0=Drum, 1=Guitar, 2=Vocal, 3=Master, 4=Others)
    std::atomic<int32_t> subMode { 0 };             // Sub-mode / slot index
    std::atomic<bool> isUserModified { false };     // true = user manual edits present
    std::atomic<int32_t> currentPreset { 0 };       // active preset index (0..6)
    std::atomic<bool> hasMonoRoutingError { false };// true = mono output where stereo required
    std::atomic<bool> hasInputOverload { false };   // true = input peak > -0.5 dBFS
    std::atomic<bool> isSidechainLinked { false };  // true = sidechain active/linked
    std::atomic<bool> isCalibrated { false };       // true = calibrated via GLOBAL LEARN
    std::atomic<int64_t> lastHeartbeatMs { 0 };     // timestamp for timeout cleanup
    char trackName[64] {};
};

struct SessionHealthSummary
{
    int totalInstances { 0 };
    int drumCount { 0 };
    int bassCount { 0 };
    int guitarCount { 0 };
    int vocalCount { 0 };
    int othersCount { 0 };

    bool hasKick { false };
    bool hasBass { false };
    bool bassSidechainLinked { false };

    int uncalibratedCount { 0 };
    int monoErrorCount { 0 };
    int inputOverloadCount { 0 };
};

struct SharedGlobalHubMemory
{
    static constexpr uint32_t MagicHeader = 0x47485543; // 'GHUC'
    static constexpr size_t MaxInstances = 64;

    uint32_t magic { MagicHeader };
    std::array<VcaGroupSlot, (size_t)VcaGroupId::Count> vcaGroups {};
    std::atomic<bool> isVcaAutoBalanceCapturing { false };

    // Project-wide genre snapshot broadcast
    std::atomic<int32_t> activeGenreSnapshot { 0 }; // 0 = Studio Tight, 1 = Modern Rock, ...
    std::atomic<uint32_t> snapshotEpoch { 0 };      // Increments on each snapshot change
    std::atomic<int32_t> applyMode { 0 };          // 0 = Overwrite All, 1 = Keep Modified (Only Unmodified)

    // Suite instances registry for Dirty State Guard
    std::array<InstanceSlot, MaxInstances> instances {};
};

/**
 * InterPluginGlobalHub:
 * Suite-level lock-free shared memory hub connecting MasterFIX [ MIX ] Smart VCA Mixer
 * with all active track plugins (DrumFIX, GuitarFIX, VocalFIX, OthersFIX).
 */
class InterPluginGlobalHub
{
public:
    static InterPluginGlobalHub& getInstance()
    {
        static InterPluginGlobalHub hub;
        return hub;
    }

    InterPluginOfflineScanner& getScanner() noexcept
    {
        return InterPluginOfflineScanner::getInstance();
    }

    float getVocalTargetPeakDb(int subMode) const noexcept
    {
        return getSuiteTargetPeakDb(PluginSuiteType::VocalFIX, subMode);
    }

    // --- VCA Group Lifecycle ---
    void registerVcaInstance(VcaGroupId group)
    {
        int idx = static_cast<int>(group);
        if (idx < 0 || idx >= (int)VcaGroupId::Count || sharedMem == nullptr)
            return;

        sharedMem->vcaGroups[(size_t)idx].activeInstanceCount.fetch_add(1, std::memory_order_relaxed);
        sharedMem->vcaGroups[(size_t)idx].lastHeartbeatMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    }

    void unregisterVcaInstance(VcaGroupId group)
    {
        int idx = static_cast<int>(group);
        if (idx < 0 || idx >= (int)VcaGroupId::Count || sharedMem == nullptr)
            return;

        int rem = sharedMem->vcaGroups[(size_t)idx].activeInstanceCount.fetch_sub(1, std::memory_order_relaxed) - 1;
        if (rem < 0)
            sharedMem->vcaGroups[(size_t)idx].activeInstanceCount.store(0, std::memory_order_relaxed);
    }

    void updateGroupHeartbeatAndPeak(VcaGroupId group, float peakLinear)
    {
        int idx = static_cast<int>(group);
        if (idx < 0 || idx >= (int)VcaGroupId::Count || sharedMem == nullptr)
            return;

        sharedMem->vcaGroups[(size_t)idx].lastHeartbeatMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);

        // Instant peak attack, smooth musical leaky decay towards current block peak
        float cur = sharedMem->vcaGroups[(size_t)idx].groupPeakLinear.load(std::memory_order_relaxed);
        float target = (peakLinear > cur) ? peakLinear : (cur * 0.94f + peakLinear * 0.06f);
        sharedMem->vcaGroups[(size_t)idx].groupPeakLinear.store(target, std::memory_order_relaxed);
    }

    float getGroupVcaGainDb(VcaGroupId group) const noexcept
    {
        int idx = static_cast<int>(group);
        if (idx < 0 || idx >= (int)VcaGroupId::Count || sharedMem == nullptr)
            return 0.0f;

        return sharedMem->vcaGroups[(size_t)idx].vcaGainDb.load(std::memory_order_relaxed);
    }

    void setGroupVcaGainDb(VcaGroupId group, float gainDb)
    {
        int idx = static_cast<int>(group);
        if (idx < 0 || idx >= (int)VcaGroupId::Count || sharedMem == nullptr)
            return;

        sharedMem->vcaGroups[(size_t)idx].vcaGainDb.store(std::clamp(gainDb, -144.0f, 6.0f), std::memory_order_relaxed);
    }

    void resetAllVcaGains()
    {
        if (sharedMem == nullptr)
            return;

        for (size_t i = 0; i < (size_t)VcaGroupId::Count; ++i)
            sharedMem->vcaGroups[i].vcaGainDb.store(0.0f, std::memory_order_relaxed);
    }

    int getActiveInstanceCount(VcaGroupId group) const noexcept
    {
        int idx = static_cast<int>(group);
        if (idx < 0 || idx >= (int)VcaGroupId::Count || sharedMem == nullptr)
            return 0;

        int count = sharedMem->vcaGroups[(size_t)idx].activeInstanceCount.load(std::memory_order_relaxed);
        return (count > 0) ? count : 0;
    }

    float getGroupPeak(VcaGroupId group) const noexcept
    {
        int idx = static_cast<int>(group);
        if (idx < 0 || idx >= (int)VcaGroupId::Count || sharedMem == nullptr)
            return 0.0f;

        return sharedMem->vcaGroups[(size_t)idx].groupPeakLinear.load(std::memory_order_relaxed);
    }

    float fetchAndResetGroupPeak(VcaGroupId group)
    {
        int idx = static_cast<int>(group);
        if (idx < 0 || idx >= (int)VcaGroupId::Count || sharedMem == nullptr)
            return 0.0f;

        return sharedMem->vcaGroups[(size_t)idx].groupPeakLinear.exchange(0.0f, std::memory_order_relaxed);
    }

    // --- VCA Auto Balance (One-Shot Snapshot) ---
    bool isAutoBalanceCapturing() const noexcept
    {
        return sharedMem != nullptr && sharedMem->isVcaAutoBalanceCapturing.load(std::memory_order_relaxed);
    }

    void setAutoBalanceCapturing(bool capturing) noexcept
    {
        if (sharedMem != nullptr)
            sharedMem->isVcaAutoBalanceCapturing.store(capturing, std::memory_order_relaxed);
    }

    void contributePreVcaRmsPower(VcaGroupId group, float meanSquare) noexcept
    {
        int idx = static_cast<int>(group);
        if (idx < 0 || idx >= (int)VcaGroupId::Count || sharedMem == nullptr)
            return;

        auto& slot = sharedMem->vcaGroups[(size_t)idx];
        float cur = slot.preVcaRmsPowerSum.load(std::memory_order_relaxed);
        while (!slot.preVcaRmsPowerSum.compare_exchange_weak(cur, cur + meanSquare,
                                                             std::memory_order_relaxed,
                                                             std::memory_order_relaxed)) {}
        slot.rmsContributorCount.fetch_add(1, std::memory_order_relaxed);
    }

    float fetchAndResetPreVcaRmsPower(VcaGroupId group, uint32_t& outCount) noexcept
    {
        int idx = static_cast<int>(group);
        if (idx < 0 || idx >= (int)VcaGroupId::Count || sharedMem == nullptr)
        {
            outCount = 0;
            return 0.0f;
        }
        auto& slot = sharedMem->vcaGroups[(size_t)idx];
        outCount = slot.rmsContributorCount.exchange(0, std::memory_order_relaxed);
        return slot.preVcaRmsPowerSum.exchange(0.0f, std::memory_order_relaxed);
    }

    void resetAutoBalanceAccumulators() noexcept
    {
        if (sharedMem == nullptr)
            return;
        for (size_t i = 0; i < (size_t)VcaGroupId::Count; ++i)
        {
            sharedMem->vcaGroups[i].preVcaRmsPowerSum.store(0.0f, std::memory_order_relaxed);
            sharedMem->vcaGroups[i].rmsContributorCount.store(0, std::memory_order_relaxed);
        }
    }

    // --- Instance Registry and Dirty State Guard ---
    uint32_t registerPluginInstance(PluginSuiteType type, const juce::String& trackName = {}, int initialSubMode = 0)
    {
        if (sharedMem == nullptr) return 0;
        uint32_t newId = static_cast<uint32_t>(juce::Random::getSystemRandom().nextInt({1, 0x7FFFFFFF}));
        int64_t now = juce::Time::currentTimeMillis();

        for (size_t i = 0; i < SharedGlobalHubMemory::MaxInstances; ++i)
        {
            uint32_t curId = sharedMem->instances[i].instanceId.load(std::memory_order_relaxed);
            int64_t lastHb = sharedMem->instances[i].lastHeartbeatMs.load(std::memory_order_relaxed);
            if (curId == 0 || (now - lastHb > 300000)) // 5 minutes timeout for abandoned slots
            {
                uint32_t expected = curId;
                if (sharedMem->instances[i].instanceId.compare_exchange_strong(expected, newId, std::memory_order_seq_cst))
                {
                    sharedMem->instances[i].suiteType.store(static_cast<int32_t>(type), std::memory_order_relaxed);
                    sharedMem->instances[i].subMode.store(initialSubMode, std::memory_order_relaxed);
                    sharedMem->instances[i].isUserModified.store(false, std::memory_order_relaxed);
                    sharedMem->instances[i].currentPreset.store(0, std::memory_order_relaxed);
                    sharedMem->instances[i].hasMonoRoutingError.store(false, std::memory_order_relaxed);
                    sharedMem->instances[i].hasInputOverload.store(false, std::memory_order_relaxed);
                    sharedMem->instances[i].isSidechainLinked.store(false, std::memory_order_relaxed);
                    sharedMem->instances[i].isCalibrated.store(false, std::memory_order_relaxed);
                    sharedMem->instances[i].lastHeartbeatMs.store(now, std::memory_order_relaxed);
                    std::memset(sharedMem->instances[i].trackName, 0, sizeof(sharedMem->instances[i].trackName));
                    if (trackName.isNotEmpty())
                        trackName.copyToUTF8(sharedMem->instances[i].trackName, sizeof(sharedMem->instances[i].trackName) - 1);
                    return newId;
                }
            }
        }
        return newId;
    }

    void unregisterPluginInstance(uint32_t instanceId)
    {
        if (instanceId == 0 || sharedMem == nullptr) return;
        for (size_t i = 0; i < SharedGlobalHubMemory::MaxInstances; ++i)
        {
            if (sharedMem->instances[i].instanceId.load(std::memory_order_relaxed) == instanceId)
            {
                sharedMem->instances[i].isUserModified.store(false, std::memory_order_relaxed);
                sharedMem->instances[i].hasMonoRoutingError.store(false, std::memory_order_relaxed);
                sharedMem->instances[i].hasInputOverload.store(false, std::memory_order_relaxed);
                sharedMem->instances[i].isSidechainLinked.store(false, std::memory_order_relaxed);
                sharedMem->instances[i].isCalibrated.store(false, std::memory_order_relaxed);
                sharedMem->instances[i].instanceId.store(0, std::memory_order_release);
                break;
            }
        }
    }

    void updateInstanceTrackName(uint32_t instanceId, const juce::String& trackName)
    {
        if (instanceId == 0 || sharedMem == nullptr) return;
        for (size_t i = 0; i < SharedGlobalHubMemory::MaxInstances; ++i)
        {
            if (sharedMem->instances[i].instanceId.load(std::memory_order_relaxed) == instanceId)
            {
                sharedMem->instances[i].lastHeartbeatMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
                std::memset(sharedMem->instances[i].trackName, 0, sizeof(sharedMem->instances[i].trackName));
                trackName.copyToUTF8(sharedMem->instances[i].trackName, sizeof(sharedMem->instances[i].trackName) - 1);
                break;
            }
        }
    }

    void updateInstanceStatus(uint32_t instanceId, bool isDirty, int currentPreset)
    {
        if (instanceId == 0 || sharedMem == nullptr) return;
        for (size_t i = 0; i < SharedGlobalHubMemory::MaxInstances; ++i)
        {
            if (sharedMem->instances[i].instanceId.load(std::memory_order_relaxed) == instanceId)
            {
                sharedMem->instances[i].lastHeartbeatMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
                sharedMem->instances[i].isUserModified.store(isDirty, std::memory_order_relaxed);
                sharedMem->instances[i].currentPreset.store(currentPreset, std::memory_order_relaxed);
                break;
            }
        }
    }

    void updateHealthStatus(uint32_t instanceId, bool monoError, bool inputOverload, int subMode = 0, bool sidechainLinked = false, bool calibrated = false)
    {
        if (instanceId == 0 || sharedMem == nullptr) return;
        int64_t now = juce::Time::currentTimeMillis();
        for (size_t i = 0; i < SharedGlobalHubMemory::MaxInstances; ++i)
        {
            if (sharedMem->instances[i].instanceId.load(std::memory_order_relaxed) == instanceId)
            {
                sharedMem->instances[i].lastHeartbeatMs.store(now, std::memory_order_relaxed);
                sharedMem->instances[i].hasMonoRoutingError.store(monoError, std::memory_order_relaxed);
                sharedMem->instances[i].hasInputOverload.store(inputOverload, std::memory_order_relaxed);
                sharedMem->instances[i].subMode.store(subMode, std::memory_order_relaxed);
                sharedMem->instances[i].isSidechainLinked.store(sidechainLinked, std::memory_order_relaxed);
                sharedMem->instances[i].isCalibrated.store(calibrated, std::memory_order_relaxed);
                break;
            }
        }
    }

    SessionHealthSummary getSessionHealthSummary() const noexcept
    {
        SessionHealthSummary s;
        if (sharedMem == nullptr) return s;

        int64_t now = juce::Time::currentTimeMillis();

        for (size_t i = 0; i < SharedGlobalHubMemory::MaxInstances; ++i)
        {
            uint32_t id = sharedMem->instances[i].instanceId.load(std::memory_order_relaxed);
            if (id == 0) continue;

            int64_t lastHb = sharedMem->instances[i].lastHeartbeatMs.load(std::memory_order_relaxed);
            if (now - lastHb > 300000) continue; // 5 min timeout for stale instances

            int32_t st = sharedMem->instances[i].suiteType.load(std::memory_order_relaxed);
            if (st == static_cast<int32_t>(PluginSuiteType::MasterFIX)) continue;

            s.totalInstances++;
            int sm = sharedMem->instances[i].subMode.load(std::memory_order_relaxed);

            if (st == static_cast<int32_t>(PluginSuiteType::DrumFIX))
            {
                s.drumCount++;
                if (sm == 0) // Kick
                    s.hasKick = true;
            }
            else if (st == static_cast<int32_t>(PluginSuiteType::GuitarFIX))
            {
                if (sm == 0) // Bass
                {
                    s.bassCount++;
                    s.hasBass = true;
                    if (sharedMem->instances[i].isSidechainLinked.load(std::memory_order_relaxed))
                        s.bassSidechainLinked = true;
                }
                else
                {
                    s.guitarCount++;
                }
            }
            else if (st == static_cast<int32_t>(PluginSuiteType::VocalFIX))
            {
                s.vocalCount++;
            }
            else if (st == static_cast<int32_t>(PluginSuiteType::OthersFIX))
            {
                s.othersCount++;
            }

            if (!sharedMem->instances[i].isCalibrated.load(std::memory_order_relaxed))
                s.uncalibratedCount++;

            if (sharedMem->instances[i].hasMonoRoutingError.load(std::memory_order_relaxed))
                s.monoErrorCount++;

            if (sharedMem->instances[i].hasInputOverload.load(std::memory_order_relaxed))
                s.inputOverloadCount++;
        }

        return s;
    }

    int getDirtyInstancesCount() const noexcept
    {
        if (sharedMem == nullptr) return 0;
        int count = 0;
        int64_t now = juce::Time::currentTimeMillis();

        for (size_t i = 0; i < SharedGlobalHubMemory::MaxInstances; ++i)
        {
            uint32_t id = sharedMem->instances[i].instanceId.load(std::memory_order_relaxed);
            if (id == 0) continue;

            int64_t lastHb = sharedMem->instances[i].lastHeartbeatMs.load(std::memory_order_relaxed);
            if (now - lastHb > 300000) continue; // 5 min timeout

            int32_t st = sharedMem->instances[i].suiteType.load(std::memory_order_relaxed);
            if (st == static_cast<int32_t>(PluginSuiteType::MasterFIX)) continue;

            if (sharedMem->instances[i].isUserModified.load(std::memory_order_relaxed))
            {
                count++;
            }
        }
        return count;
    }

    void broadcastGenreSnapshot(int genreIndex, bool overwriteAll)
    {
        if (sharedMem == nullptr) return;
        sharedMem->activeGenreSnapshot.store(genreIndex, std::memory_order_relaxed);
        sharedMem->applyMode.store(overwriteAll ? 0 : 1, std::memory_order_relaxed);
        sharedMem->snapshotEpoch.fetch_add(1, std::memory_order_release);
    }

    void broadcastCustomModification()
    {
        // NO-OP: Individual track parameter adjustments stay strictly local!
        // Never override the project-wide session genre or force other plugins into Custom.
    }

    uint32_t getSnapshotEpoch() const noexcept
    {
        if (sharedMem == nullptr) return 0;
        return sharedMem->snapshotEpoch.load(std::memory_order_acquire);
    }

    int getActiveGenreSnapshot() const noexcept
    {
        if (sharedMem == nullptr) return 0;
        return sharedMem->activeGenreSnapshot.load(std::memory_order_relaxed);
    }

    int getApplyMode() const noexcept
    {
        if (sharedMem == nullptr) return 0;
        return sharedMem->applyMode.load(std::memory_order_relaxed);
    }

private:
    InterPluginGlobalHub()
    {
        initSharedMemory();
    }

    ~InterPluginGlobalHub()
    {
        cleanupSharedMemory();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_GlobalHub_", "gh1", sizeof(SharedGlobalHubMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedGlobalHubMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedGlobalHubMemory::MagicHeader)
            {
                new (sharedMem) SharedGlobalHubMemory();
            }
        }
        if (sharedMem == nullptr)
        {
            fallbackMem = std::make_unique<SharedGlobalHubMemory>();
            sharedMem = fallbackMem.get();
        }
    }

    void cleanupSharedMemory()
    {
        if (sharedMem != nullptr && sharedMem != fallbackMem.get())
        {
            shmRegion.close();
            sharedMem = nullptr;
        }
        fallbackMem.reset();
    }

    RockFixSharedMemoryRegion shmRegion;
    SharedGlobalHubMemory* sharedMem { nullptr };
    std::unique_ptr<SharedGlobalHubMemory> fallbackMem;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InterPluginGlobalHub)
};

} // namespace AsanovSound
