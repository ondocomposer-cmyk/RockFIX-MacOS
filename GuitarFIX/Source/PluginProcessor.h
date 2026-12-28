#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <memory>
#include <array>

#include "DSP/InterPluginKickBus.h"
#include "Common/TrackNameAutoRouter.h"
#include "Common/DualVisualizerBuffer.h"
#include "DSP/DynamicResonanceDucker.h"
#include "DSP/BassSaturationDSP.h"
#include "DSP/BassEqualizerDSP.h"
#include "DSP/BassCompressorDSP.h"
#include "DSP/BassFinishingChainDSP.h"
#include "DSP/RhythmTrackPanDSP.h"
#include "DSP/RhythmLevelBalancerDSP.h"
#include "DSP/RhythmRigMatrixDSP.h"
#include "DSP/RhythmEqualizerDSP.h"
#include "DSP/SnareGuitarDuckerDSP.h"
#include "DSP/RhythmDynamicTightDSP.h"
#include "DSP/InterPluginVocalBus.h"
#include "DSP/VocalGuitarDuckerDSP.h"
#include "DSP/RhythmBusGlueCompressorDSP.h"
#include "DSP/RhythmConsoleSaturationDSP.h"
#include "DSP/AcousticRigMatrixDSP.h"
#include "DSP/AcousticEqualizerDSP.h"
#include "DSP/SnareAcousticDuckerDSP.h"
#include "DSP/AcousticPingPongDelayDSP.h"
#include "DSP/AcousticBusCompressorDSP.h"
#include "DSP/AcousticSubInfrasonicHPF.h"
#include "DSP/CleanCrunchRigMatrixDSP.h"
#include "DSP/CleanCrunchEqualizerDSP.h"
#include "DSP/CleanCrunchCompressorDSP.h"
#include "DSP/CleanCrunchFinishingChainDSP.h"
#include "DSP/LeadCleanCrunchRigMatrixDSP.h"
#include "DSP/LeadCleanCrunchEqualizerDSP.h"
#include "DSP/LeadCleanCrunchCompressorDSP.h"
#include "DSP/LeadCleanCrunchFinishingChainDSP.h"
#include "DSP/LeadCleanCrunchPingPongDelayDSP.h"
#include "DSP/LeadCleanCrunchReverbSendDSP.h"
#include "Common/InterPluginReverbBus.h"
#include "Common/InterPluginAcousticSummingBus.h"
#include "Common/InterPluginAcousticHub.h"
#include "Common/CleanCrunchSyncHub.h"
#include "Common/LeadCleanCrunchSyncHub.h"
#include "Common/InterPluginOfflineScanner.h"
#include "DSP/LeadDistRigMatrixDSP.h"
#include "DSP/LeadDistEqualizerDSP.h"
#include "DSP/LeadDistCompressorDSP.h"
#include "DSP/LeadDistSpaceDSP.h"
#include "DSP/LeadGuitarRhythmDuckerDSP.h"
#include "DSP/StompboxPedalboardEngine.h"
#include "Common/InterPluginLeadBus.h"
#include "Common/InterPluginGlobalHub.h"
#include "Common/LeadDistSyncHub.h"
#include "Common/InstanceHistoryManager.h"

