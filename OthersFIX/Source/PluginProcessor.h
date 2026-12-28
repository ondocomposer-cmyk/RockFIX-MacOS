#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Common/Localization.h"
#include "Common/InstanceRegistry.h"
#include "Common/InterPluginGlobalHub.h"
#include "Common/TrackNameAutoRouter.h"
#include "DSP/OthersStyleStageDSP.h"
#include "DSP/OthersEqMatrixDSP.h"
#include "DSP/OthersCompDSP.h"
#include "DSP/OthersMasterOutputDSP.h"
#include "Common/InterPluginOfflineScanner.h"
#include "Common/InstanceHistoryManager.h"
#include <vector>

namespace AsanovSound
{

class OthersFixAudioProcessor : public juce::AudioProcessor,
                                public juce::AudioProcessorValueTreeState::Listener,
                                public juce::ValueTree::Listener,
                                public IOfflineScanClient
{
public:
    OthersFixAudioProcessor();
    ~OthersFixAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void updateTrackProperties(const TrackProperties& properties) override;

    void applyGenreSnapshot(int genreIndex);
    static bool isTimbralOrStyleParameter(const juce::String& paramId) noexcept;
    void saveCustomPresetState();
    void restoreCustomPresetState();
    bool hasSavedCustomPresetState() const noexcept { return hasCustomPresetState.load(std::memory_order_relaxed); }

    std::atomic<bool> hasCustomPresetState { false };
    juce::CriticalSection customStateLock;
    std::map<juce::String, float> customParamMap;

    std::atomic<bool> isUserModified { false };
    std::atomic<bool> isApplyingGlobalSnapshot { false };
    std::atomic<int64_t> lastPresetAppliedTimeMs { 0 };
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

    // IOfflineScanClient implementation
    uint32_t getOfflineInstanceId() const override { return instanceId; }
    PluginSuiteType getPluginType() const override { return PluginSuiteType::OthersFIX; }
    int getSubMode() const override { return currentPreset.load(std::memory_order_relaxed); }
    juce::String getTrackDisplayName() const override { return currentTrackName.isNotEmpty() ? currentTrackName : "Others Track"; }
    juce::String getDawTrackName() const override { return currentTrackName; }
    int getRhythmTrackMode() const override { return 0; }
    void executeOfflineAnalysis(float& outDetectedPeakDb, float& outTargetPeakDb, float& outCalculatedTrimDb) override;
    void applyOfflineTrim(float calculatedTrimDb) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "RockFIX Others"; }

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

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

    void setPreset(int presetIdx, bool applyParamDefaults = true);
    int getPreset() const noexcept { return currentPreset.load(std::memory_order_relaxed); }

    bool isConfigured() const noexcept { return isTrackConfigured.load(std::memory_order_relaxed); }
    void setConfigured(bool configured) noexcept { isTrackConfigured.store(configured, std::memory_order_relaxed); historyManager.markDirty(); }

    float getPeakL() const noexcept { return masterOutDSP.getPeakL(); }
    float getPeakR() const noexcept { return masterOutDSP.getPeakR(); }
    float getCompGR() const noexcept { return compDSP.getGainReductionDb(); }

    bool isVocalDuckActive() const noexcept { return eqMatrixDSP.isVocalDuckActive(); }
    bool isSnareDuckActive() const noexcept { return eqMatrixDSP.isSnareDuckActive(); }

    float getLatestSample() const noexcept { return latestSample.load(std::memory_order_relaxed); }

private:
    juce::AudioProcessorValueTreeState apvts;
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // DSP Engines
    OthersStyleStageDSP styleStageDSP;
    OthersEqMatrixDSP eqMatrixDSP;
    OthersCompDSP compDSP;
    OthersMasterOutputDSP masterOutDSP;

    // Smoothed input trim
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smoothInputTrim;
    juce::SmoothedValue<float> vcaGainSmoothed;

    std::atomic<int> currentPreset { 0 };
    std::atomic<int> currentPresetIndex { 0 };
    std::atomic<bool> isTrackConfigured { false };
    std::atomic<float> latestSample { 0.0f };

    // Cached raw parameter pointers for RT thread
    std::atomic<float>* masterBypassParam { nullptr };
    std::atomic<float>* inputTrimParam { nullptr };
    std::atomic<float>* panModeParam { nullptr };
    std::atomic<float>* monoPosParam { nullptr };
    std::atomic<float>* lowCutParam { nullptr };
    std::atomic<float>* deMudParam { nullptr };
    std::atomic<float>* highCutParam { nullptr };
    std::atomic<float>* duckVocalParam { nullptr };
    std::atomic<float>* duckSnareParam { nullptr };
    std::atomic<float>* densityParam { nullptr };
    std::atomic<float>* attackParam { nullptr };
    std::atomic<float>* releaseParam { nullptr };
    std::atomic<float>* outputGainParam { nullptr };

    // Offline Scanner Integration
    uint32_t instanceId { 0 };
    juce::String currentTrackName;
    double currentSampleRate { 44100.0 };
    static constexpr int HistoryLength = 65536;
    std::vector<float> historyL;
    std::vector<float> historyR;
    std::atomic<int> historyWritePos { 0 };

    InstanceHistoryManager historyManager;
    std::atomic<bool> isRestoringHostState { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OthersFixAudioProcessor)
};

} // namespace AsanovSound
