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
#include "InterPluginPhaseHub.h"

#include "RockFixPlatformSHM.h"

namespace AsanovSound
{

enum class PluginSuiteType : int
{
    DrumFIX = 0,
    GuitarFIX = 1,
    VocalFIX = 2,
    MasterFIX = 3,
    OthersFIX = 4
};

enum class OfflineScannerState : int
{
    Idle = 0,
    Scanning = 1,
    Done = 2
};

// Target reference peak levels (dBFS) as specified in ASANOV-SOUND standard
inline float getSuiteTargetPeakDb(PluginSuiteType type, int subMode, int activeTomsCount = 1) noexcept
{
    if (type == PluginSuiteType::DrumFIX)
    {
        switch (subMode)
        {
            case 0: return -10.0f; // KICK
            case 1: return -9.0f;  // SNARE
            case 2:                // TOMS (adjusted for active toms count)
            {
                if (activeTomsCount > 1)
                    return -10.0f - 1.5f * std::log2(static_cast<float>(activeTomsCount));
                return -10.0f;
            }
            case 3: return -14.0f; // HI-HAT
            case 4: return -12.0f; // OVERHEADS
            case 5: return -14.0f; // ROOM
            case 6: return -7.0f;  // DRUM BUS
            default: return -10.0f;
        }
    }
    else if (type == PluginSuiteType::GuitarFIX)
    {
        switch (subMode)
        {
            case 0: return -10.0f; // BASS
            case 1: return -12.0f; // AC GTR
            case 2: return -10.0f; // RHY DIST
            case 3: return -10.0f; // LEAD DIST
            case 4: return -8.0f;  // AC BUS
            case 5: return -8.0f;  // DIST BUS
            default: return -10.0f;
        }
    }
    else if (type == PluginSuiteType::VocalFIX)
    {
        switch (subMode)
        {
            case 0: return -12.0f; // AGGRESSIVE LEAD VOCAL
            case 1: return -12.0f; // MELODIC LEAD VOCAL
            case 2: return -14.0f; // BACKING VOCALS
            default: return -12.0f;
        }
    }
    else if (type == PluginSuiteType::OthersFIX)
    {
        return -12.0f;
    }

    return -10.0f;
}

// Fast 2nd-order Biquad Band-Pass filter for bleed rejection and focused analysis
struct FastBandpassFilter
{
    float b0 { 1.0f }, b1 { 0.0f }, b2 { -1.0f }, a1 { 0.0f }, a2 { 0.0f };
    float z1 { 0.0f }, z2 { 0.0f };

    void setupBandpass(float centerHz, float q, float sampleRate) noexcept
    {
        if (sampleRate <= 0.0f) sampleRate = 44100.0f;
        centerHz = std::clamp(centerHz, 20.0f, sampleRate * 0.45f);
        q = std::max(0.1f, q);

        const float w0 = 2.0f * 3.14159265f * (centerHz / sampleRate);
        const float alpha = std::sin(w0) / (2.0f * q);
        const float a0 = 1.0f + alpha;

        b0 = alpha / a0;
        b1 = 0.0f;
        b2 = -alpha / a0;
        a1 = (-2.0f * std::cos(w0)) / a0;
        a2 = (1.0f - alpha) / a0;
        z1 = 0.0f;
        z2 = 0.0f;
    }

    void reset() noexcept { z1 = 0.0f; z2 = 0.0f; }

    inline float process(float in) noexcept
    {
        float out = b0 * in + z1;
        z1 = b1 * in - a1 * out + z2;
        z2 = b2 * in - a2 * out;
        return out;
    }
};

// Configures bandpass filter for specific instrument mode to reject bleed
inline void configureFilterForInstrument(FastBandpassFilter& filter, PluginSuiteType type, int subMode, float sampleRate) noexcept
{
    if (type == PluginSuiteType::DrumFIX)
    {
        switch (subMode)
        {
            case 0: filter.setupBandpass(65.0f, 1.4f, sampleRate); break;   // Kick: 45-85 Hz
            case 1: filter.setupBandpass(230.0f, 1.3f, sampleRate); break;  // Snare: 180-300 Hz body
            case 2: filter.setupBandpass(140.0f, 1.2f, sampleRate); break;  // Toms: 80-300 Hz
            case 3: filter.setupBandpass(8000.0f, 0.8f, sampleRate); break; // Hi-Hat: 6-12 kHz
            case 4: filter.setupBandpass(5500.0f, 0.6f, sampleRate); break; // Overheads: High range
            case 5: filter.setupBandpass(1000.0f, 0.5f, sampleRate); break; // Room: Mid range
            default: filter.setupBandpass(1000.0f, 0.3f, sampleRate); break;// Drum bus: Broadband
        }
    }
    else if (type == PluginSuiteType::GuitarFIX)
    {
        switch (subMode)
        {
            case 0: filter.setupBandpass(90.0f, 0.8f, sampleRate); break;   // Bass: 40-200 Hz
            case 1: filter.setupBandpass(1200.0f, 0.6f, sampleRate); break; // Ac Gtr: 100-3500 Hz
            case 2: filter.setupBandpass(1500.0f, 0.5f, sampleRate); break; // Rhy Dist: 80-5000 Hz
            case 3: filter.setupBandpass(2000.0f, 0.5f, sampleRate); break; // Lead Dist: 120-6000 Hz
            default: filter.setupBandpass(1200.0f, 0.3f, sampleRate); break;// Bus: Broadband
        }
    }
    else if (type == PluginSuiteType::VocalFIX)
    {
        filter.setupBandpass(1400.0f, 0.6f, sampleRate); // Vocal formants: 200 Hz - 4 kHz
    }
    else
    {
        filter.setupBandpass(1000.0f, 0.3f, sampleRate);
    }
}

// Client registration interface for active plugin instances
class IOfflineScanClient
{
public:
    virtual ~IOfflineScanClient() = default;
    virtual uint32_t getOfflineInstanceId() const = 0;
    virtual PluginSuiteType getPluginType() const = 0;
    virtual int getSubMode() const = 0;
    virtual juce::String getTrackDisplayName() const = 0;
    virtual juce::String getDawTrackName() const { return {}; }
    virtual int getRhythmTrackMode() const { return 0; }
    virtual void executeOfflineAnalysis(float& outDetectedPeakDb, float& outTargetPeakDb, float& outCalculatedTrimDb) = 0;
    virtual void applyOfflineTrim(float calculatedTrimDb) = 0;
};

// 100% Plain-Old-Data (POD) layout for bulletproof, cross-DLL Shared Memory
#pragma pack(push, 8)
struct SharedOfflineMemory
{
    static constexpr uint32_t MagicHeader = 0x4F464637; // 'OFF7'
    static constexpr int MaxTracks = 64;

