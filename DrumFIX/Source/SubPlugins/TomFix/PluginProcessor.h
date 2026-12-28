#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "DSP/GateDSP.h"
#include "DSP/FinalLimiterDSP.h"
#include "DSP/EqualizerDSP.h"
#include "DSP/SaturationDSP.h"
#include "DSP/CompressorDSP.h"
#include "DSP/OutputStripDSP.h"
#include "TomsSyncBus.h"

namespace TomFix
{

// Lock-free ring buffer for visualizer component (Input vs Output waveform comparison)
class DualVisualizerBuffer
{
public:
    static constexpr size_t Capacity = 4096;

    void push(const float* inL, const float* inR, const float* outL, const float* outR, int numSamples) noexcept
    {
        if (numSamples <= 0)
            return;

        size_t w = writePos.load(std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            float inS = inL ? inL[i] : 0.0f;
            if (inR) inS = 0.5f * (inS + inR[i]);

            float outSL = outL ? outL[i] : 0.0f;
            float outSR = outR ? outR[i] : outSL;

            size_t idx = (w + (size_t)i) % Capacity;
            inBuffer[idx]   = inS;
            outBuffer[idx]  = outSL;
            outBufferR[idx] = outSR;
        }
        writePos.store((w + (size_t)numSamples) % Capacity, std::memory_order_release);
    }

    void getSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        if (numSamples == 0)
            return;

        size_t count = std::min(numSamples, Capacity);
        size_t w = writePos.load(std::memory_order_acquire);

        for (size_t i = 0; i < count; ++i)
        {
            size_t idx = (w + Capacity - count + i) % Capacity;
            if (inDest)  inDest[i]  = inBuffer[idx];
            if (outDest) outDest[i] = 0.5f * (outBuffer[idx] + outBufferR[idx]);
        }
        for (size_t i = count; i < numSamples; ++i)
        {
            if (inDest)  inDest[i]  = 0.0f;
            if (outDest) outDest[i] = 0.0f;
        }
    }

    void getStereoOutputSamples(float* destL, float* destR, size_t numSamples) const noexcept
    {
        if (numSamples == 0)
            return;

        size_t count = std::min(numSamples, Capacity);
        size_t w = writePos.load(std::memory_order_acquire);

        for (size_t i = 0; i < count; ++i)
        {
            size_t idx = (w + Capacity - count + i) % Capacity;
            if (destL) destL[i] = outBuffer[idx];
            if (destR) destR[i] = outBufferR[idx];
        }
        for (size_t i = count; i < numSamples; ++i)
        {
            if (destL) destL[i] = 0.0f;
            if (destR) destR[i] = 0.0f;
        }
    }

private:
    std::array<float, Capacity> inBuffer {};
    std::array<float, Capacity> outBuffer {};
    std::array<float, Capacity> outBufferR {};
    std::atomic<size_t> writePos { 0 };
};

