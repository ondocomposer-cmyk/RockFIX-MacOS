#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>

#include "SubPlugins/KickFixer/PluginProcessor.h"
#include "SubPlugins/SnareFix/PluginProcessor.h"
#include "SubPlugins/HatFix/PluginProcessor.h"
#include "SubPlugins/OverFix/PluginProcessor.h"
#include "SubPlugins/RoomFix/PluginProcessor.h"
#include "SubPlugins/TomFix/PluginProcessor.h"
#include "SubPlugins/DrumBusFix/PluginProcessor.h"
#include "Common/SnapshotBalanceManager.h"
#include "Common/InterPluginGlobalHub.h"
#include "Common/InterPluginOfflineScanner.h"
#include "Common/TrackNameAutoRouter.h"
#include "Common/RingBufferDelay.h"
#include "Common/InterPluginPhaseHub.h"
#include "Common/InstanceHistoryManager.h"

namespace DrumFixContainer
{

enum class SubPluginSlot : int
{
    Kick = 0,
    Snare = 1,
    Toms = 2,
    HiHat = 3,
    Overheads = 4,
    Room = 5,
    DrumBus = 6,
    Count = 7
};

class DrumFixContainerAudioProcessor : public juce::AudioProcessor,
                                       public juce::AudioProcessorValueTreeState::Listener,
                                       public juce::ValueTree::Listener,
                                       public AsanovSound::IOfflineScanClient,
                                       public AsanovSound::IPhaseSyncClient,
                                       private juce::AsyncUpdater
{
public:
    DrumFixContainerAudioProcessor();
    ~DrumFixContainerAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    void updateTrackProperties(const TrackProperties& properties) override;

    // APVTS Listener for host automation isolation
    void parameterChanged(const juce::String& parameterID, float newValue) override;

    // ValueTree::Listener for detecting parameter tweaks in sub-plugins
    void valueTreePropertyChanged(juce::ValueTree& treeWhosePropertyHasChanged, const juce::Identifier& property) override;
    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&) override {}
    void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int) override {}
    void valueTreeChildOrderChanged(juce::ValueTree&, int, int) override {}
    void valueTreeParentChanged(juce::ValueTree&) override {}

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "RockFIX Drum"; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Slot & Track Configuration Management
    int getActiveSlot() const noexcept { return activeSlot.load(std::memory_order_relaxed); }
    void setActiveSlot(int slotIndex, bool notifyHost = false);
    bool isConfigured() const noexcept { return isTrackConfigured.load(std::memory_order_relaxed); }
    void setConfigured(bool configured) noexcept { isTrackConfigured.store(configured, std::memory_order_relaxed); historyManager.markDirty(); }

    // Per-instance 3-step Undo/Redo history
    void markHistoryDirty() noexcept { historyManager.markDirty(); }
    void flushHistoryPending() { historyManager.flushPendingChange(); }
    bool performUndo() { return historyManager.undo(); }
    bool performRedo() { return historyManager.redo(); }
    bool canUndo() const noexcept { return historyManager.canUndo(); }
    bool canRedo() const noexcept { return historyManager.canRedo(); }
    int getUndoCount() const noexcept { return historyManager.getUndoCount(); }
    int getRedoCount() const noexcept { return historyManager.getRedoCount(); }

    juce::AudioProcessor* getActiveSubProcessor();
    juce::AudioProcessor* getSubProcessor(int slotIndex);

    // Host APVTS
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Input Trim & Calibration API
    float getCurrentTrimDb() const noexcept { return currentTrimDb.load(std::memory_order_relaxed); }
    void setCalibratedTrimDb(float deltaDb);
    static float getTargetPeakDb(int slot) noexcept;

    // Global Kit Preset Management
    void broadcastPresetToSession(int presetIndex);
    void applyKitPreset(int presetIndex);
    void saveCustomPreset();
    void loadCustomPreset();
    void saveCustomPresetState();
    void restoreCustomPresetState();
    bool hasSavedCustomPresetState() const noexcept { return hasCustomSubPluginStates.load(std::memory_order_relaxed); }
    bool saveNamedPreset(const juce::String& name);
    bool loadNamedPreset(const juce::String& name);
    void checkAndApplyGlobalPreset();
    void applyGenreSnapshot(int genreIndex);
    static bool isTimbralParameter(const juce::String& paramId) noexcept;
    std::atomic<bool> isUserModified { false };
    std::atomic<bool> isApplyingGlobalSnapshot { false };
    std::atomic<bool> hasCustomSubPluginStates { false };
    juce::CriticalSection customStateLock;
    std::array<juce::MemoryBlock, 7> customSubPluginStates;
    uint32_t globalHubInstanceId { 0 };
    std::atomic<uint32_t> lastSeenGlobalSnapshotEpoch { 0 };
    std::atomic<bool> hasMonoRoutingError { false };
    std::atomic<bool> hasInputOverload { false };
    std::atomic<bool> isTrackCalibrated { false };
    int inputOverloadHoldSamples { 0 };
    int globalHubHeartbeatCounter { 0 };

    std::atomic<bool> hasManualModuleSelection { false };
    std::atomic<bool> hasAutoRoutedOnce { false };
    std::atomic<bool> isAutoRoutingInProgress { false };
    juce::String lastAutoRoutedTrackName;
    juce::String autoRoutedModuleNameRus;
    juce::String autoRoutedModuleNameEng;
    std::atomic<int64_t> autoRoutedTimestampMs { 0 };
    std::shared_ptr<std::atomic<bool>> aliveToken = std::make_shared<std::atomic<bool>>(true);

    int getCurrentPresetIndex() const noexcept { return currentPresetIndex.load(std::memory_order_relaxed); }
    void setCurrentPresetIndex(int idx) noexcept { currentPresetIndex.store(idx, std::memory_order_relaxed); }
    const juce::String& getCurrentPresetName() const noexcept { return currentPresetName; }
    void setCurrentPresetName(const juce::String& name) { currentPresetName = name; }

    int getActiveTab(int slot) const noexcept { return (slot >= 0 && slot < 7) ? activeTabPerSlot[(size_t)slot] : 0; }
    void setActiveTab(int slot, int tab) noexcept { if (slot >= 0 && slot < 7) activeTabPerSlot[(size_t)slot] = tab; }
    uint32_t lastAppliedPresetEpoch = 0;
    std::atomic<bool> isApplyingPreset { false };
    std::atomic<int64_t> lastPresetAppliedTimeMs { 0 };

    // Toms Multi-Tracking Group Balancer API
    void updateTomRegistration();
    bool isRegisteredAsTom = false;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> tomsGroupTrimSmoothed;

    // Kick Inter-Plugin Sidechain Registration API
    void updateKickRegistration();
    bool isRegisteredAsKick = false;

    // Snare Inter-Plugin Sidechain Registration API
    void updateSnareRegistration();
    bool isRegisteredAsSnare = false;

    std::atomic<float> pendingTrimToNotifyHost { 0.0f };
    std::atomic<bool> hasPendingTrimToNotify { false };
    void handleAsyncUpdate() override;

    // Snapshot Balance Hit Detector
    AsanovSound::HitDetector hitDetector;
    AsanovSound::HitDetector& getHitDetector() noexcept { return hitDetector; }
    void resetHitDetector() noexcept { hitDetector.reset(); }

    // IOfflineScanClient implementation
    uint32_t getOfflineInstanceId() const override { return instanceUniqueId; }
    AsanovSound::PluginSuiteType getPluginType() const override { return AsanovSound::PluginSuiteType::DrumFIX; }
    int getSubMode() const override { return getActiveSlot(); }
    juce::String getTrackDisplayName() const override;
    juce::String getDawTrackName() const override { return currentTrackName; }
    void executeOfflineAnalysis(float& outDetectedPeakDb, float& outTargetPeakDb, float& outCalculatedTrimDb) override;
    void applyOfflineTrim(float calculatedTrimDb) override;

    // IPhaseSyncClient implementation
    uint32_t getPhaseInstanceId() const override { return instanceUniqueId; }
    AsanovSound::PhaseRole getPhaseRole() const override;
    AsanovSound::PhaseNodeOrigin getPhaseOrigin() const override { return AsanovSound::PhaseNodeOrigin::EmbeddedDrumFix; }
    bool isPreferredOverheadsRef() const override;
    juce::String getPhaseTrackName() const override { return currentTrackName; }
    double getPhaseSampleRate() const override { return currentSampleRate; }
    void captureAudioWindow(std::vector<float>& outBuffer, double& outSampleRate) override;
    void applyPhaseCorrection(float delaySamples, float delayMs, bool invertPolarity, float correlationScore) override;
    void setPhaseBypassedByExternal(bool bypassed) override;

    // Embedded PhaseAlign Engine getters & helpers
    juce::String getPhaseStatusText(bool isEn) const;
    void resetEmbeddedPhase() noexcept;
    bool isPhaseSynced() const noexcept { return hasPhaseBeenSynced.load(std::memory_order_relaxed); }
    float getEmbeddedPhaseDelayMs() const noexcept { return embeddedPhaseDelayMs.load(std::memory_order_relaxed); }
    bool getEmbeddedPhaseInvert() const noexcept { return embeddedPhaseInvert.load(std::memory_order_relaxed); }
    bool isPhaseBypassedByExternal() const noexcept { return phaseBypassedByExternal.load(std::memory_order_relaxed); }

