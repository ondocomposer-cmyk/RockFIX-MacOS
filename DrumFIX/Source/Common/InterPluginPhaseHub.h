#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <vector>
#include <array>
#include <string>
#include <algorithm>
#include <cmath>
#include <memory>
#include <cstring>

#include "RockFixPlatformSHM.h"

namespace AsanovSound
{

enum class PhaseNodeOrigin : int
{
    ExternalSatellite = 0,
    EmbeddedDrumFix = 1
};

enum class PhaseRole : int
{
    Overheads = 0,
    KickPrimary = 1,
    KickSecondary = 2,
    SnarePrimary = 3,
    SnareSecondary = 4,
    Toms = 5,
    HiHat = 6,
    Room = 7,
    GenericDrum = 8
};

// Aliases for DrumFIX group roles
constexpr PhaseRole KickGroup = PhaseRole::KickPrimary;
constexpr PhaseRole SnareGroup = PhaseRole::SnarePrimary;

inline juce::String getPhaseRoleDisplayName(PhaseRole role, bool isEn = true) noexcept
{
    switch (role)
    {
        case PhaseRole::Overheads:
            return isEn ? "OVERHEADS (MASTER REF)" : juce::String::fromUTF8("ОВЕРХЕД (ОПОРНЫЙ)");
        case PhaseRole::KickPrimary:
            return isEn ? "KICK IN (REF)" : juce::String::fromUTF8("БОЧКА ВНУТРИ (ОПОРНЫЙ)");
        case PhaseRole::KickSecondary:
            return isEn ? "KICK OUT / SUB" : juce::String::fromUTF8("БОЧКА СНАРУЖИ / САБ");
        case PhaseRole::SnarePrimary:
            return isEn ? "SNARE TOP (REF)" : juce::String::fromUTF8("МАЛЫЙ ВЕРХ (ОПОРНЫЙ)");
        case PhaseRole::SnareSecondary:
            return isEn ? "SNARE BOTTOM" : juce::String::fromUTF8("МАЛЫЙ НИЗ / ПОДСТРУННИК");
        case PhaseRole::Toms:
            return isEn ? "TOMS" : juce::String::fromUTF8("ТОМЫ");
        case PhaseRole::HiHat:
            return isEn ? "HI-HAT" : juce::String::fromUTF8("ХЭТ");
        case PhaseRole::Room:
            return isEn ? "ROOM / AMB" : juce::String::fromUTF8("КОМНАТА / РУМ");
        case PhaseRole::GenericDrum:
        default:
            return isEn ? "DRUM TRACK" : juce::String::fromUTF8("БАРАБАННЫЙ ТРЕК");
    }
}

inline PhaseRole detectPhaseRoleFromTrackName(const juce::String& rawName) noexcept
{
    juce::String name = rawName.toLowerCase().trim();
    if (name.isEmpty())
        return PhaseRole::GenericDrum;

    // 1. Overheads / Cymbals (Master Reference)
    if (name.contains("oh") || name.contains("over") || name.contains(juce::String::fromUTF8("оверхед"))
        || name.contains(juce::String::fromUTF8("железо")) || name.contains("cymbal") || name.contains("ride"))
    {
        return PhaseRole::Overheads;
    }

    // 2. Room / Ambience
    if (name.contains("room") || name.contains(juce::String::fromUTF8("рум"))
        || name.contains("amb") || name.contains(juce::String::fromUTF8("комната")))
    {
        return PhaseRole::Room;
    }

    // 3. Hi-Hat
    if (name.contains("hat") || name.contains("hh") || name.contains(juce::String::fromUTF8("хэт"))
        || name.contains(juce::String::fromUTF8("хет")))
    {
        return PhaseRole::HiHat;
    }

    // 4. Kick Group
    if (name.contains("kick") || name.contains("bd") || name.contains(juce::String::fromUTF8("бочка")))
    {
        if (name.contains("out") || name.contains("sub") || name.contains("outer")
            || name.contains("outside") || name.contains(juce::String::fromUTF8("снаружи"))
            || name.contains(juce::String::fromUTF8("саб")) || name.contains("_2") || name.contains(" 2"))
        {
            return PhaseRole::KickSecondary;
        }
        return PhaseRole::KickPrimary;
    }

    // 5. Snare Group
    if (name.contains("snare") || name.contains("sd") || name.contains(juce::String::fromUTF8("малый"))
        || name.contains(juce::String::fromUTF8("рабочий")) || name.contains(juce::String::fromUTF8("снэр"))
        || name.contains(juce::String::fromUTF8("снер")))
    {
        if (name.contains("bot") || name.contains("bottom") || name.contains("side")
            || name.contains(juce::String::fromUTF8("низ")) || name.contains(juce::String::fromUTF8("под"))
            || name.contains("_2") || name.contains(" 2"))
        {
            return PhaseRole::SnareSecondary;
        }
        return PhaseRole::SnarePrimary;
    }

    // 6. Toms
    if (name.contains("tom") || name.contains("rack") || name.contains("floor")
        || name.contains(juce::String::fromUTF8("том")) || name.contains(juce::String::fromUTF8("альт"))
        || name.contains(juce::String::fromUTF8("флор")))
    {
        return PhaseRole::Toms;
    }

    return PhaseRole::GenericDrum;
}

// Client registration interface for PhaseFIX and embedded DrumFIX instances
class IPhaseSyncClient
{
public:
    virtual ~IPhaseSyncClient() = default;
    virtual uint32_t getPhaseInstanceId() const = 0;
    virtual PhaseRole getPhaseRole() const = 0;
    virtual PhaseNodeOrigin getPhaseOrigin() const = 0;
    virtual bool isPreferredOverheadsRef() const { return false; }
    virtual juce::String getPhaseTrackName() const = 0;
    virtual double getPhaseSampleRate() const = 0;
    virtual void captureAudioWindow(std::vector<float>& outBuffer, double& outSampleRate) = 0;
    virtual void applyPhaseCorrection(float delaySamples, float delayMs, bool invertPolarity, float correlationScore) = 0;
    virtual void setPhaseBypassedByExternal(bool bypassed) { juce::ignoreUnused(bypassed); }
};

// POD Layout for Process-Wide Phase Synchronization
#pragma pack(push, 8)
struct SharedPhaseMemory
{
    static constexpr uint32_t MagicHeader = 0x50485332; // 'PHS2'
    static constexpr int MaxPhaseNodes = 32;