    uint32_t magic;
    volatile int32_t state;           // 0 = Idle, 1 = Scanning, 2 = Done
    volatile uint32_t scanEpoch;      // Scan generation counter
    volatile int64_t scanTriggerMs;
    volatile int64_t scanCompleteMs;
    volatile int32_t totalRegistered;
    volatile int32_t totalCalibrated;
    char reservedHeader[96];

    struct Slot
    {
        volatile uint32_t instanceId;
        volatile int32_t pluginType;
        volatile int32_t subMode;
        volatile int32_t rhythmTrackMode;
        volatile float detectedPeakDb;
        volatile float targetPeakDb;
        volatile float calculatedTrimDb;
        volatile int32_t status;      // 0 = idle, 1 = scanning, 2 = done
        char trackName[64];
        char claimedFile[128];
        char reservedSlot[40];
    } slots[MaxTracks];
};
#pragma pack(pop)

/**
 * InterPluginOfflineScanner:
 * Process-wide lock-free offline scan coordinator.
 * Connects MasterFIX with DrumFIX, GuitarFIX, and future VocalFIX instances.
 */
class InterPluginOfflineScanner
{
public:
    static InterPluginOfflineScanner& getInstance()
    {
        static InterPluginOfflineScanner instance;
        return instance;
    }

    OfflineScannerState getState() const noexcept
    {
        if (sharedMem == nullptr)
            return localState.load(std::memory_order_relaxed);
        return static_cast<OfflineScannerState>(sharedMem->state);
    }

    void forceState(OfflineScannerState s, int count = 0)
    {
        if (sharedMem != nullptr)
        {
            rockfixAtomicExchange32(&sharedMem->state, static_cast<int32_t>(s));
            rockfixAtomicExchange32(&sharedMem->totalCalibrated, static_cast<int32_t>(count));
            sharedMem->scanCompleteMs = juce::Time::currentTimeMillis() + 3600000;
        }
        localState.store(s, std::memory_order_relaxed);
        localCalibratedCount.store(count, std::memory_order_relaxed);
    }

    int getCalibratedTracksCount() const noexcept
    {
        if (sharedMem != nullptr)
            return sharedMem->totalCalibrated;
        return localCalibratedCount.load(std::memory_order_relaxed);
    }

    uint32_t getScanEpoch() const noexcept
    {
        if (sharedMem != nullptr)
            return sharedMem->scanEpoch;
        return localScanEpoch.load(std::memory_order_relaxed);
    }

    juce::StringArray getClaimedFiles() const
    {
        juce::StringArray list;
        if (sharedMem != nullptr)
        {
            for (int i = 0; i < SharedOfflineMemory::MaxTracks; ++i)
            {
                if (sharedMem->slots[i].claimedFile[0] != '\0')
                {
                    char buf[128];
                    std::memcpy(buf, const_cast<const char*>(sharedMem->slots[i].claimedFile), sizeof(buf) - 1);
                    buf[sizeof(buf) - 1] = '\0';
                    list.add(juce::String::fromUTF8(buf));
                }
            }
        }
        return list;
    }

    void recordClaimedFile(uint32_t instanceId, const juce::String& filename)
    {
        if (sharedMem == nullptr || filename.isEmpty()) return;

        for (int i = 0; i < SharedOfflineMemory::MaxTracks; ++i)
        {
            if (instanceId != 0 && sharedMem->slots[i].instanceId == instanceId)
            {
                filename.copyToUTF8(const_cast<char*>(sharedMem->slots[i].claimedFile), sizeof(sharedMem->slots[i].claimedFile) - 1);
                sharedMem->slots[i].claimedFile[sizeof(sharedMem->slots[i].claimedFile) - 1] = '\0';
                return;
            }
        }
        for (int i = 0; i < SharedOfflineMemory::MaxTracks; ++i)
        {
            if (sharedMem->slots[i].claimedFile[0] == '\0')
            {
                filename.copyToUTF8(const_cast<char*>(sharedMem->slots[i].claimedFile), sizeof(sharedMem->slots[i].claimedFile) - 1);
                sharedMem->slots[i].claimedFile[sizeof(sharedMem->slots[i].claimedFile) - 1] = '\0';
                return;
            }
        }
    }

    // In-Process Client Registration
    void registerClient(IOfflineScanClient* client)
    {
        if (client == nullptr) return;
        {
            const juce::ScopedLock sl(clientLock);
            clients.addIfNotAlreadyThere(client);
        }
        registerClientInSharedMem(client);
    }

    void unregisterClient(IOfflineScanClient* client)
    {
        if (client == nullptr) return;
        bool isLastClient = false;
        {
            const juce::ScopedLock sl(clientLock);
            clients.removeFirstMatchingValue(client);
            isLastClient = clients.isEmpty();
        }
        unregisterClientInSharedMem(client);

        if (isLastClient)
        {
            shutdownThreads();
        }
    }

    const SharedOfflineMemory* getSharedMemory() const noexcept { return sharedMem; }
    SharedOfflineMemory* getSharedMemory() noexcept { return sharedMem; }

