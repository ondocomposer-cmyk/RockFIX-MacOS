#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "DSP/OverFixDSP.h"
#include "DSP/FinalLimiterDSP.h"
#include "OverheadsSyncBus.h"

namespace OverFix
{

class OverFixAudioProcessor : public juce::AudioProcessor
{
public:
    OverFixAudioProcessor();
    ~OverFixAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override
    {
        if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
            return false;
        return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
    }

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return false; }

    const juce::String getName() const override { return "OverFIX (ASANOV-SOUND)"; }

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
    OverFixDSP& getDSP() noexcept { return dsp; }
    const VisualizerRingBuffer& getVisualizerBufferIn() const noexcept { return visualizerBufferIn; }
    const VisualizerRingBuffer& getVisualizerBufferOut() const noexcept { return visualizerBufferOut; }

    float getOutputPeakL() const noexcept { return outputPeakMeterL.load(std::memory_order_relaxed); }
    float getOutputPeakR() const noexcept { return outputPeakMeterR.load(std::memory_order_relaxed); }

    bool isBypassed() const noexcept
    {
        return bypassParam != nullptr && bypassParam->load(std::memory_order_relaxed) > 0.5f;
    }

    uint64_t getInstanceId() const noexcept { return instanceId; }

    int getCymbalsMode() const noexcept
    {
        return (cymbalsModeParam != nullptr) ? (int)std::round(cymbalsModeParam->load(std::memory_order_relaxed)) : 0;
    }

    void setCymbalsMode(int mode)
    {
        if (auto* param = apvts.getParameter("cymbals_mode_index"))
            param->setValueNotifyingHost(param->convertTo0to1((float)mode));
    }

    void setHostedInContainer(bool hosted) noexcept { isHostedInContainer = hosted; }
    bool getHostedInContainer() const noexcept { return isHostedInContainer; }

    bool isCutKickActive() const noexcept
    {
        return cutKickParam != nullptr && cutKickParam->load(std::memory_order_relaxed) > 0.5f;
    }

    bool isCutSnareActive() const noexcept
    {
        return cutSnareParam != nullptr && cutSnareParam->load(std::memory_order_relaxed) > 0.5f;
    }

    // Final Limiter Module & Telemetry
    float getSnareBleedDuckingDb() const noexcept { return dsp.getSnareBleedDuckingDb(); }
    float getTightnessReductionDb() const noexcept { return dsp.getTightnessReductionDb(); }
    float getTightnessEnvelope() const noexcept { return dsp.getTightnessEnvelope(); }
    FinalLimiterDSP& getFinalLimiter() noexcept { return finalLimiter; }
    const FinalLimiterDSP& getFinalLimiter() const noexcept { return finalLimiter; }
    float getFinalLimiterGR() const noexcept { return finalLimiter.getGainReductionDb(); }
    void getLatestFinalLimiterSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        finalLimiterVisualizerBuffer.getSamples(inDest, outDest, numSamples);
    }
    juce::String getCurrentAudioFilePath() const
    {
        const juce::SpinLock::ScopedLockType sl(audioFileLock);
        return currentAudioFilePath;
    }
    void setCurrentAudioFilePath(const juce::String& path)
    {
        const juce::SpinLock::ScopedLockType sl(audioFileLock);
        currentAudioFilePath = path;
    }
    bool isLimiterBypassed() const noexcept
    {
        return (limiterBypassParam && limiterBypassParam->load(std::memory_order_relaxed) > 0.5f) || isBypassed();
    }

    bool isOverheadSyncEnabled() const noexcept { return overheadSyncEnabled.load(std::memory_order_relaxed); }
    void setOverheadSyncEnabled(bool enabled) noexcept { overheadSyncEnabled.store(enabled, std::memory_order_relaxed); }

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    const uint64_t instanceId { (uint64_t)juce::Random::getSystemRandom().nextInt64() };
    bool isHostedInContainer { false };

    OverFixDSP dsp;
    FinalLimiterDSP finalLimiter;
    DualVisualizerBuffer finalLimiterVisualizerBuffer;
    mutable juce::SpinLock audioFileLock;
    juce::String currentAudioFilePath;
    VisualizerRingBuffer visualizerBufferIn;
    VisualizerRingBuffer visualizerBufferOut;

    std::array<float, 4096> preLimScratchL {};
    std::array<float, 4096> preLimScratchR {};

    std::atomic<float> outputPeakMeterL { 0.0f };
    std::atomic<float> outputPeakMeterR { 0.0f };

    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float>* cymbalsModeParam = nullptr;
    std::atomic<float>* cutKickParam     = nullptr;
    std::atomic<float>* cutSnareParam    = nullptr;
    std::atomic<float>* widthParam       = nullptr;
    std::atomic<float>* tightnessParam   = nullptr;

    // All Cymbals EQ (2 faders: Smooth, Air)
    std::atomic<float>* allSmoothParam  = nullptr;
    std::atomic<float>* allAirParam     = nullptr;

    // Crash EQ (4 faders: Warmth, Gong, Deharsh, Shine)
    std::atomic<float>* crashWarmthParam  = nullptr;
    std::atomic<float>* crashGongParam    = nullptr;
    std::atomic<float>* crashDeharshParam = nullptr;
    std::atomic<float>* crashShineParam   = nullptr;

    // Ride EQ (4 faders: Wash, Ping, Bell, Air)
    std::atomic<float>* rideWashParam = nullptr;
    std::atomic<float>* ridePingParam = nullptr;
    std::atomic<float>* rideBellParam = nullptr;
    std::atomic<float>* rideAirParam  = nullptr;

    // China EQ (3 faders: Bark, Pierce, Sizzle)
    std::atomic<float>* chinaBarkParam   = nullptr;
    std::atomic<float>* chinaPierceParam = nullptr;
    std::atomic<float>* chinaSizzleParam = nullptr;

    // Dynamics & Master
    std::atomic<float>* compStyleParam  = nullptr;
    std::atomic<float>* compAttackParam = nullptr;
    std::atomic<float>* compPumpParam   = nullptr;
    std::atomic<float>* sparkleParam    = nullptr;
    std::atomic<float>* outputGainParam = nullptr;
    std::atomic<float>* bypassParam     = nullptr;

    // Final Limiter
    std::atomic<float>* limiterModeParam   = nullptr;
    std::atomic<float>* limiterBypassParam = nullptr;

    std::atomic<bool> overheadSyncEnabled { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OverFixAudioProcessor)
};

} // namespace OverFix