    uint32_t magic;
    volatile int32_t state;            // 0 = Idle, 1 = Syncing, 2 = Synced
    volatile uint32_t phaseEpoch;      // Sync generation counter
    volatile int64_t syncTriggerMs;
    volatile int64_t syncCompleteMs;
    volatile int32_t totalRegistered;
    volatile int32_t totalAligned;
    char reservedHeader[96];

    struct Slot
    {
        volatile uint32_t instanceId;
        volatile int32_t role;          // PhaseRole enum
        volatile float delaySamples;
        volatile float delayMs;
        volatile int32_t invertPolarity;// 0 or 1
        volatile float correlationScore;
        volatile int32_t status;        // 0 = Idle, 1 = Ready, 2 = Synced
        volatile float sampleRate;
        char trackName[64];
        char claimedWavFile[128];
        volatile int32_t nodeOrigin;    // PhaseNodeOrigin (0 = ExternalSatellite, 1 = EmbeddedDrumFix)
        volatile int32_t bypassedByExt; // 1 = Bypassed due to anti-double-shift
        char reservedSlot[28];          // Preserves exact struct size (36 - 8 = 28)
    } slots[MaxPhaseNodes];
};
#pragma pack(pop)

class InterPluginPhaseHub
{
public:
    static InterPluginPhaseHub& getInstance()
    {
        static InterPluginPhaseHub instance;
        return instance;
    }