    // Broadcast trigger called from MasterFIX [ LEARN / AUTO-CALIBRATE ALL TRACKS ] button
    void executeInstantOfflineScan()
    {
        auto curr = getState();
        if (curr == OfflineScannerState::Scanning)
            return; // Already in progress

        if (backgroundWorker == nullptr)
            backgroundWorker = std::make_unique<ScanWorkerThread>(*this);

        if (! backgroundWorker->isThreadRunning())
            backgroundWorker->startThread(juce::Thread::Priority::high);
    }

    // Check called from background listener thread or UI timer (30 Hz)
    void checkAndPerformScanIfNeeded() noexcept
    {
        if (sharedMem == nullptr) return;

        const int st = sharedMem->state;
        const uint32_t epoch = sharedMem->scanEpoch;

        if (st == static_cast<int>(OfflineScannerState::Scanning))
        {
            uint32_t last = lastExecutedEpoch.load(std::memory_order_relaxed);
            if (epoch != last && lastExecutedEpoch.compare_exchange_strong(last, epoch))
            {
                executeScanOnRegisteredClients();
            }
        }
    }

    // UI timer heartbeat: resets 'Done' back to 'Idle' after 5 seconds
    void checkDoneTimeout() noexcept
    {
        if (sharedMem == nullptr) return;

        if (sharedMem->state == static_cast<int>(OfflineScannerState::Done))
        {
            const int64_t nowMs = juce::Time::currentTimeMillis();
            const int64_t doneMs = sharedMem->scanCompleteMs;
            if (nowMs - doneMs >= 5000)
            {
                rockfixAtomicCompareExchange32(&sharedMem->state,
                                               static_cast<int32_t>(OfflineScannerState::Idle),
                                               static_cast<int32_t>(OfflineScannerState::Done));
                localState.store(OfflineScannerState::Idle, std::memory_order_relaxed);
            }
        }
    }

    // -------------------------------------------------------------------------
    // Project Audio Directory Detection (Unicode & Cyrillic Safe, Cached)
    // -------------------------------------------------------------------------
    static juce::File getActiveProjectAudioDirectory()
    {
        static juce::CriticalSection dirLock;
        const juce::ScopedLock sl(dirLock);

        static juce::File cachedDir;
        static int64_t lastCheckMs = 0;
        int64_t now = juce::Time::currentTimeMillis();
        if (now - lastCheckMs < 5000 && cachedDir.isDirectory())
            return cachedDir;

        lastCheckMs = now;

#if JUCE_WINDOWS
        // 1. Cakewalk Sonar Recent File List in Windows Registry (ANSI CP1251 decoded to WideChar)
        HKEY hKeyA = nullptr;
        if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Cakewalk Music Software\\Cakewalk\\Sonar\\Recent File List", 0, KEY_READ, &hKeyA) == ERROR_SUCCESS)
        {
            for (int i = 1; i <= 5; ++i)
            {
                char valName[16];
                snprintf(valName, sizeof(valName), "File%d", i);
                char ansiBuf[MAX_PATH * 2] = { 0 };
                DWORD bufSize = sizeof(ansiBuf);
                DWORD valType = 0;
                if (RegQueryValueExA(hKeyA, valName, nullptr, &valType, (LPBYTE)ansiBuf, &bufSize) == ERROR_SUCCESS)
                {
                    ansiBuf[sizeof(ansiBuf) - 1] = '\0';
                    wchar_t wideBuf[MAX_PATH * 2] = { 0 };
                    int wideLen = MultiByteToWideChar(1251, 0, ansiBuf, -1, wideBuf, MAX_PATH * 2);
                    if (wideLen <= 0)
                        wideLen = MultiByteToWideChar(CP_ACP, 0, ansiBuf, -1, wideBuf, MAX_PATH * 2);

                    if (wideLen > 0)
                    {
                        juce::File cwpFile = juce::File(juce::String(wideBuf));
                        if (cwpFile.existsAsFile())
                        {
                            juce::File audioDir = cwpFile.getParentDirectory().getChildFile("Audio");
                            if (audioDir.isDirectory())
                            {
                                RegCloseKey(hKeyA);
                                cachedDir = audioDir;
                                return audioDir;
                            }
                            if (cwpFile.getParentDirectory().isDirectory())
                            {
                                RegCloseKey(hKeyA);
                                cachedDir = cwpFile.getParentDirectory();
                                return cachedDir;
                            }
                        }
                    }
                }
            }
            RegCloseKey(hKeyA);
        }

        // 1b. Unicode RegQueryValueExW fallback
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Cakewalk Music Software\\Cakewalk\\Sonar\\Recent File List", 0, KEY_READ, &hKey) == ERROR_SUCCESS)
        {
            for (int i = 1; i <= 5; ++i)
            {
                wchar_t valName[16] = { 0 };
                swprintf(valName, 16, L"File%d", i);
                wchar_t pathBuf[MAX_PATH + 64] = { 0 };
                DWORD bufSize = sizeof(pathBuf);
                DWORD valType = 0;
                if (RegQueryValueExW(hKey, valName, nullptr, &valType, (LPBYTE)pathBuf, &bufSize) == ERROR_SUCCESS)
                {
                    pathBuf[MAX_PATH] = L'\0';
                    juce::File cwpFile = juce::File (juce::String (pathBuf));
                    if (cwpFile.existsAsFile())
                    {
                        juce::File audioDir = cwpFile.getParentDirectory().getChildFile("Audio");
                        if (audioDir.isDirectory())
                        {
                            RegCloseKey(hKey);
                            cachedDir = audioDir;
                            return audioDir;
                        }
                        if (cwpFile.getParentDirectory().isDirectory())
                        {
                            RegCloseKey(hKey);
                            cachedDir = cwpFile.getParentDirectory();
                            return cachedDir;
                        }
                    }
                }
            }
            RegCloseKey(hKey);
        }
#endif

        // 2. Fallback: Scan standard DAW project directories
#if JUCE_WINDOWS
        juce::File commonSonar("C:\\Cakewalk Projects");
#else
        juce::Array<juce::File> macCandidates;
        auto home = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
        macCandidates.add(home.getChildFile("Music/Logic"));
        macCandidates.add(home.getChildFile("Documents/REAPER Media"));
        macCandidates.add(home.getChildFile("Documents/Steinberg"));
        macCandidates.add(home.getChildFile("Documents/Studio One/Songs"));
        macCandidates.add(home.getChildFile("Music"));
        for (const auto& baseDir : macCandidates)
        {
            if (!baseDir.isDirectory())
                continue;
            juce::Array<juce::File> subDirs = baseDir.findChildFiles(juce::File::findDirectories, false);
            juce::File newestDir;
            juce::Time newestTime(0);
            for (const auto& d : subDirs)
            {
                auto t = d.getLastModificationTime();
                if (t > newestTime)
                {
                    newestTime = t;
                    newestDir = d;
                }
            }
            if (newestDir.isDirectory())
            {
                juce::File audioDir = newestDir.getChildFile("Audio Files");
                if (!audioDir.isDirectory())
                    audioDir = newestDir.getChildFile("Audio");
                if (audioDir.isDirectory())
                {
                    cachedDir = audioDir;
                    return audioDir;
                }
                if (!newestDir.findChildFiles(juce::File::findFiles, false, "*.wav").isEmpty())
                {
                    cachedDir = newestDir;
                    return newestDir;
                }
            }
        }
        juce::File commonSonar;
#endif
        if (commonSonar.isDirectory())
        {
            juce::Array<juce::File> subDirs = commonSonar.findChildFiles(juce::File::findDirectories, false);
            juce::File newestDir;
            juce::Time newestTime(0);
            for (const auto& d : subDirs)
            {
                auto t = d.getLastModificationTime();
                if (t > newestTime)
                {
                    newestTime = t;
                    newestDir = d;
                }
            }
            if (newestDir.isDirectory())
            {
                juce::File audioDir = newestDir.getChildFile("Audio");
                if (audioDir.isDirectory())
                {
                    cachedDir = audioDir;
                    return audioDir;
                }
                cachedDir = newestDir;
                return newestDir;
            }
        }

        return juce::File();
    }