class GuitarFixAudioProcessor : public juce::AudioProcessor,
                                public juce::AudioProcessorValueTreeState::Listener,
                                public juce::ValueTree::Listener,
                                public AsanovSound::IOfflineScanClient,
                                private juce::AsyncUpdater
{
public:
    enum class GuitarMode : int
    {
        Bass = 0,
        AcGtr = 1,
        RhyDist = 2,
        CleanCrunch = 3,
        LeadCleanCrunch = 4,
        LeadDist = 5,
        AcBus = 6,
        DistBus = 7,
        Count = 8
    };

    GuitarFixAudioProcessor();
    ~GuitarFixAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    void updateTrackProperties(const TrackProperties& properties) override;

    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void valueTreePropertyChanged(juce::ValueTree& treeWhosePropertyHasChanged, const juce::Identifier& property) override;
    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&) override {}
    void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int) override {}
    void valueTreeChildOrderChanged(juce::ValueTree&, int, int) override {}
    void valueTreeParentChanged(juce::ValueTree&) override {}

    // Per-instance 3-step Undo/Redo history
    void markHistoryDirty() noexcept { historyManager.markDirty(); }
    void flushHistoryPending() { historyManager.flushPendingChange(); }
    bool performUndo() { return historyManager.undo(); }
    bool performRedo() { return historyManager.redo(); }
    bool canUndo() const noexcept { return historyManager.canUndo(); }
    bool canRedo() const noexcept { return historyManager.canRedo(); }
    int getUndoCount() const noexcept { return historyManager.getUndoCount(); }
    int getRedoCount() const noexcept { return historyManager.getRedoCount(); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "RockFIX Guitar"; }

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

    // Mode Selector
    int getActiveMode() const noexcept { return activeMode.load(std::memory_order_relaxed); }
    void setActiveMode(int modeIndex, bool notifyHost = false);

    // Welcome Screen Flag (first boot)
    bool isWelcomeDismissed() const noexcept { return welcomeDismissed.load(std::memory_order_relaxed); }
    void setWelcomeDismissed(bool dismissed) noexcept { welcomeDismissed.store(dismissed, std::memory_order_relaxed); historyManager.markDirty(); }

    // APVTS
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    void applyGenreSnapshot(int genreIndex);
    static bool isTimbralOrStyleParameter(const juce::String& paramId) noexcept;
    int getCurrentPresetIndex() const noexcept { return currentPresetIndex.load(std::memory_order_relaxed); }
    void setCurrentPresetIndex(int idx) noexcept { currentPresetIndex.store(idx, std::memory_order_relaxed); }
    void saveCustomPresetState();
    void restoreCustomPresetState();
    bool hasSavedCustomPresetState() const noexcept { return hasCustomPresetState.load(std::memory_order_relaxed); }

    std::atomic<bool> hasCustomPresetState { false };
    juce::CriticalSection customStateLock;
    std::map<juce::String, float> customParamMap;

    std::atomic<bool> isUserModified { false };
    std::atomic<bool> isApplyingGlobalSnapshot { false };
    std::atomic<int64_t> lastPresetAppliedTimeMs { 0 };
    std::atomic<int> currentPresetIndex { 0 };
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

    bool isProjectStateRestored() const noexcept { return hasRestoredProjectState.load(std::memory_order_acquire); }

    // Wizard Completion & Amp/Mic Sim Bypass Control
    bool isWizardCompleted() const noexcept {
        return wizardCompletedParam ? (wizardCompletedParam->load(std::memory_order_relaxed) > 0.5f) : false;
    }
    void setWizardCompleted(bool completed);

    // 3-Mode Signal Source (0: Raw DI + Pedals, 1: Pedal In Line, 2: Mic'd Amp)
    int getSourceMode(GuitarMode mode) const noexcept;
    void setSourceMode(GuitarMode mode, int sourceModeIndex);

    bool isAmpSimOn(GuitarMode mode) const noexcept;
    void setAmpSimOn(GuitarMode mode, bool enabled);

    // Telemetry getters for UI
    bool isKickConnected() const noexcept { return kickConnectedFlag.load(std::memory_order_relaxed); }
    float getDuckerGR() const noexcept { return ducker.getCurrentGainReductionDb(); }
    float getClankRms() const noexcept { return satClankRms.load(std::memory_order_relaxed); }
    float getGritRms() const noexcept { return satGritRms.load(std::memory_order_relaxed); }
    float getSubRms() const noexcept { return satSubRms.load(std::memory_order_relaxed); }
    float getCompGR() const noexcept { return comp.getGainReductionDb(); }
    int getBassCompStyle() const noexcept { return bassCompStyleParam ? (int)std::round(bassCompStyleParam->load(std::memory_order_relaxed)) : 1; }
    float getFftSample() const noexcept { return latestFftSample.load(std::memory_order_relaxed); }
    float getWaveSample() const noexcept { return latestWaveSample.load(std::memory_order_relaxed); }
    float getOutputPeakL() const noexcept { return outputPeakL.load(std::memory_order_relaxed); }
    float getOutputPeakR() const noexcept { return outputPeakR.load(std::memory_order_relaxed); }
    void getLatestSaturationSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        satVisualizerBuffer.getSamples(inDest, outDest, numSamples);
    }

    BassFix::BassEqualizerDSP& getBassEqualizer() noexcept { return eq; }

    // Bass Input Trim Calibration
    void triggerBassInputCalibration();
    void setBassInputTrimDb(float deltaDb);
    float getBassInputTrimDb() const noexcept { return bassInputTrimDb.load(std::memory_order_relaxed); }

    // Rhythm Track Mode
    int getRhythmTrackMode() const noexcept override {
        return rhythmTrackModeParam ? (int)rhythmTrackModeParam->load(std::memory_order_relaxed) : 0;
    }
    int getAcousticTrackMode() const noexcept {
        return acGtrTrackModeParam ? (int)acGtrTrackModeParam->load(std::memory_order_relaxed) : 2;
    }

    // Rhythm Input Trim Calibration
    void triggerRhythmInputCalibration();
    void setRhythmInputTrimDb(float deltaDb);
    float getRhythmInputTrimDb() const noexcept { return rhythmInputTrimDb.load(std::memory_order_relaxed); }

    // Inter-Plugin Rhythm Synchronization
    void applySyncedRhythmParam(const juce::String& paramID, float newValue);
    void syncRhythmParamToOtherInstances(const juce::String& paramID, float newValue);

    // Inter-Plugin Acoustic Synchronization
    void applySyncedAcousticParam(const juce::String& paramID, float newValue);
    void syncAcousticParamToOtherInstances(const juce::String& paramID, float newValue);
    bool isSyncingAcoustic() const noexcept { return isSyncingAcousticParam.load(std::memory_order_relaxed); }

    // Inter-Plugin Clean / Crunch Synchronization
    uint64_t getInstanceId() const noexcept { return instanceId; }
    int getCleanCrunchTrackMode() const noexcept { return cleanModeIndexParam ? (int)cleanModeIndexParam->load(std::memory_order_relaxed) : 2; }
    float getCleanCrunchCompGR() const noexcept { return cleanCompressor.getGainReductionDb(); }
    void syncCleanCrunchToOtherInstances();
    void applyCleanCrunchSyncedState(const AsanovSound::CleanCrunchSyncHub::SharedState& state);
    bool isProgrammaticUpdate() const noexcept { return isUpdatingCleanCrunchProgrammatically.load(std::memory_order_relaxed); }

    // Inter-Plugin Lead Clean / Crunch Synchronization
    int getLeadCleanCrunchVocalMode() const noexcept { return leadCleanVocalModeParam ? (int)leadCleanVocalModeParam->load(std::memory_order_relaxed) : 1; }
    float getLeadCleanCrunchCompGR() const noexcept { return leadCleanCompressor.getGainReductionDb(); }
    void syncLeadCleanCrunchToOtherInstances();
    void applyLeadCleanCrunchSyncedState(const AsanovSound::LeadCleanCrunchSyncHub::SharedState& state);
    bool isLeadCleanProgrammaticUpdate() const noexcept { return isUpdatingLeadCleanProgrammatically.load(std::memory_order_relaxed); }

    // Inter-Plugin Lead Distortion Synchronization
    int getLeadDistVocalMode() const noexcept { return leadDistVocalModeParam ? (int)leadDistVocalModeParam->load(std::memory_order_relaxed) : 1; }
    float getLeadDistCompGR() const noexcept { return leadDistCompressor.getGainReductionDb(); }
    void syncLeadDistToOtherInstances();
    void applyLeadDistSyncedState(const AsanovSound::LeadDistSyncHub::SharedState& state);
    bool isLeadDistProgrammaticUpdate() const noexcept { return isUpdatingLeadDistProgrammatically.load(std::memory_order_relaxed); }
    float getRhythmTightReduction() const noexcept { return rhythmEqualizer.getCurrentTightReductionDb(); }
    float getRhythmHarshReduction() const noexcept { return rhythmEqualizer.getCurrentHarshReductionDb(); }
    float getSnareDuckerGR() const noexcept { return rhythmSnareDucker.getCurrentGainReductionDb(); }
    bool isSnareConnected() const noexcept { return rhythmSnareDucker.isSnareConnected(); }
    float getAcousticSnareDuckerGR() const noexcept { return acousticSnareDucker.getCurrentGainReductionDb(); }
    bool isAcousticSnareConnected() const noexcept { return acousticSnareDucker.isSnareConnected(); }
    float getCleanSnareDuckerGR() const noexcept { return cleanSnareDucker.getCurrentGainReductionDb(); }
    bool isCleanSnareConnected() const noexcept { return cleanSnareDucker.isSnareConnected(); }
    float getRhythmDynamicTightGR() const noexcept { return rhythmDynamicTight.getCurrentTightReductionDb(); }
    float getRhythmVocalDuckerGR() const noexcept { return rhythmVocalDucker.getCurrentGainReductionDb(); }
    bool isVocalConnected() const noexcept { return rhythmVocalDucker.isVocalConnected(); }
    float getRhythmBusGlueGR() const noexcept { return rhythmBusGlueComp.getCurrentGainReductionDb(); }
    bool isLeadDuckingActive() const noexcept { return rhythmLeadDucker.isLeadDuckingActive(); }
    float getRhythmLeadDuckerGR() const noexcept { return rhythmLeadDucker.getCurrentGainReductionDb(); }
    float getCleanLeadDuckerGR() const noexcept { return cleanLeadDucker.getCurrentGainReductionDb(); }

    // IOfflineScanClient implementation
    uint32_t getOfflineInstanceId() const override { return instanceUniqueId; }
    AsanovSound::PluginSuiteType getPluginType() const override { return AsanovSound::PluginSuiteType::GuitarFIX; }
    int getSubMode() const override { return getActiveMode(); }
    juce::String getTrackDisplayName() const override;
    juce::String getDawTrackName() const override { return currentTrackName; }
    void executeOfflineAnalysis(float& outDetectedPeakDb, float& outTargetPeakDb, float& outCalculatedTrimDb) override;
    void applyOfflineTrim(float calculatedTrimDb) override;