    void registerClient(IPhaseSyncClient* client)
    {
        if (client == nullptr) return;
        const juce::ScopedLock sl(clientLock);
        clients.addIfNotAlreadyThere(client);
        updateRegistrationInSharedMem();
    }

    void unregisterClient(IPhaseSyncClient* client)
    {
        if (client == nullptr) return;
        const juce::ScopedLock sl(clientLock);
        clients.removeAllInstancesOf(client);
        updateRegistrationInSharedMem();
    }

    int getAlignedNodesCount() const noexcept
    {
        if (sharedMem != nullptr)
            return sharedMem->totalAligned;
        return localAlignedCount.load(std::memory_order_relaxed);
    }

    int getTotalNodesCount() const noexcept
    {
        if (sharedMem != nullptr)
            return sharedMem->totalRegistered;
        const juce::ScopedLock sl(clientLock);
        return clients.size();
    }

    // -------------------------------------------------------------------------
    // Transient Peak Extraction
    // -------------------------------------------------------------------------
    static void findTransientPeaks(const float* buffer, int numSamples, int minDistanceSamples, int maxPeaks, std::vector<int>& outPeakIndices)
    {
        outPeakIndices.clear();
        if (buffer == nullptr || numSamples < 512) return;

        // Moving average energy / envelope detection
        const int envWindow = 64;
        std::vector<float> energy((size_t)numSamples, 0.0f);
        float runSum = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            float val = std::abs(buffer[i]);
            runSum += val * val;
            if (i >= envWindow)
            {
                float oldVal = std::abs(buffer[i - envWindow]);
                runSum -= oldVal * oldVal;
            }
            energy[(size_t)i] = runSum;
        }

        // Peak picker with distance enforcement
        int lastPeak = -minDistanceSamples;
        for (int i = envWindow; i < numSamples - envWindow; ++i)
        {
            if (i - lastPeak < minDistanceSamples)
                continue;

            float cur = energy[(size_t)i];
            if (cur > energy[(size_t)(i - 1)] && cur > energy[(size_t)(i + 1)] && cur > 1.0e-4f)
            {
                outPeakIndices.push_back(i);
                lastPeak = i;
                if ((int)outPeakIndices.size() >= maxPeaks)
                    break;
            }
        }
    }

    // -------------------------------------------------------------------------
    // Normalized Cross-Correlation Search
    // -------------------------------------------------------------------------
    static float computeNormalizedCrossCorrelation(
        const float* ref, int refLen,
        const float* target, int targetLen,
        int minLag, int maxLag,
        int& outBestLag,
        float& outBestScore)
    {
        outBestLag = 0;
        outBestScore = 0.0f;

        if (ref == nullptr || target == nullptr || refLen <= 0 || targetLen <= 0)
            return 0.0f;

        float maxAbsScore = -1.0f;
        int bestLagFound = 0;
        float bestSignedScore = 0.0f;

        for (int lag = minLag; lag <= maxLag; ++lag)
        {
            double sumXY = 0.0;
            double sumXX = 0.0;
            double sumYY = 0.0;
            int count = 0;

            for (int i = 0; i < refLen; ++i)
            {
                int targetIdx = i + lag;
                if (targetIdx >= 0 && targetIdx < targetLen)
                {
                    float x = ref[i];
                    float y = target[targetIdx];
                    sumXY += (double)x * y;
                    sumXX += (double)x * x;
                    sumYY += (double)y * y;
                    count++;
                }
            }

            if (count > 64 && sumXX > 1.0e-9 && sumYY > 1.0e-9)
            {
                float normCorr = static_cast<float>(sumXY / (std::sqrt(sumXX * sumYY)));
                float absCorr = std::abs(normCorr);
                if (absCorr > maxAbsScore)
                {
                    maxAbsScore = absCorr;
                    bestLagFound = lag;
                    bestSignedScore = normCorr;
                }
            }
        }

        outBestLag = bestLagFound;
        outBestScore = bestSignedScore;
        return bestSignedScore;
    }