    // -------------------------------------------------------------------------
    // Project WAV File Search & Matching Engine
    // -------------------------------------------------------------------------
    static juce::File findBestWavFileForTrack(
        const juce::File& audioDir,
        PluginSuiteType type,
        int subMode,
        int rhythmTrackMode,
        const juce::String& trackName,
        const juce::StringArray& claimedFileNames)
    {
        if (! audioDir.isDirectory())
            return juce::File();

        // Non-recursive listing: DAW audio files reside directly in project Audio folder
        juce::Array<juce::File> wavFiles = audioDir.findChildFiles(juce::File::findFiles, false, "*.wav");
        if (wavFiles.isEmpty())
            return juce::File();

        juce::StringArray primaryKeywords;
        juce::StringArray secondaryKeywords;
        juce::StringArray rejectKeywords;

        rejectKeywords.add("render");
        rejectKeywords.add("freeze");
        rejectKeywords.add("tmp");
        rejectKeywords.add("preview");

        if (type == PluginSuiteType::DrumFIX)
        {
            switch (subMode)
            {
                case 0: // Kick
                    primaryKeywords.add("kick"); primaryKeywords.add("бочка");
                    secondaryKeywords.add("in"); secondaryKeywords.add("mic");
                    break;
                case 1: // Snare
                    primaryKeywords.add("snare"); primaryKeywords.add("малый"); primaryKeywords.add("снэр"); primaryKeywords.add("снер");
                    secondaryKeywords.add("up"); secondaryKeywords.add("top");
                    break;
                case 2: // Toms
                    primaryKeywords.add("tom"); primaryKeywords.add("том");
                    break;
                case 3: // Hi-Hat
                    primaryKeywords.add("hihat"); primaryKeywords.add("hi-hat"); primaryKeywords.add("hat"); primaryKeywords.add("хэт");
                    break;
                case 4: // Overheads
                    primaryKeywords.add("overhead"); primaryKeywords.add("over"); primaryKeywords.add("оверхед");
                    break;
                case 5: // Room
                    primaryKeywords.add("room"); primaryKeywords.add("рум"); primaryKeywords.add("ambience");
                    break;
                default:
                    break;
            }
        }
        else if (type == PluginSuiteType::GuitarFIX)
        {
            switch (subMode)
            {
                case 0: // Bass
                    primaryKeywords.add("bass"); primaryKeywords.add("бас"); primaryKeywords.add("bassdi");
                    secondaryKeywords.add("di");
                    break;
                case 1: // Acoustic Guitar
                    primaryKeywords.add("acoust"); primaryKeywords.add("акустик"); primaryKeywords.add("ac_gtr");
                    break;
                case 2: // Rhythm Distortion
                    primaryKeywords.add("elecgtr"); primaryKeywords.add("guitar"); primaryKeywords.add("gtr"); primaryKeywords.add("rhy"); primaryKeywords.add("rhythm"); primaryKeywords.add("дисторшн");
                    if (rhythmTrackMode == 1) // Left
                    {
                        secondaryKeywords.add("left"); secondaryKeywords.add("_l_"); secondaryKeywords.add("_l."); secondaryKeywords.add("-l-"); secondaryKeywords.add(" 1"); secondaryKeywords.add("_1");
                    }
                    else if (rhythmTrackMode == 2) // Right / Double-track
                    {
                        secondaryKeywords.add("dt"); secondaryKeywords.add("right"); secondaryKeywords.add("_r_"); secondaryKeywords.add("_r."); secondaryKeywords.add("-r-"); secondaryKeywords.add("double"); secondaryKeywords.add(" 2"); secondaryKeywords.add("_2");
                    }
                    break;
                case 3: // Lead Distortion
                    primaryKeywords.add("lead"); primaryKeywords.add("соло"); primaryKeywords.add("solo");
                    break;
                default:
                    break;
            }
        }
        else if (type == PluginSuiteType::OthersFIX)
        {
            switch (subMode)
            {
                case 0: // Piano
                    primaryKeywords.add("piano"); primaryKeywords.add("пианино"); primaryKeywords.add("рояль"); primaryKeywords.add("keys"); primaryKeywords.add("клавиш");
                    break;
                case 1: // Organ
                    primaryKeywords.add("organ"); primaryKeywords.add("орган"); primaryKeywords.add("b3");
                    break;
                case 2: // Strings
                    primaryKeywords.add("string"); primaryKeywords.add("скрипк"); primaryKeywords.add("струн"); primaryKeywords.add("viol"); primaryKeywords.add("cello");
                    break;
                case 3: // Synth Pad
                    primaryKeywords.add("pad"); primaryKeywords.add("пэд"); primaryKeywords.add("synth"); primaryKeywords.add("синтез");
                    break;
                case 4: // Synth Lead
                    primaryKeywords.add("synth"); primaryKeywords.add("lead"); primaryKeywords.add("соло"); primaryKeywords.add("синтез");
                    break;
                default:
                    primaryKeywords.add("synth"); primaryKeywords.add("keys"); primaryKeywords.add("piano");
                    break;
            }
        }

        juce::File bestFile;
        float bestScore = -1.0f;

        for (const auto& file : wavFiles)
        {
            juce::String filename = file.getFileNameWithoutExtension().toLowerCase();
            juce::String fullFileName = file.getFileName();
            bool alreadyClaimed = claimedFileNames.contains(fullFileName);

            float score = 0.0f;

            // Reject keywords
            for (const auto& rj : rejectKeywords)
            {
                if (filename.containsIgnoreCase(rj))
                    score -= 100.0f;
            }

            // Direct track name matching (highest confidence)
            if (trackName.isNotEmpty())
            {
                juce::String cleanTrack = trackName.toLowerCase().trim();
                if (filename.startsWithIgnoreCase(cleanTrack))
                    score += 150.0f;
                else if (filename.containsIgnoreCase(cleanTrack))
                    score += 100.0f;

                juce::String trackPrefix = cleanTrack.initialSectionContainingOnly("0123456789_");
                if (trackPrefix.isNotEmpty() && filename.startsWithIgnoreCase(trackPrefix))
                    score += 80.0f;
            }

            // Instrument keywords
            for (const auto& kw : primaryKeywords)
            {
                if (filename.containsIgnoreCase(kw))
                {
                    score += 60.0f;
                    break;
                }
            }

            for (const auto& skw : secondaryKeywords)
            {
                if (filename.containsIgnoreCase(skw))
                {
                    score += 30.0f;
                }
            }

            // Safe short keyword matching with word boundaries
            if (type == PluginSuiteType::DrumFIX)
            {
                if (subMode == 0 && (filename.contains("_bd_") || filename.contains("-bd-") || filename.contains(" bd ") || filename.startsWith("bd_") || filename.startsWith("bd-")))
                    score += 40.0f;
                if (subMode == 1 && (filename.contains("_sd_") || filename.contains("-sd-") || filename.contains(" sd ") || filename.startsWith("sd_") || filename.startsWith("sd-")))
                    score += 40.0f;
                if (subMode == 4 && (filename.contains("_oh_") || filename.contains("-oh-") || filename.contains(" oh ") || filename.startsWith("oh_") || filename.startsWith("oh-")))
                    score += 40.0f;

                // Specific exclusions: Snare must NEVER match BassDI
                if (subMode == 1 && filename.containsIgnoreCase("bass"))
                    score -= 100.0f;
                // Kick must NEVER match Snare
                if (subMode == 0 && filename.containsIgnoreCase("snare"))
                    score -= 100.0f;

                // Tom digit matching
                if (subMode == 2 && trackName.isNotEmpty())
                {
                    for (juce::juce_wchar d : { '1', '2', '3', '4' })
                    {
                        if (trackName.containsChar(d) && filename.containsChar(d))
                            score += 50.0f;
                    }
                }
            }
            else if (type == PluginSuiteType::GuitarFIX)
            {
                if (subMode == 2)
                {
                    if (rhythmTrackMode == 1 && (filename.containsIgnoreCase("dt") || filename.containsIgnoreCase("right")))
                        score -= 80.0f;
                    if (rhythmTrackMode == 2 && (filename.containsIgnoreCase("dt") || filename.containsIgnoreCase("right") || filename.containsIgnoreCase("double")))
                        score += 80.0f;
                }
            }

            // Multi-instance claim penalty: if another instance already claimed this file, prefer siblings
            if (alreadyClaimed)
                score -= 70.0f;

            // Prefer substantial files (> 2 MB)
            if (file.getSize() > 2 * 1024 * 1024)
                score += 10.0f;

            if (score > bestScore && score > 20.0f)
            {
                bestScore = score;
                bestFile = file;
            }
        }

        return bestFile;
    }

