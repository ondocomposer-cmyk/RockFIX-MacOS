#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include "Common/Localization.h"
#include "Common/InstanceRegistry.h"
#include "Common/InterPluginOfflineScanner.h"
#include "Common/InterPluginGlobalHub.h"
#include "Common/TrackNameAutoRouter.h"
#include "Common/InstanceHistoryManager.h"
#include "DSP/InterPluginVocalBus.h"
#include "DSP/VocalRiderZeroUiDSP.h"
#include "DSP/VocalStartStageDSP.h"
#include "DSP/VocalAutoDoublerDSP.h"
#include "DSP/VocalEqualizerDSP.h"
#include "DSP/VocalDynamicsDSP.h"
#include "DSP/VocalSpaceDelayDSP.h"
#include "DSP/VocalMasterOutputDSP.h"
#include "DSP/LeadToBackingDuckerDSP.h"
#include "DSP/VocalCommercialDspSuite.h"

namespace AsanovSound
{

struct DualVisualizerBuffer
{
    static constexpr size_t Size = 2048;
    std::array<float, Size> inBuffer {};
    std::array<float, Size> outBuffer {};
    std::atomic<size_t> writePos { 0 };

    void push(const float* inL, const float* inR, const float* outL, const float* outR, int numSamples) noexcept
    {
        if (numSamples <= 0 || inL == nullptr || outL == nullptr)
            return;
        size_t w = writePos.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            float inMono  = 0.5f * (inL[i] + (inR ? inR[i] : inL[i]));
            float outMono = 0.5f * (outL[i] + (outR ? outR[i] : outL[i]));
            inBuffer[(w + (size_t)i) % Size]  = inMono;
            outBuffer[(w + (size_t)i) % Size] = outMono;
        }
        writePos.store((w + (size_t)numSamples) % Size, std::memory_order_release);
    }

    void getSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        if (numSamples == 0)
            return;
        size_t count = std::min(numSamples, Size);
        size_t w = writePos.load(std::memory_order_acquire);
        for (size_t i = 0; i < count; ++i)
        {
            size_t idx = (w + Size - count + i) % Size;
            if (inDest)  inDest[i]  = inBuffer[idx];
            if (outDest) outDest[i] = outBuffer[idx];
        }
        for (size_t i = count; i < numSamples; ++i)
        {
            if (inDest)  inDest[i]  = 0.0f;
            if (outDest) outDest[i] = 0.0f;
        }
    }
};

