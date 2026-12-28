#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "DSP/EqualizerDSP.h"
#include "DSP/GateDSP.h"
#include "DSP/SaturationDSP.h"
#include "DSP/CompressorDSP.h"
#include "DSP/FinalLimiterDSP.h"
#include "DSP/OutputStripDSP.h"
#include "DSP/InterPluginKickBus.h"

namespace KickFixer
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

            float outS = outL ? outL[i] : 0.0f;
            if (outR) outS = 0.5f * (outS + outR[i]);

            size_t idx = (w + (size_t)i) % Capacity;
            inBuffer[idx]  = inS;
            outBuffer[idx] = outS;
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
            if (outDest) outDest[i] = outBuffer[idx];
        }
        for (size_t i = count; i < numSamples; ++i)
        {
            if (inDest)  inDest[i]  = 0.0f;
            if (outDest) outDest[i] = 0.0f;
        }
    }

private:
    std::array<float, Capacity> inBuffer {};
    std::array<float, Capacity> outBuffer {};
    std::atomic<size_t> writePos { 0 };
};

class KickFixerAudioProcessor : public juce::AudioProcessor
{
public:
    KickFixerAudioProcessor();
    ~KickFixerAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override
    {
        if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
            && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
            return false;

        if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
            return false;

        return true;
    }

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return false; }

    const juce::String getName() const override { return "KickFix (ASANOV-SOUND)"; }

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
    float getGateReductionDb() const noexcept  { return gate.getGainReductionDb(); }
    bool isGateOpen() const noexcept           { return gate.isGateOpen(); }
    float getGateEnvelope() const noexcept     { return gate.getGateEnvelope(); }
    float getGateThreshold() const noexcept    { return gateThresholdParam ? gateThresholdParam->load(std::memory_order_relaxed) : -30.0f; }

    // Final Limiter Parameters & Metrics (Limiter Tab)
    float getFinalLimiterGain() const noexcept       { return finalLimiter.getTargetGainDb(); }
    float getFinalLimiterGR() const noexcept         { return finalLimiter.getGainReductionDb(); }
    float getFinalLimiterOutputPeak() const noexcept { return finalLimiter.getOutputPeak(); }
    FinalLimiterDSP& getFinalLimiter() noexcept              { return finalLimiter; }
    const FinalLimiterDSP& getFinalLimiter() const noexcept  { return finalLimiter; }

    // Equalizer Parameters & Metrics
    float getBodyDb() const noexcept    { return bodyParam ? bodyParam->load(std::memory_order_relaxed) : 0.0f; }
    float getMudDb() const noexcept     { return mudParam ? -mudParam->load(std::memory_order_relaxed) : 0.0f; }
    float getPlasticDb() const noexcept { return plasticParam ? -plasticParam->load(std::memory_order_relaxed) : 0.0f; }
    float getAttackDb() const noexcept  { return attackParam ? attackParam->load(std::memory_order_relaxed) : 0.0f; }
    float getClickDb() const noexcept   { return clickParam ? clickParam->load(std::memory_order_relaxed) : 0.0f; }

    // Saturation Parameters & Metrics
    float getTapeAmount() const noexcept       { return tapeParam ? tapeParam->load(std::memory_order_relaxed) : 0.0f; }
    float getSubAmount() const noexcept        { return subParam  ? subParam->load(std::memory_order_relaxed)  : 0.0f; }
    float getTapeDriveMeter() const noexcept   { return saturation.getTapeDriveMeter(); }
    float getSubEnergyMeter() const noexcept   { return saturation.getSubEnergyMeter(); }
    float getAutoGainComp() const noexcept     { return saturation.getAutoGainComp(); }

    // Compressor Parameters & Metrics
    float getPunchAmount() const noexcept      { return punchParam ? punchParam->load(std::memory_order_relaxed) : 0.0f; }
    float getEnergyAmount() const noexcept     { return energyParam ? energyParam->load(std::memory_order_relaxed) : 50.0f; }
    float getGainReductionDb() const noexcept  { return compressor.getGainReductionDb(); }
    float getCompActivityMeter() const noexcept { return compressor.getCompActivityMeter(); }
    float getReleaseTimeMs() const noexcept    { return compressor.getReleaseTimeMs(); }

    // Final Output Strip Parameters & Metrics
    float getOutputGain() const noexcept             { return outputStrip.getOutputGainDb(); }
    float getOutputStripGR() const noexcept          { return outputStrip.getGainReductionDb(); }
    bool isOutputSafetyActive() const noexcept       { return outputStrip.isSafetyActive(); }
    float getOutputPeakL() const noexcept            { return outputStrip.getPeakL(); }
    float getOutputPeakR() const noexcept            { return outputStrip.getPeakR(); }
    OutputStripDSP& getOutputStrip() noexcept             { return outputStrip; }
    const OutputStripDSP& getOutputStrip() const noexcept { return outputStrip; }

    // Bypasses
    bool isGateBypassed() const noexcept    { return (gateBypassParam && gateBypassParam->load(std::memory_order_relaxed) > 0.5f) || isMasterBypassed(); }
    bool isLimiterBypassed() const noexcept { return (limiterBypassParam && limiterBypassParam->load(std::memory_order_relaxed) > 0.5f) || isMasterBypassed(); }
    bool isEqBypassed() const noexcept      { return (eqBypassParam && eqBypassParam->load(std::memory_order_relaxed) > 0.5f) || isMasterBypassed(); }
    bool isSatBypassed() const noexcept     { return (satBypassParam && satBypassParam->load(std::memory_order_relaxed) > 0.5f) || isMasterBypassed(); }
    bool isCompBypassed() const noexcept    { return (compBypassParam && compBypassParam->load(std::memory_order_relaxed) > 0.5f) || isMasterBypassed(); }
    bool isOutputBypassed() const noexcept  { return (outputBypassParam && outputBypassParam->load(std::memory_order_relaxed) > 0.5f) || isMasterBypassed(); }
    bool isMasterBypassed() const noexcept  { return bypassParam && bypassParam->load(std::memory_order_relaxed) > 0.5f; }
    bool isBypassActive() const noexcept    { return isEqBypassed(); }
    bool isCleanupActive() const noexcept   { return !isEqBypassed(); }

    // Dual Visualizer Sample Getters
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

    // Audio persistence
    const juce::String& getCurrentAudioFilePath() const noexcept { return currentAudioFilePath; }
    void setCurrentAudioFilePath(const juce::String& path)       { currentAudioFilePath = path; }

    // Overall output visualizer
    static constexpr size_t VisualizerBufferSize = 4096;

    void pushVisualizerSamples(const float* const* channelData, int numChannels, int numSamples) noexcept
    {
        if (numSamples <= 0 || numChannels <= 0 || channelData == nullptr)
            return;

        const float* ch0 = channelData[0];
        const float* ch1 = numChannels > 1 ? channelData[1] : ch0;
        size_t w = visualizerWritePos.load(std::memory_order_relaxed);

        for (int i = 0; i < numSamples; ++i)
        {
            float s = 0.5f * (ch0[i] + ch1[i]);
            visualizerBuffer[(w + (size_t)i) % VisualizerBufferSize] = s;
        }

        visualizerWritePos.store((w + (size_t)numSamples) % VisualizerBufferSize, std::memory_order_release);
    }

    void getLatestAudioSamples(float* dest, size_t numSamples) const noexcept
    {
        if (dest == nullptr || numSamples == 0)
            return;

        size_t count = std::min(numSamples, VisualizerBufferSize);
        size_t w = visualizerWritePos.load(std::memory_order_acquire);

        for (size_t i = 0; i < count; ++i)
        {
            size_t idx = (w + VisualizerBufferSize - count + i) % VisualizerBufferSize;
            dest[i] = visualizerBuffer[idx];
        }

        for (size_t i = count; i < numSamples; ++i)
            dest[i] = 0.0f;
    }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    juce::AudioProcessorValueTreeState apvts;
    GateDSP gate;
    EqualizerDSP dsp;
    SaturationDSP saturation;
    CompressorDSP compressor;
    FinalLimiterDSP finalLimiter;
    OutputStripDSP outputStrip;

    std::atomic<float>* gateTightnessParam    = nullptr;
    std::atomic<float>* gateThresholdParam    = nullptr;
    std::atomic<float>* limiterModeParam      = nullptr;
    std::atomic<float>* limiterBypassParam    = nullptr;
    std::atomic<float>* finalLimiterGainParam = nullptr;
    std::atomic<float>* bodyParam             = nullptr;
    std::atomic<float>* mudParam              = nullptr;
    std::atomic<float>* plasticParam          = nullptr;
    std::atomic<float>* attackParam           = nullptr;
    std::atomic<float>* clickParam            = nullptr;
    std::atomic<float>* tapeParam             = nullptr;
    std::atomic<float>* subParam              = nullptr;
    std::atomic<float>* punchParam            = nullptr;
    std::atomic<float>* energyParam           = nullptr;
    std::atomic<float>* compStyleParam        = nullptr;
    std::atomic<float>* outputGainParam       = nullptr;
    std::atomic<float>* gateBypassParam       = nullptr;
    std::atomic<float>* eqBypassParam         = nullptr;
    std::atomic<float>* satBypassParam        = nullptr;
    std::atomic<float>* compBypassParam       = nullptr;
    std::atomic<float>* outputBypassParam     = nullptr;
    std::atomic<float>* bypassParam           = nullptr;

    DualVisualizerBuffer finalLimiterVisualizerBuffer;
    DualVisualizerBuffer satVisualizerBuffer;
    DualVisualizerBuffer compVisualizerBuffer;
    DualVisualizerBuffer outputVisualizerBuffer;

    juce::String currentAudioFilePath;

    juce::AudioBuffer<float> scratchBuffer;

    std::array<float, VisualizerBufferSize> visualizerBuffer {};
    std::atomic<size_t> visualizerWritePos { 0 };

    // Real-time kick onset tracking for InterPluginKickBus
    float kickPrevEnvelope = 0.0f;
    int kickOnsetHoldoff = 0;
    int kickMinHoldoffSamples = 2000;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KickFixerAudioProcessor)
};

} // namespace KickFixer