    // -------------------------------------------------------------------------
    // Offline WAV File Reader and 95th Percentile Peak Calculator
    // -------------------------------------------------------------------------
    static bool scanAudioFileOffline(
        const juce::File& file,
        PluginSuiteType type,
        int subMode,
        float& outDetectedPeakDb)
    {
        if (! file.existsAsFile())
            return false;

        try
        {
            juce::AudioFormatManager formatMgr;
            formatMgr.registerBasicFormats();

            std::unique_ptr<juce::AudioFormatReader> reader(formatMgr.createReaderFor(file));
            if (reader == nullptr || reader->lengthInSamples <= 0)
                return false;

            const int numChannels = std::max(1, static_cast<int>(reader->numChannels));
            const float sampleRate = (reader->sampleRate > 8000.0) ? static_cast<float>(reader->sampleRate) : 44100.0f;

            FastBandpassFilter filter;
            configureFilterForInstrument(filter, type, subMode, sampleRate);

            const int chunkSize = 8192;
            juce::AudioBuffer<float> chunkBuffer(numChannels, chunkSize);

            std::vector<float> activePeaks;
            activePeaks.reserve(8192);

            float globalMaxMag = 0.0f;
            // Scan up to 60 seconds of audio for instant, rock-solid response (< 50 ms)
            int64_t maxSamplesToScan = std::min<int64_t>(reader->lengthInSamples, static_cast<int64_t>(sampleRate * 60.0f));
            int64_t remaining = maxSamplesToScan;
            int64_t readPos = 0;

            while (remaining > 0)
            {
                int toRead = static_cast<int>(std::min<int64_t>(chunkSize, remaining));
                if (! reader->read(&chunkBuffer, 0, toRead, readPos, true, true))
                    break;

                for (int b = 0; b < toRead; b += 512)
                {
                    int curBlock = std::min(512, toRead - b);
                    float blockRawMax = 0.0f;
                    float blockFilteredMax = 0.0f;

                    for (int ch = 0; ch < numChannels; ++ch)
                    {
                        const float* chData = chunkBuffer.getReadPointer(ch, b);
                        if (chData == nullptr) continue;

                        for (int s = 0; s < curBlock; ++s)
                        {
                            float raw = chData[s];
                            float absRaw = std::abs(raw);
                            if (absRaw > blockRawMax)
                                blockRawMax = absRaw;

                            float flt = filter.process(raw);
                            float absFlt = std::abs(flt);
                            if (absFlt > blockFilteredMax)
                                blockFilteredMax = absFlt;
                        }
                    }

                    if (blockRawMax > globalMaxMag)
                        globalMaxMag = blockRawMax;

                    float rawDb = (blockRawMax > 1.0e-5f) ? (20.0f * std::log10(blockRawMax)) : -100.0f;
                    float fltDb = (blockFilteredMax > 1.0e-5f) ? (20.0f * std::log10(blockFilteredMax)) : -100.0f;

                    // Bleed rejection filter gate:
                    if (fltDb > -45.0f || rawDb > -35.0f)
                    {
                        if (activePeaks.size() < 16384)
                            activePeaks.push_back(rawDb);
                    }
                }

                readPos += toRead;
                remaining -= toRead;
            }

            if (! activePeaks.empty())
            {
                std::sort(activePeaks.begin(), activePeaks.end());
                const size_t idx = static_cast<size_t>(activePeaks.size() * 0.95f);
                outDetectedPeakDb = activePeaks[std::min(idx, activePeaks.size() - 1)];
                return true;
            }

            if (globalMaxMag > 1.0e-4f)
            {
                outDetectedPeakDb = 20.0f * std::log10(globalMaxMag);
                return true;
            }
        }
        catch (...)
        {
            return false;
        }

        outDetectedPeakDb = -18.0f;
        return false;
    }

