#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <memory>

#include "Common/InterPluginOfflineScanner.h"
#include "Common/InterPluginReverbBus.h"
#include "Common/InterPluginGlobalHub.h"
#include "Common/InstanceHistoryManager.h"
#include "DSP/PlateReverbDSP.h"
#include "DSP/AbbeyRoadFilter.h"
#include "DSP/MasterBusFoundationDSP.h"
#include "DSP/MasterAutoEngineerDSP.h"
#include "DSP/MasterPumpChainDSP.h"
#include "DSP/MasterOutputLimiterDSP.h"

namespace MasterFixDSP {
    // Forward declarations / future DSP modules
}

class MasterFixAudioProcessor : public juce::AudioProcessor,
                                public juce::AudioProcessorValueTreeState::Listener,
                                public juce::ValueTree::Listener,
                                public AsanovSound::IOfflineScanClient
{
public:
    MasterFixAudioProcessor();
    ~MasterFixAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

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

    const juce::String getName() const override { return "RockFIX Master"; }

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

    // APVTS
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Telemetry getters for UI
    float getOutputPeakL() const noexcept { return outputPeakL.load(std::memory_order_relaxed); }
    float getOutputPeakR() const noexcept { return outputPeakR.load(std::memory_order_relaxed); }
    float getOutputLimiterGRDb() const noexcept { return outputLimiterDSP.getGainReductionDb(); }
    float getMasterPumpGRDb() const noexcept { return masterPumpDSP.getGainReductionDb(); }
    int getMasterPumpMode() const noexcept
    {
        if (masterPumpModeParam == nullptr) return 0;
        return std::clamp(static_cast<int>(std::round(masterPumpModeParam->load(std::memory_order_relaxed))), 0, 3);
    }
    void setMasterPumpMode(int modeIdx);
    int getAutoBalanceMode() const noexcept
    {
        if (autoBalanceModeParam == nullptr) return 0;
        return std::clamp(static_cast<int>(std::round(autoBalanceModeParam->load(std::memory_order_relaxed))), 0, 2);
    }
    void setAutoBalanceMode(int modeIdx);
    float getReverbWetPeak() const noexcept { return reverbWetPeak.load(std::memory_order_relaxed); }
    bool isChorusActive() const noexcept { return isChorusActiveTelemetry.load(std::memory_order_relaxed); }
    void updateAllVcaGains();

    // Tab Navigation
    int getActiveTab() const noexcept { return activeTab.load(std::memory_order_relaxed); }
    void setActiveTab(int tabIndex) noexcept { activeTab.store(tabIndex, std::memory_order_relaxed); }

    // Preset Management
    void setPreset(int presetIdx);
    int getPreset() const noexcept { return currentPreset.load(std::memory_order_relaxed); }
    void saveCustomPresetState();
    void restoreCustomPresetState();
    bool hasSavedCustomPresetState() const noexcept { return hasCustomPresetState.load(std::memory_order_relaxed); }

    std::atomic<bool> hasCustomPresetState { false };
    juce::CriticalSection customStateLock;
    std::map<juce::String, float> customParamMap;

    std::atomic<bool> isUserModified { false };
    std::atomic<bool> isApplyingPreset { false };
    std::atomic<int64_t> lastPresetAppliedTimeMs { 0 };
    std::atomic<uint32_t> lastSeenGlobalSnapshotEpoch { 0 };

    // Auto-Chorus Lift
    bool isAutoChorusLiftEnabled() const noexcept { return autoChorusLiftParam != nullptr && autoChorusLiftParam->load(std::memory_order_relaxed) > 0.5f; }
    void setAutoChorusLiftEnabled(bool enabled);

    // IOfflineScanClient implementation
    uint32_t getOfflineInstanceId() const override { return instanceUniqueId; }
    AsanovSound::PluginSuiteType getPluginType() const override { return AsanovSound::PluginSuiteType::MasterFIX; }
    int getSubMode() const override { return 0; }
    juce::String getTrackDisplayName() const override { return "Master Bus"; }
    void executeOfflineAnalysis(float& outDetectedPeakDb, float& outTargetPeakDb, float& outCalculatedTrimDb) override;
    void applyOfflineTrim(float calculatedTrimDb) override;

private:
    uint32_t instanceUniqueId { 0 };
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<int> activeTab { 0 };
    std::atomic<int> currentPreset { 0 };

    double currentSampleRate = 44100.0;
    int currentSamplesPerBlock = 512;
    bool isPrepared = false;

    // Rolling Audio History for Zero-Playback Analysis
    static constexpr int HistoryLength = 65536; // ~1.5 sec of stereo audio
    std::vector<float> historyL;
    std::vector<float> historyR;
    std::atomic<int> historyWritePos { 0 };

    // Telemetry
    std::atomic<float> outputPeakL { 0.0f };
    std::atomic<float> outputPeakR { 0.0f };
    std::atomic<float> reverbWetPeak { 0.0f };

    // Cached parameter pointers
    std::atomic<float>* masterBypassParam   = nullptr;
    std::atomic<float>* outputGainParam     = nullptr;
    std::atomic<float>* reverbEnableParam   = nullptr;
    std::atomic<float>* reverbSizeParam     = nullptr;
    std::atomic<float>* reverbAmountParam   = nullptr;
    std::atomic<float>* reverbMuteParam     = nullptr;
    std::atomic<float>* reverbSoloParam     = nullptr;
    std::atomic<float>* genreProfileParam   = nullptr;
    std::atomic<float>* cleanMudParam       = nullptr;
    std::atomic<float>* stereoAirParam      = nullptr;
    std::atomic<float>* autoChorusLiftParam = nullptr;
    std::atomic<float>* masterPumpModeParam = nullptr;
    std::atomic<float>* autoBalanceModeParam = nullptr;

    // Auto-Chorus Lift Telemetry & DSP Smoothing
    std::atomic<bool> isChorusActiveTelemetry { false };
    juce::SmoothedValue<float> sideBoostDbSmoothed;
    juce::SmoothedValue<float> longPlateBoostDbSmoothed;

    struct GroupEnergyTracker
    {
        float shortTermLinear { 0.0f };
        float baselineLinear { 0.0f };
    };
    std::array<GroupEnergyTracker, 4> groupTrackers {};
    GroupEnergyTracker masterTracker {};
    int chorusHoldSamplesRemaining { 0 };
    bool internalChorusActive { false };

    // Master Bus Foundation DSP (Infrasonic HPF, Mono-Maker, Master LPF, M/S Tonal)
    MasterFixDSP::MasterBusFoundationDSP masterFoundationDSP;
    MasterFixDSP::MasterAutoEngineerDSP autoEngineerDSP;
    MasterFixDSP::MasterPumpChainDSP masterPumpDSP;
    MasterFixDSP::MasterOutputLimiterDSP outputLimiterDSP;

    // Dual-Engine Plate Reverb & Abbey Road Conditioning
    std::atomic<bool> wasPlayingLastBlock { false };
    MasterFixDSP::PlateReverbEngine shortPlateEngine;
    MasterFixDSP::PlateReverbEngine longPlateEngine;
    MasterFixDSP::AbbeyRoadFilter abbeyRoadFilter;
    MasterFixDSP::VocalReverbBandpassFilter vocalReverbFilter;

    // Pre-allocated scratch audio buffers for zero heap allocation
    juce::AudioBuffer<float> snareBusBuffer;
    juce::AudioBuffer<float> shortBusBuffer;
    juce::AudioBuffer<float> vocalBusBuffer;
    juce::AudioBuffer<float> reverbWetBuffer;
    juce::SmoothedValue<float> wetGainSmoothed;

    AsanovSound::InstanceHistoryManager historyManager;
    std::atomic<bool> isRestoringHostState { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MasterFixAudioProcessor)
};