private:
    juce::String currentTrackName;
    uint32_t instanceUniqueId { 0 };
    static constexpr int HistoryLength = 65536;
    std::vector<float> historyL;
    std::vector<float> historyR;
    std::atomic<int> historyWritePos { 0 };

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<int> activeMode { 0 };
    std::atomic<bool> welcomeDismissed { false };
    std::atomic<bool> hasRestoredProjectState { false };
    std::atomic<bool> isRestoringState { false };

    double currentSampleRate = 44100.0;
    int currentSamplesPerBlock = 512;
    bool isPrepared = false;

    // Bass Input Calibration State
    std::atomic<float> bassInputTrimDb { 0.0f };
    juce::SmoothedValue<float> bassInputTrimSmoothed;
    std::atomic<float> pendingBassTrimNotify { 0.0f };
    std::atomic<bool> hasPendingBassTrimNotify { false };
    uint32_t activeSessionEpoch = 0;
    bool isAnalyzingSession = false;
    float sessionMaxPeak = 0.0f;
    int analyzedSamples = 0;

    // Rhythm Input Calibration State
    std::atomic<float> rhythmInputTrimDb { 0.0f };
    juce::SmoothedValue<float> rhythmInputTrimSmoothed;
    std::atomic<float> pendingRhythmTrimNotify { 0.0f };
    std::atomic<bool> hasPendingRhythmTrimNotify { false };
    uint32_t activeRhythmSessionEpoch = 0;
    bool isAnalyzingRhythmSession = false;
    float rhythmSessionMaxPeak = 0.0f;
    int rhythmAnalyzedSamples = 0;

    void handleAsyncUpdate() override;

    // BASS DSP Chain
    BassFix::DynamicResonanceDucker ducker;
    BassFix::BassSaturationDSP      sat;
    BassFix::BassEqualizerDSP       eq;
    GuitarFixDSP::BassCompressorDSP comp;
    BassFix::BassFinishingChainDSP  finishingChain;
    GuitarFixUI::DualVisualizerBuffer satVisualizerBuffer;
    juce::AudioBuffer<float>        satDryBuffer;

    // AC GTR DSP
    GuitarFixDSP::AcousticRigMatrixDSP acousticRigMatrix;
    GuitarFixDSP::AcousticEqualizerDSP acousticEqualizer;
    GuitarFixDSP::SnareAcousticDuckerDSP acousticSnareDucker;
    GuitarFixDSP::AcousticPingPongDelayDSP acousticPingPongDelay;
    AsanovSound::AcousticBusCompressorDSP acousticBusCompressor;
    GuitarFixDSP::AcousticSubInfrasonicHPF acousticSubHpf;

    // RHYTHM DIST DSP
    GuitarFixDSP::RhythmRigMatrixDSP rhythmRigMatrix;
    GuitarFixDSP::RhythmTrackPanDSP rhythmPanDSP;
    GuitarFixDSP::RhythmLevelBalancerDSP rhythmLevelBalancer;
    GuitarFixDSP::SnareGuitarDuckerDSP rhythmSnareDucker;
    GuitarFixDSP::RhythmEqualizerDSP rhythmEqualizer;
    AsanovSound::RhythmDynamicTightDSP rhythmDynamicTight;
    AsanovSound::VocalGuitarDuckerDSP rhythmVocalDucker;
    AsanovSound::VocalGuitarDuckerDSP cleanVocalDucker;
    AsanovSound::VocalGuitarDuckerDSP acousticVocalDucker;
    AsanovSound::RhythmBusGlueCompressorDSP rhythmBusGlueComp;
    AsanovSound::RhythmConsoleSaturationDSP rhythmConsoleSaturation;

    // Master Peak Metering & Telemetry
    std::atomic<bool>  kickConnectedFlag { false };
    std::atomic<float> satClankRms { 0.0f };
    std::atomic<float> satGritRms  { 0.0f };
    std::atomic<float> satSubRms   { 0.0f };
    std::atomic<float> latestFftSample { 0.0f };
    std::atomic<float> latestWaveSample { 0.0f };
    std::atomic<float> outputPeakL { 0.0f };
    std::atomic<float> outputPeakR { 0.0f };

    // Cached parameter pointers
    std::atomic<float>* masterBypassParam = nullptr;
    std::atomic<float>* outputGainParam   = nullptr;
    std::atomic<float>* bassBypassParam   = nullptr;
    std::atomic<float>* bassRecoveryParam = nullptr;
    std::atomic<float>* bassClankParam    = nullptr;
    std::atomic<float>* bassGritParam     = nullptr;
    std::atomic<float>* bassBodyParam     = nullptr;
    std::atomic<float>* bassDeboxParam    = nullptr;
    std::atomic<float>* bassGrowlParam    = nullptr;
    std::atomic<float>* bassBiteParam     = nullptr;
    std::atomic<float>* bassHighCutParam  = nullptr;
    std::atomic<float>* bassDensityParam  = nullptr;
    std::atomic<float>* bassCompRelParam  = nullptr;
    std::atomic<float>* bassCompStyleParam = nullptr;
    std::atomic<float>* rhythmTrackModeParam = nullptr;
    std::atomic<float>* rhythmDuckParam      = nullptr;
    std::atomic<float>* rhythmEqClarityParam = nullptr;
    std::atomic<float>* rhythmEqTightParam   = nullptr;
    std::atomic<float>* rhythmEqDepthParam   = nullptr;
    std::atomic<float>* rhythmEqBiteParam    = nullptr;
    std::atomic<float>* rhythmEqSmoothParam  = nullptr;
    std::atomic<float>* rhyDistHarshParam    = nullptr;
    std::atomic<float>* rhythmInputTrimParam = nullptr;
    std::atomic<float>* rhyDistInputModeParam = nullptr;
    std::atomic<float>* rhyDistPresetParam    = nullptr;
    std::atomic<float>* rhyDistDriveParam     = nullptr;
    std::atomic<float>* rhyDistWidthParam     = nullptr;
    std::atomic<bool> isSyncingRhythmParam { false };
    std::atomic<bool> isSyncingAcousticParam { false };
    std::atomic<uint32_t> lastKnownAcousticSyncEpoch { 0 };
    std::atomic<uint32_t> lastKnownAcousticPresetEpoch { 0 };

    // AC GTR Cached Parameters
    std::atomic<float>* acGtrTrackModeParam   = nullptr;
    std::atomic<float>* acGtrPresetParam      = nullptr;
    std::atomic<float>* acGtrDuckParam        = nullptr;
    std::atomic<float>* acGtrInputModeParam   = nullptr;
    std::atomic<float>* acGtrSourceChanParam  = nullptr;
    std::atomic<float>* acGtrBodyWarmthParam  = nullptr;
    std::atomic<float>* acGtrDelayEnableParam = nullptr;
    std::atomic<float>* acGtrDelayMixParam    = nullptr;
    std::atomic<float>* acGtrHpfTightParam    = nullptr;
    std::atomic<float>* acGtrBodyNotchParam   = nullptr;
    std::atomic<float>* acGtrDeboxParam       = nullptr;
    std::atomic<float>* acGtrStrumParam       = nullptr;
    std::atomic<float>* acGtrSparkleParam     = nullptr;
    std::atomic<float>* acGtrBypassParam      = nullptr;

    // Clean / Crunch DSP Components & Parameters
    GuitarFixDSP::CleanCrunchRigMatrixDSP cleanRigMatrix;
    GuitarFixDSP::CleanCrunchEqualizerDSP cleanEqualizer;
    GuitarFixDSP::CleanCrunchCompressorDSP cleanCompressor;
    GuitarFixDSP::CleanCrunchFinishingChainDSP cleanFinishingChain;
    GuitarFixDSP::SnareGuitarDuckerDSP cleanSnareDucker;

    std::atomic<float>* cleanModeIndexParam   = nullptr;
    std::atomic<float>* cleanPresetIndexParam = nullptr;
    std::atomic<float>* cleanDuckParam        = nullptr;
    std::atomic<float>* cleanEqTightParam     = nullptr;
    std::atomic<float>* cleanEqBodyParam      = nullptr;
    std::atomic<float>* cleanEqBoxParam       = nullptr;
    std::atomic<float>* cleanEqBiteParam      = nullptr;
    std::atomic<float>* cleanEqSparkleParam   = nullptr;
    std::atomic<float>* cleanCompDensityParam = nullptr;
    std::atomic<float>* cleanCompReleaseParam = nullptr;
    std::atomic<float>* cleanBypassParam      = nullptr;

    std::atomic<bool> isUpdatingCleanCrunchProgrammatically { false };

    // Lead Clean / Crunch DSP Components & Parameters
    GuitarFixDSP::LeadCleanCrunchRigMatrixDSP leadCleanRigMatrix;
    GuitarFixDSP::LeadCleanCrunchEqualizerDSP leadCleanEqualizer;
    GuitarFixDSP::LeadCleanCrunchCompressorDSP leadCleanCompressor;
    GuitarFixDSP::LeadCleanCrunchFinishingChainDSP leadCleanFinishingChain;
    GuitarFixDSP::LeadCleanCrunchPingPongDelayDSP leadCleanDelay;
    GuitarFixDSP::LeadCleanCrunchReverbSendDSP leadCleanReverbSend;

    std::atomic<float>* leadCleanVocalModeParam    = nullptr;
    std::atomic<float>* leadCleanPresetIdxParam    = nullptr;
    std::atomic<float>* leadCleanEqHpfParam        = nullptr;
    std::atomic<float>* leadCleanEqBodyParam       = nullptr;
    std::atomic<float>* leadCleanEqNoseParam       = nullptr;
    std::atomic<float>* leadCleanEqSingParam       = nullptr;
    std::atomic<float>* leadCleanEqSilkParam       = nullptr;
    std::atomic<float>* leadCleanCompSustainParam  = nullptr;
    std::atomic<float>* leadCleanCompReleaseParam  = nullptr;
    std::atomic<float>* leadCleanDelayEnableParam  = nullptr;
    std::atomic<float>* leadCleanDelayMixParam     = nullptr;
    std::atomic<float>* leadCleanReverbSendParam   = nullptr;
    std::atomic<float>* leadCleanSpaceDuckParam    = nullptr;
    std::atomic<float>* leadCleanBypassParam       = nullptr;

    std::atomic<bool> isUpdatingLeadCleanProgrammatically { false };

    // Lead Distortion DSP Components & Parameters
    GuitarFixDSP::LeadDistRigMatrixDSP leadDistRigMatrix;
    GuitarFixDSP::LeadDistEqualizerDSP leadDistEqualizer;
    GuitarFixDSP::LeadDistCompressorDSP leadDistCompressor;
    GuitarFixDSP::LeadDistSpaceDSP leadDistSpace;
    AsanovSound::LeadGuitarRhythmDuckerDSP rhythmLeadDucker { AsanovSound::RhythmDuckerTarget::RhythmDist };
    AsanovSound::LeadGuitarRhythmDuckerDSP cleanLeadDucker { AsanovSound::RhythmDuckerTarget::CleanCrunch };

    std::atomic<float>* leadDistVocalModeParam    = nullptr;
    std::atomic<float>* leadDistPresetParam       = nullptr;
    std::atomic<float>* leadDistEqHpfParam        = nullptr;
    std::atomic<float>* leadDistEqBodyParam       = nullptr;
    std::atomic<float>* leadDistEqAggressionParam = nullptr;
    std::atomic<float>* leadDistEqBrightParam     = nullptr;
    std::atomic<float>* leadDistCompSustainParam  = nullptr;
    std::atomic<float>* leadDistCompReleaseParam  = nullptr;
    std::atomic<float>* leadDistDelayEnableParam  = nullptr;
    std::atomic<float>* leadDistReverbEnableParam = nullptr;
    std::atomic<float>* leadDistSpaceDelayParam   = nullptr;
    std::atomic<float>* leadDistSpaceReverbParam  = nullptr;
    std::atomic<float>* leadDistSpaceDuckParam    = nullptr;
    std::atomic<float>* leadDistBypassParam       = nullptr;

    // Wizard & Amp Sim Parameters
    std::atomic<float>* wizardCompletedParam     = nullptr;
    std::atomic<float>* rhyDistAmpSimOnParam     = nullptr;
    std::atomic<float>* acGtrAmpSimOnParam       = nullptr;
    std::atomic<float>* cleanCrunchAmpSimOnParam = nullptr;
    std::atomic<float>* leadCleanAmpSimOnParam   = nullptr;
    std::atomic<float>* leadDistAmpSimOnParam    = nullptr;

    // 3-Mode Signal Source Parameters & Stompbox Engines
    std::atomic<float>* rhyDistSourceModeParam     = nullptr;
    std::atomic<float>* cleanCrunchSourceModeParam = nullptr;
    std::atomic<float>* leadCleanSourceModeParam   = nullptr;
    std::atomic<float>* leadDistSourceModeParam    = nullptr;

    GuitarFixDSP::StompboxPedalboardEngine rhythmStompbox;
    GuitarFixDSP::StompboxPedalboardEngine cleanCrunchStompbox;
    GuitarFixDSP::StompboxPedalboardEngine leadCleanStompbox;
    GuitarFixDSP::StompboxPedalboardEngine leadDistStompbox;

    std::atomic<bool> isUpdatingLeadDistProgrammatically { false };
    uint64_t instanceId { 0 };
    juce::SmoothedValue<float> vcaGainSmoothed;

    AsanovSound::InstanceHistoryManager historyManager;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GuitarFixAudioProcessor)
};