    // -------------------------------------------------------------------------
    // Universal Track Analyzer (Zero-Playback Disk WAV + Live Stream Prioritization)
    // -------------------------------------------------------------------------
    static void analyzeTrackOffline(
        PluginSuiteType type,
        int subMode,
        int rhythmTrackMode,
        const juce::String& trackName,
        const float* const* channelData,
        int numChannels,
        int numSamples,
        float sampleRate,
        int activeTomsCount,
        float& outDetectedPeakDb,
        float& outTargetPeakDb,
        float& outCalculatedTrimDb,
        uint32_t instanceId = 0)
    {
        outTargetPeakDb = getSuiteTargetPeakDb(type, subMode, activeTomsCount);

        // 1. FIRST PRIORITY: Scan project WAV file from disk
        // Offline file scan provides deterministic, whole-track 95th-percentile peak
        // that NEVER fluctuates based on current playhead position or momentary loudness!
        juce::File audioDir = getActiveProjectAudioDirectory();
        juce::StringArray claimedFiles = getInstance().getClaimedFiles();

        juce::File wavFile = findBestWavFileForTrack(audioDir, type, subMode, rhythmTrackMode, trackName, claimedFiles);

        bool scanSuccess = false;
        if (wavFile.existsAsFile())
        {
            scanSuccess = scanAudioFileOffline(wavFile, type, subMode, outDetectedPeakDb);
            if (scanSuccess)
            {
                getInstance().recordClaimedFile(instanceId, wavFile.getFileName());
                outCalculatedTrimDb = std::clamp(outTargetPeakDb - outDetectedPeakDb, -18.0f, +18.0f);
                return;
            }
        }

        // 2. FALLBACK ONLY: If no audio file exists on disk (e.g. virtual synth, live MIDI, or unsaved session)
        // Fall back to analyzing live audio buffer
        analyzeBufferOffline(channelData, numChannels, numSamples, sampleRate, type, subMode, activeTomsCount,
                             outDetectedPeakDb, outTargetPeakDb, outCalculatedTrimDb);
    }

    // Helper for plugins to analyze a memory buffer of raw float samples and compute 95th percentile peak
    static void analyzeBufferOffline(const float* const* channelData, int numChannels, int numSamples,
                                     float sampleRate, PluginSuiteType type, int subMode, int activeTomsCount,
                                     float& outDetectedPeakDb, float& outTargetPeakDb, float& outCalculatedTrimDb)
    {
        outTargetPeakDb = getSuiteTargetPeakDb(type, subMode, activeTomsCount);

        if (channelData == nullptr || numChannels <= 0 || numSamples < 128)
        {
            outDetectedPeakDb = -18.0f;
            outCalculatedTrimDb = std::clamp(outTargetPeakDb - outDetectedPeakDb, -18.0f, +18.0f);
            return;
        }

        FastBandpassFilter filter;
        configureFilterForInstrument(filter, type, subMode, sampleRate);

        const int blockSize = 512;
        std::vector<float> activeBlockPeaks;
        activeBlockPeaks.reserve(static_cast<size_t>(numSamples / blockSize + 4));

        float globalMaxMag = 0.0f;

        for (int i = 0; i < numSamples; i += blockSize)
        {
            const int currentBlock = std::min(blockSize, numSamples - i);
            float blockRawMax = 0.0f;
            float blockFilteredMax = 0.0f;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float* chPtr = channelData[ch];
                if (chPtr == nullptr) continue;

                for (int s = 0; s < currentBlock; ++s)
                {
                    float raw = chPtr[i + s];
                    float absRaw = std::abs(raw);
                    if (absRaw > blockRawMax)
                        blockRawMax = absRaw;

                    float flt = filter.process(raw);
                    float absFlt = std::abs(flt);
                    if (absFlt > blockFilteredMax)
                        blockFilteredMax = absFlt;
                }
            }

            if (blockRawMax > globalMaxMag)
                globalMaxMag = blockRawMax;

            float rawDb = (blockRawMax > 1.0e-5f) ? (20.0f * std::log10(blockRawMax)) : -100.0f;
            float fltDb = (blockFilteredMax > 1.0e-5f) ? (20.0f * std::log10(blockFilteredMax)) : -100.0f;

            if (fltDb > -45.0f || rawDb > -35.0f)
            {
                activeBlockPeaks.push_back(rawDb);
            }
        }