    // -------------------------------------------------------------------------
    // Phase Hub Execution Engine (Stage A)
    // -------------------------------------------------------------------------
    void executePhaseSync()
    {
        juce::Array<IPhaseSyncClient*> currentClients;
        {
            const juce::ScopedLock sl(clientLock);
            currentClients = clients;
        }

        if (currentClients.isEmpty())
            return;

        if (sharedMem != nullptr)
        {
            rockfixAtomicExchange32(&sharedMem->state, 1);
            rockfixAtomicIncrementU32(&sharedMem->phaseEpoch);
            sharedMem->syncTriggerMs = juce::Time::currentTimeMillis();
        }

        struct NodeData
        {
            IPhaseSyncClient* client { nullptr };
            PhaseRole role { PhaseRole::GenericDrum };
            PhaseNodeOrigin origin { PhaseNodeOrigin::ExternalSatellite };
            bool isPreferredOH { false };
            std::vector<float> audio;
            double sampleRate { 44100.0 };
            float delaySamples { 0.0f };
            float delayMs { 0.0f };
            bool invertPolarity { false };
            float correlationScore { 1.0f };
            bool isAligned { false };
            bool bypassedByExternal { false };
        };

        std::vector<NodeData> nodes;
        nodes.reserve((size_t)currentClients.size());

        for (auto* c : currentClients)
        {
            if (c == nullptr) continue;
            NodeData d;
            d.client = c;
            d.role = c->getPhaseRole();
            d.origin = c->getPhaseOrigin();
            d.isPreferredOH = c->isPreferredOverheadsRef();
            d.sampleRate = c->getPhaseSampleRate();
            if (d.sampleRate <= 0.0) d.sampleRate = 44100.0;
            c->captureAudioWindow(d.audio, d.sampleRate);
            nodes.push_back(std::move(d));
        }

        if (nodes.empty())
            return;

        // ---------------------------------------------------------------------
        // STEP 0: Anti-Double-Shift Arbitration (Satellite takes precedence)
        // ---------------------------------------------------------------------
        bool hasExtKick = false;
        bool hasExtSnare = false;
        bool hasExtToms = false;
        bool hasExtHiHat = false;
        bool hasExtRoom = false;

        for (const auto& n : nodes)
        {
            if (n.origin == PhaseNodeOrigin::ExternalSatellite)
            {
                if (n.role == PhaseRole::KickPrimary || n.role == PhaseRole::KickSecondary)
                    hasExtKick = true;
                else if (n.role == PhaseRole::SnarePrimary || n.role == PhaseRole::SnareSecondary)
                    hasExtSnare = true;
                else if (n.role == PhaseRole::Toms)
                    hasExtToms = true;
                else if (n.role == PhaseRole::HiHat)
                    hasExtHiHat = true;
                else if (n.role == PhaseRole::Room)
                    hasExtRoom = true;
            }
        }

        // Apply bypass to embedded DrumFIX nodes if external PhaseFIX exists for their group
        for (auto& n : nodes)
        {
            if (n.origin == PhaseNodeOrigin::EmbeddedDrumFix)
            {
                if ((n.role == PhaseRole::KickPrimary || n.role == PhaseRole::KickSecondary) && hasExtKick)
                    n.bypassedByExternal = true;
                else if ((n.role == PhaseRole::SnarePrimary || n.role == PhaseRole::SnareSecondary) && hasExtSnare)
                    n.bypassedByExternal = true;
                else if (n.role == PhaseRole::Toms && hasExtToms)
                    n.bypassedByExternal = true;
                else if (n.role == PhaseRole::HiHat && hasExtHiHat)
                    n.bypassedByExternal = true;
                else if (n.role == PhaseRole::Room && hasExtRoom)
                    n.bypassedByExternal = true;

                if (n.bypassedByExternal)
                {
                    n.delaySamples = 0.0f;
                    n.delayMs = 0.0f;
                    n.invertPolarity = false;
                    n.correlationScore = 1.0f;
                    n.isAligned = true;
                    n.client->setPhaseBypassedByExternal(true);
                    n.client->applyPhaseCorrection(0.0f, 0.0f, false, 1.0f);
                }
            }
        }

        // Identify Master Reference Candidates among active non-bypassed nodes:
        // Priority for Overheads: preferred OH (e.g. ALL CYMBALS / External) -> First OH instance
        int overheadsIdx = -1;
        int kickPrimaryIdx = -1;
        int snarePrimaryIdx = -1;

        for (int i = 0; i < (int)nodes.size(); ++i)
        {
            if (nodes[(size_t)i].bypassedByExternal) continue;

            if (nodes[(size_t)i].role == PhaseRole::Overheads)
            {
                if (overheadsIdx < 0 || nodes[(size_t)i].isPreferredOH)
                    overheadsIdx = i;
            }
            else if (nodes[(size_t)i].role == PhaseRole::KickPrimary && kickPrimaryIdx < 0)
            {
                kickPrimaryIdx = i;
            }
            else if (nodes[(size_t)i].role == PhaseRole::SnarePrimary && snarePrimaryIdx < 0)
            {
                snarePrimaryIdx = i;
            }
        }

        // ---------------------------------------------------------------------
        // STEP 1: Intra-Group Alignment (Kick Out -> Kick In, Snare Bot -> Snare Top)
        // ---------------------------------------------------------------------
        // Align Kick group
        if (kickPrimaryIdx >= 0)
        {
            const auto& ref = nodes[(size_t)kickPrimaryIdx];
            for (int i = 0; i < (int)nodes.size(); ++i)
            {
                if (nodes[(size_t)i].bypassedByExternal) continue;

                if (i != kickPrimaryIdx && nodes[(size_t)i].role == PhaseRole::KickSecondary)
                {
                    alignPair(ref, nodes[(size_t)i], 5.0f, true); // Search window +/- 5.0 ms, allow auto-invert
                }
            }
        }

        // Align Snare group
        if (snarePrimaryIdx >= 0)
        {
            const auto& ref = nodes[(size_t)snarePrimaryIdx];
            for (int i = 0; i < (int)nodes.size(); ++i)
            {
                if (nodes[(size_t)i].bypassedByExternal) continue;

                if (i != snarePrimaryIdx && nodes[(size_t)i].role == PhaseRole::SnareSecondary)
                {
                    alignPair(ref, nodes[(size_t)i], 5.0f, true); // Snare Bottom often inverted!
                }
            }
        }

        // ---------------------------------------------------------------------
        // STEP 2: Kit Reference Alignment with Overheads (or Earliest Ref)
        // ---------------------------------------------------------------------
        if (overheadsIdx >= 0)
        {
            // Overheads is absolute master reference
            nodes[(size_t)overheadsIdx].delaySamples = 0.0f;
            nodes[(size_t)overheadsIdx].delayMs = 0.0f;
            nodes[(size_t)overheadsIdx].invertPolarity = false;
            nodes[(size_t)overheadsIdx].correlationScore = 1.0f;
            nodes[(size_t)overheadsIdx].isAligned = true;

            const auto& ohRef = nodes[(size_t)overheadsIdx];

            // Close mics (Kick, Snare, Toms, Hi-Hat, Generic) reach OH later due to acoustic distance (~1-2 meters = 3-6 ms).
            // To align them constructively, close mics are delayed by propagation delay [0.0 ... 6.0 ms].
            for (int i = 0; i < (int)nodes.size(); ++i)
            {
                if (i == overheadsIdx || nodes[(size_t)i].bypassedByExternal) continue;

                if (nodes[(size_t)i].role == PhaseRole::Room)
                {
                    // Room alignment: window 0.0 ... 20.0 ms, allow auto polarity inversion
                    alignPairToOverheads(ohRef, nodes[(size_t)i], 0.0f, 20.0f, true);
                }
                else
                {
                    // Close mics: window 0.0 ... 6.0 ms, allow auto polarity inversion
                    alignPairToOverheads(ohRef, nodes[(size_t)i], 0.0f, 6.0f, true);
                }
            }
        }
        else
        {
            // If no overheads in project: skip OH alignment (0.00 ms), keep intra-group relative shifts
            if (kickPrimaryIdx >= 0)
            {
                nodes[(size_t)kickPrimaryIdx].delaySamples = 0.0f;
                nodes[(size_t)kickPrimaryIdx].delayMs = 0.0f;
                nodes[(size_t)kickPrimaryIdx].isAligned = true;
            }
            if (snarePrimaryIdx >= 0 && kickPrimaryIdx != snarePrimaryIdx)
            {
                nodes[(size_t)snarePrimaryIdx].delaySamples = 0.0f;
                nodes[(size_t)snarePrimaryIdx].delayMs = 0.0f;
                nodes[(size_t)snarePrimaryIdx].isAligned = true;
            }
        }

        // ---------------------------------------------------------------------
        // STEP 3: Apply Corrections to Clients & Shared Memory
        // ---------------------------------------------------------------------
        int alignedCount = 0;
        for (size_t i = 0; i < nodes.size(); ++i)
        {
            auto& n = nodes[i];
            if (!n.bypassedByExternal)
            {
                n.client->setPhaseBypassedByExternal(false);
                n.client->applyPhaseCorrection(n.delaySamples, n.delayMs, n.invertPolarity, n.correlationScore);
            }
            alignedCount++;

            if (sharedMem != nullptr && i < (size_t)SharedPhaseMemory::MaxPhaseNodes)
            {
                sharedMem->slots[i].instanceId = n.client->getPhaseInstanceId();
                sharedMem->slots[i].role = static_cast<int>(n.role);
                sharedMem->slots[i].delaySamples = n.delaySamples;
                sharedMem->slots[i].delayMs = n.delayMs;
                sharedMem->slots[i].invertPolarity = n.invertPolarity ? 1 : 0;
                sharedMem->slots[i].correlationScore = n.correlationScore;
                sharedMem->slots[i].status = 2; // Synced
                sharedMem->slots[i].sampleRate = static_cast<float>(n.sampleRate);
                sharedMem->slots[i].nodeOrigin = static_cast<int>(n.origin);
                sharedMem->slots[i].bypassedByExt = n.bypassedByExternal ? 1 : 0;
            }
        }

        localAlignedCount.store(alignedCount, std::memory_order_release);

        if (sharedMem != nullptr)
        {
            rockfixAtomicExchange32(&sharedMem->totalAligned, alignedCount);
            rockfixAtomicExchange32(&sharedMem->state, 2); // Synced
            sharedMem->syncCompleteMs = juce::Time::currentTimeMillis();
        }
    }

private:
    InterPluginPhaseHub()
    {
        initSharedMemory();
    }