class VocalFixAudioProcessor : public juce::AudioProcessor,
                              public juce::AudioProcessorValueTreeState::Listener,
                              public juce::ValueTree::Listener,
                              public IOfflineScanClient
{
public:
    VocalFixAudioProcessor();
    ~VocalFixAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void updateTrackProperties(const TrackProperties& properties) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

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
    PluginSuiteType getPluginType() const override { return PluginSuiteType::VocalFIX; }
    int getSubMode() const override { return activeMode.load(std::memory_order_relaxed); }
    juce::String getTrackDisplayName() const override { return trackName; }
    juce::String getDawTrackName() const override { return trackName; }
    int getRhythmTrackMode() const override { return 0; }
    void executeOfflineAnalysis(float& outDetectedPeakDb, float& outTargetPeakDb, float& outCalculatedTrimDb) override;
    void applyOfflineTrim(float calculatedTrimDb) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

    int getActiveMode() const noexcept { return activeMode.load(std::memory_order_relaxed); }
    void setActiveMode(int newMode, bool applyDefaults = false);
    void applyModeDefaults(int mode);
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

    int getActiveTab() const noexcept
    {
        int t = activeTab.load(std::memory_order_relaxed);
        if (t < 0 || t > 1) return 0;
        return t;
    }
    void setActiveTab(int tab) noexcept { activeTab.store(std::clamp(tab, 0, 1), std::memory_order_relaxed); }

    int getLanguage() const noexcept { return currentLanguage.load(std::memory_order_relaxed); }
    void setLanguage(int lang) noexcept { currentLanguage.store(lang, std::memory_order_relaxed); }

    int getCurrentPresetIndex() const noexcept { return currentPresetIndex.load(std::memory_order_relaxed); }
    void setCurrentPresetIndex(int idx) noexcept { currentPresetIndex.store(idx, std::memory_order_relaxed); }

    bool getBypass() const noexcept
    {
        if (pBypass != nullptr)
            return pBypass->load(std::memory_order_relaxed) > 0.5f;
        return false;
    }

    bool isConfigured() const noexcept { return isTrackConfigured.load(std::memory_order_relaxed); }
    void setConfigured(bool configured) noexcept { isTrackConfigured.store(configured, std::memory_order_relaxed); historyManager.markDirty(); }

    // Live Telemetry for UI
    float getLatestSample() const noexcept { return latestSample.load(std::memory_order_relaxed); }
    float getPeakL() const noexcept { return masterOutput.getPeakL(); }
    float getPeakR() const noexcept { return masterOutput.getPeakR(); }
    float getComp1GR() const noexcept { return dynamics.getCurrentLevelerGR(); }
    float getComp2GR() const noexcept { return dynamics.getCurrentPunchGR(); }
    float getDeEsserGR() const noexcept { return dynamics.getCurrentDeEsserGR(); }
    float getVocalRiderGainDb() const noexcept { return vocalRiderZeroUi.getCurrentGainDb(); }

    // Inter-Plugin Lead-to-Backing Ducker Telemetry
    bool isBackingDuckingActive() const noexcept { return backingDucker.isDuckingActive(); }
    bool isLeadConnected() const noexcept { return backingDucker.isLeadConnected(); }
    float getBackingBellDuckDb() const noexcept { return backingDucker.getCurrentBellDuckDb(); }
    float getBackingBroadbandDuckDb() const noexcept { return backingDucker.getCurrentBroadbandDuckDb(); }

    void getLatestSaturationSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        satVisualizerBuffer.getSamples(inDest, outDest, numSamples);
    }

    float getGritDrive() const noexcept
    {
        return pDynGrit ? pDynGrit->load(std::memory_order_relaxed) : 0.0f;
    }

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

    std::atomic<int> activeMode { 0 }; // 0: Aggressive, 1: Melodic, 2: Backing
    std::atomic<bool> isTrackConfigured { false };
    std::atomic<int> activeTab { 0 }; // Default to EQ (tab 0)
    std::atomic<int> currentLanguage { 0 }; // 0: RUS, 1: ENG
    std::atomic<int> currentPresetIndex { 0 };
    uint32_t instanceId { 0 };
    juce::String trackName { "Vocal" };

    // DSP Engines
    VocalRiderZeroUiDSP vocalRiderZeroUi;
    VocalStartStageDSP startStage;
    VocalAutoDoublerDSP autoDoubler;
    VocalEqualizerDSP equalizer;
    VocalDynamicsDSP dynamics;
    LeadToBackingDuckerDSP backingDucker;
    VocalSpaceDelayDSP spaceDelay;
    VocalMasterOutputDSP masterOutput;
    VocalCommercialDspSuite commercialSuite;

    // Real-time telemetry
    std::atomic<float> latestSample { 0.0f };
    DualVisualizerBuffer satVisualizerBuffer;
    juce::AudioBuffer<float> satInScratchBuffer;

    // Cached raw parameter pointers for RT safety
    std::atomic<float>* pBypass { nullptr };
    std::atomic<float>* pHpfFreq { nullptr };
    std::atomic<float>* pInputTrim { nullptr };
    std::atomic<float>* pBackingSpread { nullptr };
    std::atomic<float>* pEqMud { nullptr };
    std::atomic<float>* pEqForward { nullptr };
    std::atomic<float>* pEqClarity { nullptr };
    std::atomic<float>* pEqBrightSand { nullptr };
    std::atomic<float>* pEqBiteAir { nullptr };
    std::atomic<float>* pEqHighCut { nullptr };
    std::atomic<float>* pDynComp1 { nullptr };
    std::atomic<float>* pDynComp2 { nullptr };
    std::atomic<float>* pDynDeEsser { nullptr };
    std::atomic<float>* pDynGrit { nullptr };
    std::atomic<float>* pSpaceDelayMix { nullptr };
    std::atomic<float>* pSpaceReverbMix { nullptr };
    std::atomic<float>* pSpaceDuck { nullptr };
    std::atomic<float>* pMasterGain { nullptr };
    juce::SmoothedValue<float> vcaGainSmoothed;

    double currentSampleRate { 44100.0 };
    static constexpr int HistoryLength = 65536;
    std::vector<float> historyL;
    std::vector<float> historyR;
    std::atomic<int> historyWritePos { 0 };

    InstanceHistoryManager historyManager;
    std::atomic<bool> isRestoringHostState { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VocalFixAudioProcessor)
};

} // namespace AsanovSound