        if (activeBlockPeaks.empty())
        {
            if (globalMaxMag > 1.0e-4f)
                outDetectedPeakDb = 20.0f * std::log10(globalMaxMag);
            else
                outDetectedPeakDb = -18.0f; // Nominal fallback when completely silent
        }
        else
        {
            std::sort(activeBlockPeaks.begin(), activeBlockPeaks.end());
            const size_t idx = static_cast<size_t>(activeBlockPeaks.size() * 0.95f);
            outDetectedPeakDb = activeBlockPeaks[std::min(idx, activeBlockPeaks.size() - 1)];
        }

        outCalculatedTrimDb = std::clamp(outTargetPeakDb - outDetectedPeakDb, -18.0f, +18.0f);
    }

private:
    class ScanWorkerThread : public juce::Thread
    {
    public:
        ScanWorkerThread(InterPluginOfflineScanner& owner)
            : juce::Thread("AsanovOfflineScannerThread"), ownerRef(owner) {}

        ~ScanWorkerThread() override
        {
            if (isThreadRunning())
            {
                signalThreadShouldExit();
                waitForThreadToExit(50);
            }
        }

        void run() override
        {
            ownerRef.runInternalScan();
        }

    private:
        InterPluginOfflineScanner& ownerRef;
    };

    void runInternalScan()
    {
        const int64_t startTime = juce::Time::currentTimeMillis();

        if (sharedMem != nullptr)
        {
            rockfixAtomicExchange32(&sharedMem->totalCalibrated, 0);
            for (int i = 0; i < SharedOfflineMemory::MaxTracks; ++i)
                sharedMem->slots[i].claimedFile[0] = '\0';

            rockfixAtomicExchange32(&sharedMem->state, static_cast<int32_t>(OfflineScannerState::Scanning));
            rockfixAtomicIncrementU32(&sharedMem->scanEpoch);
            sharedMem->scanTriggerMs = startTime;
        }
        localState.store(OfflineScannerState::Scanning, std::memory_order_release);

        // ---------------------------------------------------------------------
        // STAGE A: PhaseFIX Instant Multi-Mic Phase Alignment (0.1-0.3 sec)
        // ---------------------------------------------------------------------
        InterPluginPhaseHub::getInstance().executePhaseSync();
        juce::Thread::sleep(180); // Wait for Phase nodes to commit delay & polarity

        // ---------------------------------------------------------------------
        // STAGE B: MasterFIX Ecosystem Input Trim Calibration (0.2-0.5 sec)
        // ---------------------------------------------------------------------
#if JUCE_WINDOWS
        if (hScanEvent != nullptr)
            SetEvent(hScanEvent);
#endif

        // Also execute local clients immediately
        checkAndPerformScanIfNeeded();

        // Give all plugin instances across the DAW project time to analyze audio files and commit trim
        juce::Thread::sleep(450);

#if JUCE_WINDOWS
        if (hScanEvent != nullptr)
            ResetEvent(hScanEvent);
#endif

        const int64_t endTime = juce::Time::currentTimeMillis();
        int finalCount = 0;
        if (sharedMem != nullptr)
        {
            finalCount = sharedMem->totalCalibrated;
            sharedMem->scanCompleteMs = endTime;
            rockfixAtomicExchange32(&sharedMem->state, static_cast<int32_t>(OfflineScannerState::Done));
        }

        localCalibratedCount.store(finalCount, std::memory_order_release);
        localState.store(OfflineScannerState::Done, std::memory_order_release);
    }

    void executeScanOnRegisteredClients()
    {
        juce::Array<IOfflineScanClient*> currentClients;
        {
            const juce::ScopedLock sl(clientLock);
            currentClients = clients;
        }

        int localCalibrated = 0;

        for (auto* client : currentClients)
        {
            if (client == nullptr) continue;

            if (client->getPluginType() == PluginSuiteType::MasterFIX)
                continue;

            float detectedPeak = -18.0f;
            float targetPeak = -10.0f;
            float calculatedTrim = 0.0f;

            client->executeOfflineAnalysis(detectedPeak, targetPeak, calculatedTrim);
            client->applyOfflineTrim(calculatedTrim);
            localCalibrated++;

            if (sharedMem != nullptr)
            {
                uint32_t id = client->getOfflineInstanceId();
                for (int s = 0; s < SharedOfflineMemory::MaxTracks; ++s)
                {
                    if (sharedMem->slots[s].instanceId == id)
                    {
                        sharedMem->slots[s].detectedPeakDb = detectedPeak;
                        sharedMem->slots[s].targetPeakDb = targetPeak;
                        sharedMem->slots[s].calculatedTrimDb = calculatedTrim;
                        sharedMem->slots[s].status = 2; // Done
                        break;
                    }
                }
            }
        }

        if (sharedMem != nullptr && localCalibrated > 0)
        {
            rockfixAtomicAdd32(&sharedMem->totalCalibrated, static_cast<int32_t>(localCalibrated));
        }
    }