    ~InterPluginPhaseHub()
    {
        closeSharedMemory();
    }

    void initSharedMemory()
    {
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_PhaseHub_", "ph1", sizeof(SharedPhaseMemory), isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedPhaseMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedPhaseMemory::MagicHeader)
            {
                std::memset(sharedMem, 0, sizeof(SharedPhaseMemory));
                sharedMem->magic = SharedPhaseMemory::MagicHeader;
            }
        }
        if (sharedMem == nullptr)
        {
            localFallback = std::make_unique<SharedPhaseMemory>();
            std::memset(localFallback.get(), 0, sizeof(SharedPhaseMemory));
            localFallback->magic = SharedPhaseMemory::MagicHeader;
            sharedMem = localFallback.get();
        }
    }

    void closeSharedMemory()
    {
        if (sharedMem != nullptr && localFallback == nullptr)
        {
            shmRegion.close();
            sharedMem = nullptr;
        }
    }

    void updateRegistrationInSharedMem()
    {
        if (sharedMem == nullptr) return;
        int count = clients.size();
        sharedMem->totalRegistered = count;
        for (int i = 0; i < count && i < SharedPhaseMemory::MaxPhaseNodes; ++i)
        {
            auto* c = clients[i];
            if (c == nullptr) continue;
            sharedMem->slots[i].instanceId = c->getPhaseInstanceId();
            sharedMem->slots[i].role = static_cast<int>(c->getPhaseRole());
            sharedMem->slots[i].sampleRate = static_cast<float>(c->getPhaseSampleRate());
            sharedMem->slots[i].nodeOrigin = static_cast<int>(c->getPhaseOrigin());
            sharedMem->slots[i].bypassedByExt = 0;
            juce::String name = c->getPhaseTrackName();
            name.copyToUTF8(const_cast<char*>(sharedMem->slots[i].trackName), sizeof(sharedMem->slots[i].trackName) - 1);
            sharedMem->slots[i].trackName[sizeof(sharedMem->slots[i].trackName) - 1] = '\0';
        }
    }

    template <typename TNode>
    static void alignPair(const TNode& ref, TNode& target, float maxMs, bool allowInvert)
    {
        if (ref.audio.empty() || target.audio.empty())
        {
            target.delaySamples = 0.0f;
            target.delayMs = 0.0f;
            target.invertPolarity = false;
            target.isAligned = true;
            return;
        }

        double sr = ref.sampleRate > 0.0 ? ref.sampleRate : 44100.0;
        int maxLagSamples = static_cast<int>(sr * (maxMs / 1000.0f));
        int bestLag = 0;
        float bestScore = 0.0f;

        computeNormalizedCrossCorrelation(
            ref.audio.data(), (int)ref.audio.size(),
            target.audio.data(), (int)target.audio.size(),
            -maxLagSamples, maxLagSamples,
            bestLag, bestScore
        );

        float delaySmp = std::max(0.0f, static_cast<float>(bestLag));
        target.delaySamples = delaySmp;
        target.delayMs = static_cast<float>((delaySmp / sr) * 1000.0);
        target.correlationScore = std::abs(bestScore);
        if (allowInvert && bestScore < -0.15f)
            target.invertPolarity = true;
        else
            target.invertPolarity = false;

        target.isAligned = true;
    }

    template <typename TNode>
    static void alignPairToOverheads(const TNode& ohRef, TNode& closeMic, float minMs, float maxMs, bool allowInvert)
    {
        if (ohRef.audio.empty() || closeMic.audio.empty())
        {
            closeMic.delaySamples = 0.0f;
            closeMic.delayMs = 0.0f;
            closeMic.isAligned = true;
            return;
        }

        double sr = ohRef.sampleRate > 0.0 ? ohRef.sampleRate : 44100.0;
        int minLag = static_cast<int>(sr * (minMs / 1000.0f));
        int maxLag = static_cast<int>(sr * (maxMs / 1000.0f));
        int bestLag = 0;
        float bestScore = 0.0f;

        computeNormalizedCrossCorrelation(
            ohRef.audio.data(), (int)ohRef.audio.size(),
            closeMic.audio.data(), (int)closeMic.audio.size(),
            -maxLag, -minLag,
            bestLag, bestScore
        );

        float delaySmp = static_cast<float>(std::abs(bestLag));
        closeMic.delaySamples = delaySmp;
        closeMic.delayMs = static_cast<float>((delaySmp / sr) * 1000.0);
        closeMic.correlationScore = std::abs(bestScore);
        if (allowInvert && bestScore < -0.15f)
            closeMic.invertPolarity = true;
        else
            closeMic.invertPolarity = false;

        closeMic.isAligned = true;
    }

    juce::CriticalSection clientLock;
    juce::Array<IPhaseSyncClient*> clients;
    std::atomic<int> localAlignedCount { 0 };

    RockFixSharedMemoryRegion shmRegion;
    SharedPhaseMemory* sharedMem { nullptr };
    std::unique_ptr<SharedPhaseMemory> localFallback;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InterPluginPhaseHub)
};

} // namespace AsanovSound