class TomFixAudioProcessor : public juce::AudioProcessor
{
public:
    TomFixAudioProcessor();
    ~TomFixAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override
    {
        const auto& mainIn  = layouts.getMainInputChannelSet();
        const auto& mainOut = layouts.getMainOutputChannelSet();

        if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
            return false;

        // Mono -> Mono, Mono -> Stereo (crucial for tom panning on mono tracks in DAWs!), Stereo -> Stereo
        if (mainIn == juce::AudioChannelSet::mono() && (mainOut == juce::AudioChannelSet::mono() || mainOut == juce::AudioChannelSet::stereo()))
            return true;

        if (mainIn == juce::AudioChannelSet::stereo() && mainOut == juce::AudioChannelSet::stereo())
            return true;

        return false;
    }

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return false; }

    const juce::String getName() const override { return "TomFIX (ASANOV-SOUND)"; }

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

    // Gate Parameters & Metrics
    float getGateTightness() const noexcept    { return gateTightnessParam ? gateTightnessParam->load(std::memory_order_relaxed) : 0.0f; }
    float getGateTune() const noexcept         { return gateTuneParam ? gateTuneParam->load(std::memory_order_relaxed) : 120.0f; }
    float getGateReductionDb() const noexcept  { return gate.getGainReductionDb(); }
    bool isGateOpen() const noexcept           { return gate.isGateOpen(); }
    float getGateEnvelope() const noexcept     { return gate.getGateEnvelope(); }
    float getGateThreshold() const noexcept    { return gateThresholdParam ? gateThresholdParam->load(std::memory_order_relaxed) : -30.0f; }

    // Final Limiter Parameters & Metrics (Tab 1: LIMIT)
    float getFinalLimiterGain() const noexcept       { return finalLimiter.getTargetGainDb(); }
    float getFinalLimiterGR() const noexcept         { return finalLimiter.getGainReductionDb(); }
    float getFinalLimiterOutputPeak() const noexcept { return finalLimiter.getOutputPeak(); }
    FinalLimiterDSP& getFinalLimiter() noexcept              { return finalLimiter; }
    const FinalLimiterDSP& getFinalLimiter() const noexcept  { return finalLimiter; }

    // Audio persistence for WAV track profiling
    const juce::String& getCurrentAudioFilePath() const noexcept { return currentAudioFilePath; }
    void setCurrentAudioFilePath(const juce::String& path)       { currentAudioFilePath = path; }

    // Equalizer Parameters & Metrics (Tab 2: EQ)
    float getBodyDb() const noexcept    { return bodyParam ? bodyParam->load(std::memory_order_relaxed) : 0.0f; }
    float getMudCutDb() const noexcept  { return mudCutParam ? -mudCutParam->load(std::memory_order_relaxed) : 0.0f; }
    float getAttackDb() const noexcept  { return attackParam ? attackParam->load(std::memory_order_relaxed) : 0.0f; }
    float getClickDb() const noexcept   { return clickParam ? clickParam->load(std::memory_order_relaxed) : 0.0f; }
    EqualizerDSP& getEqualizer() noexcept { return eq; }
    const EqualizerDSP& getEqualizer() const noexcept { return eq; }

    // Console Saturation Parameters & Metrics (Tab 3: SAT)
    float getSatDrive() const noexcept         { return satDriveParam ? satDriveParam->load(std::memory_order_relaxed) : 0.0f; }
    float getSatDriveMeter() const noexcept    { return saturation.getDriveMeter(); }
    float getAutoGainComp() const noexcept     { return saturation.getAutoGainComp(); }

    // Compressor Parameters & Metrics (Tab 4: COMP)
    float getPunchAmount() const noexcept      { return punchParam ? punchParam->load(std::memory_order_relaxed) : 0.0f; }
    float getEnergyAmount() const noexcept     { return energyParam ? energyParam->load(std::memory_order_relaxed) : 50.0f; }
    float getCompGainReductionDb() const noexcept { return compressor.getGainReductionDb(); }
    float getCompActivityMeter() const noexcept   { return compressor.getCompActivityMeter(); }
    float getCompReleaseTimeMs() const noexcept   { return compressor.getReleaseTimeMs(); }

    // Output Strip Parameters & Metrics (Tab 5: VOL)
    float getOutputGain() const noexcept             { return outputStrip.getOutputGainDb(); }
    float getOutputStripGR() const noexcept          { return outputStrip.getGainReductionDb(); }
    bool isOutputSafetyActive() const noexcept       { return outputStrip.isSafetyActive(); }
    float getOutputPeakL() const noexcept            { return outputStrip.getPeakL(); }
    float getOutputPeakR() const noexcept            { return outputStrip.getPeakR(); }
    TomPanMode getPanMode() const noexcept           { return outputStrip.getPanMode(); }
    OutputStripDSP& getOutputStrip() noexcept        { return outputStrip; }
    const OutputStripDSP& getOutputStrip() const noexcept { return outputStrip; }

    // Bypasses
    bool isGateBypassed() const noexcept    { return (gateBypassParam && gateBypassParam->load(std::memory_order_relaxed) > 0.5f) || isMasterBypassed(); }
    bool isLimiterBypassed() const noexcept { return (limiterBypassParam && limiterBypassParam->load(std::memory_order_relaxed) > 0.5f) || isMasterBypassed(); }
    bool isEqBypassed() const noexcept      { return (eqBypassParam && eqBypassParam->load(std::memory_order_relaxed) > 0.5f) || isMasterBypassed(); }
    bool isSatBypassed() const noexcept     { return (satBypassParam && satBypassParam->load(std::memory_order_relaxed) > 0.5f) || isMasterBypassed(); }
    bool isCompBypassed() const noexcept    { return (compBypassParam && compBypassParam->load(std::memory_order_relaxed) > 0.5f) || isMasterBypassed(); }
    bool isOutputBypassed() const noexcept  { return (outputBypassParam && outputBypassParam->load(std::memory_order_relaxed) > 0.5f) || isMasterBypassed(); }
    bool isMasterBypassed() const noexcept  { return bypassParam && bypassParam->load(std::memory_order_relaxed) > 0.5f; }

    uint64_t getInstanceId() const noexcept { return instanceId; }

    bool isTomSyncEnabled() const noexcept { return tomSyncEnabled.load(std::memory_order_relaxed); }
    void setTomSyncEnabled(bool enabled) noexcept { tomSyncEnabled.store(enabled, std::memory_order_relaxed); }

    // Dual Visualizer Sample Getters
    void getLatestGateSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        gateVisualizerBuffer.getSamples(inDest, outDest, numSamples);
    }

    void getLatestFinalLimiterSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        finalLimiterVisualizerBuffer.getSamples(inDest, outDest, numSamples);
    }

    void getLatestSaturationSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        satVisualizerBuffer.getSamples(inDest, outDest, numSamples);
    }

    void getLatestCompressorSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        compVisualizerBuffer.getSamples(inDest, outDest, numSamples);
    }

    void getLatestOutputSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        outputVisualizerBuffer.getSamples(inDest, outDest, numSamples);
    }

    void getLatestOutputStereoSamples(float* destL, float* destR, size_t numSamples) const noexcept
    {
        outputVisualizerBuffer.getStereoOutputSamples(destL, destR, numSamples);
    }

    // Spectrum Analyzer FFT helper buffer
    void getVisualizerFftData(float* dest, size_t numSamples) const noexcept
    {
        if (numSamples == 0 || dest == nullptr) return;
        size_t count = std::min(numSamples, VisualizerBufferSize);
        size_t w = visualizerWritePos.load(std::memory_order_acquire);
        for (size_t i = 0; i < count; ++i)
        {
            size_t idx = (w + VisualizerBufferSize - count + i) % VisualizerBufferSize;
            dest[i] = visualizerFifo[idx];
        }
        for (size_t i = count; i < numSamples; ++i)
            dest[i] = 0.0f;
    }