    void registerClientInSharedMem(IOfflineScanClient* c)
    {
        if (sharedMem == nullptr || c == nullptr) return;
        uint32_t id = c->getOfflineInstanceId();
        if (id == 0) return;

        // Check if already registered
        for (int i = 0; i < SharedOfflineMemory::MaxTracks; ++i)
        {
            if (sharedMem->slots[i].instanceId == id)
            {
                sharedMem->slots[i].pluginType = static_cast<int>(c->getPluginType());
                sharedMem->slots[i].subMode = c->getSubMode();
                sharedMem->slots[i].rhythmTrackMode = c->getRhythmTrackMode();
                sharedMem->slots[i].targetPeakDb = getSuiteTargetPeakDb(c->getPluginType(), c->getSubMode());
                auto name = c->getTrackDisplayName();
                name.copyToUTF8(const_cast<char*>(sharedMem->slots[i].trackName), sizeof(sharedMem->slots[i].trackName) - 1);
                sharedMem->slots[i].trackName[sizeof(sharedMem->slots[i].trackName) - 1] = '\0';
                return;
            }
        }

        // Find empty slot
        for (int i = 0; i < SharedOfflineMemory::MaxTracks; ++i)
        {
            if (rockfixAtomicCompareExchangeU32(&sharedMem->slots[i].instanceId, id, 0u) == 0u)
            {
                sharedMem->slots[i].pluginType = static_cast<int>(c->getPluginType());
                sharedMem->slots[i].subMode = c->getSubMode();
                sharedMem->slots[i].rhythmTrackMode = c->getRhythmTrackMode();
                sharedMem->slots[i].targetPeakDb = getSuiteTargetPeakDb(c->getPluginType(), c->getSubMode());
                sharedMem->slots[i].detectedPeakDb = -99.0f;
                sharedMem->slots[i].calculatedTrimDb = 0.0f;
                sharedMem->slots[i].status = 0;
                sharedMem->slots[i].claimedFile[0] = '\0';
                auto name = c->getTrackDisplayName();
                name.copyToUTF8(const_cast<char*>(sharedMem->slots[i].trackName), sizeof(sharedMem->slots[i].trackName) - 1);
                sharedMem->slots[i].trackName[sizeof(sharedMem->slots[i].trackName) - 1] = '\0';
                rockfixAtomicIncrement32(&sharedMem->totalRegistered);
                break;
            }
        }
    }

    void unregisterClientInSharedMem(IOfflineScanClient* c)
    {
        if (sharedMem == nullptr || c == nullptr) return;
        uint32_t id = c->getOfflineInstanceId();
        if (id == 0) return;

        for (int i = 0; i < SharedOfflineMemory::MaxTracks; ++i)
        {
            if (sharedMem->slots[i].instanceId == id)
            {
                rockfixAtomicExchangeU32(&sharedMem->slots[i].instanceId, 0u);
                rockfixAtomicDecrement32(&sharedMem->totalRegistered);
                sharedMem->slots[i].trackName[0] = '\0';
                sharedMem->slots[i].claimedFile[0] = '\0';
                break;
            }
        }
    }

    void shutdownThreads()
    {
        if (backgroundWorker != nullptr)
        {
            if (backgroundWorker->isThreadRunning())
            {
                backgroundWorker->signalThreadShouldExit();
                backgroundWorker->stopThread(100);
            }
            backgroundWorker.reset();
        }
    }

    InterPluginOfflineScanner()
    {
        initSharedMemory();
    }

    ~InterPluginOfflineScanner()
    {
        shutdownThreads();
        cleanupSharedMemory();
    }

    void initSharedMemory()
    {
#if JUCE_WINDOWS
        DWORD pid = GetCurrentProcessId();
        std::string eventName = "Local\\Asanov_Suite_OfflineScanEvent_V7_" + std::to_string(pid);
        hScanEvent = CreateEventA(nullptr, TRUE, FALSE, eventName.c_str());
#endif
        constexpr size_t sharedSize = 65536; // Fixed 64 KB page-aligned
        bool isFirst = false;
        void* pView = shmRegion.openOrCreate("Local\\Asanov_Suite_OfflineScan_V7_", "os7", sharedSize, isFirst);
        if (pView != nullptr)
        {
            sharedMem = static_cast<SharedOfflineMemory*>(pView);
            if (isFirst || sharedMem->magic != SharedOfflineMemory::MagicHeader)
            {
                std::memset(sharedMem, 0, sizeof(SharedOfflineMemory));
                sharedMem->magic = SharedOfflineMemory::MagicHeader;
                sharedMem->state = static_cast<int>(OfflineScannerState::Idle);
            }
            return;
        }
        localFallback = std::make_unique<SharedOfflineMemory>();
        sharedMem = localFallback.get();
        std::memset(sharedMem, 0, sizeof(SharedOfflineMemory));
        sharedMem->magic = SharedOfflineMemory::MagicHeader;
        sharedMem->state = static_cast<int>(OfflineScannerState::Idle);
    }

    void cleanupSharedMemory()
    {
#if JUCE_WINDOWS
        if (hScanEvent != nullptr)
        {
            CloseHandle(hScanEvent);
            hScanEvent = nullptr;
        }
#endif
        if (sharedMem != nullptr && sharedMem != localFallback.get())
        {
            shmRegion.close();
            sharedMem = nullptr;
        }
        localFallback.reset();
    }

    juce::CriticalSection clientLock;
    juce::Array<IOfflineScanClient*> clients;

    std::atomic<OfflineScannerState> localState { OfflineScannerState::Idle };
    std::atomic<uint32_t> localScanEpoch { 0 };
    std::atomic<int> localCalibratedCount { 0 };
    std::atomic<uint32_t> lastExecutedEpoch { 0 };

    RockFixSharedMemoryRegion shmRegion;
#if JUCE_WINDOWS
    HANDLE hScanEvent { nullptr };
#endif
    SharedOfflineMemory* sharedMem { nullptr };
    std::unique_ptr<SharedOfflineMemory> localFallback;

    std::unique_ptr<ScanWorkerThread> backgroundWorker;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InterPluginOfflineScanner)
};

} // namespace AsanovSound