private:
    juce::String currentTrackName;
    uint32_t instanceUniqueId { 0 };
    static constexpr int HistoryLength = 65536;
    std::vector<float> historyL;
    std::vector<float> historyR;
    std::atomic<int> historyWritePos { 0 };
    struct SimpleBiquad
    {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
        float a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;

        void reset() noexcept
        {
            z1 = 0.0f;
            z2 = 0.0f;
        }

        void setBandPass(double sampleRate, float frequency, float q) noexcept
        {
            if (sampleRate <= 0.0) sampleRate = 44100.0;
            frequency = juce::jlimit(20.0f, (float)(sampleRate * 0.49), frequency);
            q = juce::jmax(0.1f, q);

            const double w0 = 2.0 * juce::MathConstants<double>::pi * (frequency / sampleRate);
            const double sinW0 = std::sin(w0);
            const double cosW0 = std::cos(w0);
            const double alpha = sinW0 / (2.0 * q);

            const double b0_d = alpha;
            const double b1_d = 0.0;
            const double b2_d = -alpha;
            const double a0_d = 1.0 + alpha;
            const double a1_d = -2.0 * cosW0;
            const double a2_d = 1.0 - alpha;

            const double invA0 = 1.0 / a0_d;
            b0 = (float)(b0_d * invA0);
            b1 = (float)(b1_d * invA0);
            b2 = (float)(b2_d * invA0);
            a1 = (float)(a1_d * invA0);
            a2 = (float)(a2_d * invA0);
            reset();
        }

        void setHighPass(double sampleRate, float frequency, float q = 0.7071f) noexcept
        {
            if (sampleRate <= 0.0) sampleRate = 44100.0;
            frequency = juce::jlimit(20.0f, (float)(sampleRate * 0.49), frequency);
            q = juce::jmax(0.1f, q);

            const double w0 = 2.0 * juce::MathConstants<double>::pi * (frequency / sampleRate);
            const double sinW0 = std::sin(w0);
            const double cosW0 = std::cos(w0);
            const double alpha = sinW0 / (2.0 * q);

            const double b0_d = (1.0 + cosW0) * 0.5;
            const double b1_d = -(1.0 + cosW0);
            const double b2_d = (1.0 + cosW0) * 0.5;
            const double a0_d = 1.0 + alpha;
            const double a1_d = -2.0 * cosW0;
            const double a2_d = 1.0 - alpha;

            const double invA0 = 1.0 / a0_d;
            b0 = (float)(b0_d * invA0);
            b1 = (float)(b1_d * invA0);
            b2 = (float)(b2_d * invA0);
            a1 = (float)(a1_d * invA0);
            a2 = (float)(a2_d * invA0);
            reset();
        }

        inline float process(float in) noexcept
        {
            float out = b0 * in + z1;
            z1 = b1 * in - a1 * out + z2;
            z2 = b2 * in - a2 * out;
            return out;
        }
    };

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<int> activeSlot { 0 };
    juce::SpinLock slotLock;

    double currentSampleRate = 44100.0;
    int currentSamplesPerBlock = 512;
    bool isPrepared = false;

    // Input Gain Stage
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> inputTrimSmoothed;
    std::atomic<float> currentTrimDb { 0.0f };
    std::array<float, 7> slotTrimDb { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

    // Auto-Calibration Session
    uint32_t activeSessionEpoch = 0;
    bool isAnalyzingSession = false;
    int64_t analyzedSamples = 0;
    float sessionMaxPeak = 0.0f;
    double sessionSumSq = 0.0;

    // Instrument-specific detector filters
    SimpleBiquad kickSubBP_L, kickSubBP_R;
    SimpleBiquad kickClickBP_L, kickClickBP_R;
    SimpleBiquad snareBodyBP_L, snareBodyBP_R;
    SimpleBiquad snareWireBP_L, snareWireBP_R;
    SimpleBiquad tomShellBP_L, tomShellBP_R;
    SimpleBiquad hatBP_L, hatBP_R;
    SimpleBiquad overHP_L, overHP_R;
    SimpleBiquad roomHP_L, roomHP_R;

    void setupDetectorFilters(double sampleRate);
    void resetDetectorFilters();
    float analyzeInputSample(int slot, float inL, float inR);

    // Stereo scratch buffer for hosting stereo sub-plugins on mono DAW tracks
    juce::AudioBuffer<float> stereoScratchBuffer;
    juce::SmoothedValue<float> vcaGainSmoothed;

    // The 7 original sub-processors (loaded on demand, only active one processes)
    std::unique_ptr<KickFixer::KickFixerAudioProcessor>     kickProcessor;
    std::unique_ptr<SnareFix::SnareFixAudioProcessor>       snareProcessor;
    std::unique_ptr<HatFix::HatFixAudioProcessor>           hatProcessor;
    std::unique_ptr<OverFix::OverFixAudioProcessor>         overProcessor;
    std::unique_ptr<RoomFix::RoomFixAudioProcessor>         roomProcessor;
    std::unique_ptr<TomFix::TomFixAudioProcessor>           tomProcessor;
    std::unique_ptr<DrumBusFix::DrumBusFixAudioProcessor>   drumBusProcessor;

    // Cached states for sub-plugins across DAW save/load
    std::array<juce::MemoryBlock, 7> subPluginStates;
    std::atomic<bool> isTrackConfigured { false };
    std::atomic<int> currentPresetIndex { 0 };
    juce::String currentPresetName;
    std::atomic<bool> hasRestoredProjectState { false };
    std::array<int, 7> activeTabPerSlot { 1, 0, 0, 0, 0, 0, 0 };

    // Hidden PhaseAlign Engine (Zero-UI DSP)
    AsanovSound::RingBufferDelay hiddenPhaseAlignEngine;
    static constexpr int PhaseCaptureLength = 131072; // ~3 sec at 44.1 kHz
    juce::AudioBuffer<float> phaseCaptureRingBuffer;
    std::atomic<int> phaseCaptureWritePos { 0 };
    std::atomic<int> totalCapturedPhaseSamples { 0 };

    std::atomic<float>* embeddedPhaseDelayParam { nullptr };
    std::atomic<float>* embeddedPhaseInvertParam { nullptr };

    std::atomic<float> embeddedPhaseDelaySamples { 0.0f };
    std::atomic<float> embeddedPhaseDelayMs { 0.0f };
    std::atomic<bool> embeddedPhaseInvert { false };
    std::atomic<float> embeddedPhaseCorrelation { 1.0f };
    std::atomic<bool> hasPhaseBeenSynced { false };
    std::atomic<bool> phaseBypassedByExternal { false };

    void ensureSubProcessorExists(int slotIndex);

    AsanovSound::InstanceHistoryManager historyManager;
    std::atomic<bool> isRestoringHostState { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrumFixContainerAudioProcessor)
};

using DrumFixAudioProcessor = DrumFixContainerAudioProcessor;

} // namespace DrumFixContainer

using DrumFixAudioProcessor = DrumFixContainer::DrumFixContainerAudioProcessor;
using DrumFixContainerAudioProcessor = DrumFixContainer::DrumFixContainerAudioProcessor;