private:
    static constexpr size_t VisualizerBufferSize = 4096;
    std::array<float, VisualizerBufferSize> visualizerFifo {};
    std::atomic<size_t> visualizerWritePos { 0 };

    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    // Parameter pointers
    std::atomic<float>* gateTightnessParam = nullptr;
    std::atomic<float>* gateThresholdParam = nullptr;
    std::atomic<float>* gateTuneParam      = nullptr;
    std::atomic<float>* limiterModeParam   = nullptr;
    std::atomic<float>* bodyParam          = nullptr;
    std::atomic<float>* mudCutParam        = nullptr;
    std::atomic<float>* attackParam        = nullptr;
    std::atomic<float>* clickParam         = nullptr;
    std::atomic<float>* satDriveParam      = nullptr;
    std::atomic<float>* punchParam         = nullptr;
    std::atomic<float>* energyParam        = nullptr;
    std::atomic<float>* compStyleParam     = nullptr;
    std::atomic<float>* outputGainParam    = nullptr;
    std::atomic<float>* panModeParam       = nullptr;

    std::atomic<float>* gateBypassParam    = nullptr;
    std::atomic<float>* limiterBypassParam = nullptr;
    std::atomic<float>* eqBypassParam      = nullptr;
    std::atomic<float>* satBypassParam     = nullptr;
    std::atomic<float>* compBypassParam    = nullptr;
    std::atomic<float>* outputBypassParam  = nullptr;
    std::atomic<float>* bypassParam        = nullptr;

    // DSP Engine Modules
    GateDSP         gate;
    FinalLimiterDSP finalLimiter;
    EqualizerDSP    eq;
    SaturationDSP   saturation;
    CompressorDSP   compressor;
    OutputStripDSP  outputStrip;

    // Dual Visualizer Buffers
    DualVisualizerBuffer gateVisualizerBuffer;
    DualVisualizerBuffer finalLimiterVisualizerBuffer;
    DualVisualizerBuffer satVisualizerBuffer;
    DualVisualizerBuffer compVisualizerBuffer;
    DualVisualizerBuffer outputVisualizerBuffer;

    juce::String currentAudioFilePath;
    juce::AudioBuffer<float> scratchBuffer;
    uint64_t instanceId { 0 };
    std::atomic<bool> tomSyncEnabled { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TomFixAudioProcessor)
};

} // namespace TomFix
