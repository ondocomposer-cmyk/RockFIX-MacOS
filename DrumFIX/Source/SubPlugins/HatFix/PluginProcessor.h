#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "DSP/FinalLimiterDSP.h"
#include "DSP/EqualizerDSP.h"
#include "DSP/CompressorDSP.h"
#include "DSP/OutputStripDSP.h"

namespace HatFix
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

class HatFixAudioProcessor : public juce::AudioProcessor
{
public:
    HatFixAudioProcessor();
    ~HatFixAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override
    {
        const auto& mainIn  = layouts.getMainInputChannelSet();
        const auto& mainOut = layouts.getMainOutputChannelSet();

        if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
            return false;

        // Mono -> Mono, Mono -> Stereo (crucial for hi-hat panning on mono tracks in DAWs!), Stereo -> Stereo
        if (mainIn == juce::AudioChannelSet::mono() && (mainOut == juce::AudioChannelSet::mono() || mainOut == juce::AudioChannelSet::stereo()))
            return true;

        if (mainIn == juce::AudioChannelSet::stereo() && mainOut == juce::AudioChannelSet::stereo())
            return true;

        return false;
    }

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return false; }

    const juce::String getName() const override { return "HatFIX (ASANOV-SOUND)"; }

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

    void setCurrentAudioFilePath(const juce::String& path) { currentAudioFilePath = path; }
    juce::String getCurrentAudioFilePath() const { return currentAudioFilePath; }

    // Final Limiter Module & Telemetry
    FinalLimiterDSP& getFinalLimiter() noexcept { return finalLimiter; }
    const FinalLimiterDSP& getFinalLimiter() const noexcept { return finalLimiter; }
    DualVisualizerBuffer& getLimiterVisualizerBuffer() noexcept { return limiterVisualizerBuffer; }

    // Equalizer Module & Spectrum
    EqualizerDSP& getEqualizer() noexcept { return eq; }
    const EqualizerDSP& getEqualizer() const noexcept { return eq; }
    void pushEqFftSample(float s) noexcept
    {
        size_t w = eqFftWritePos.load(std::memory_order_relaxed);
        eqFftFifo[w % eqFftFifo.size()] = s;
        eqFftWritePos.store(w + 1, std::memory_order_release);
    }
    void readEqFftBlock(float* dest, size_t numSamples) noexcept
    {
        size_t w = eqFftWritePos.load(std::memory_order_acquire);
        for (size_t i = 0; i < numSamples; ++i)
        {
            size_t idx = (w + eqFftFifo.size() - numSamples + i) % eqFftFifo.size();
            dest[i] = eqFftFifo[idx];
        }
    }

    // FET Compressor Module & Telemetry
    CompressorDSP& getCompressor() noexcept { return compressor; }
    const CompressorDSP& getCompressor() const noexcept { return compressor; }
    DualVisualizerBuffer& getCompVisualizerBuffer() noexcept { return compVisualizerBuffer; }

    // Master Output Strip & Telemetry
    OutputStripDSP& getOutputStrip() noexcept { return outputStrip; }
    const OutputStripDSP& getOutputStrip() const noexcept { return outputStrip; }
    DualVisualizerBuffer& getOutputVisualizerBuffer() noexcept { return outputVisualizerBuffer; }

    // Peak levels
    float getInputPeak()   const noexcept { return inputPeakMeter.load(std::memory_order_relaxed); }
    float getOutputPeak()  const noexcept { return outputPeakMeter.load(std::memory_order_relaxed); }
    float getOutputPeakL() const noexcept { return outputPeakMeterL.load(std::memory_order_relaxed); }
    float getOutputPeakR() const noexcept { return outputPeakMeterR.load(std::memory_order_relaxed); }

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::AudioProcessorValueTreeState apvts;

    // DSP Processing Modules
    FinalLimiterDSP finalLimiter;
    EqualizerDSP    eq;
    CompressorDSP   compressor;
    OutputStripDSP  outputStrip;

    // Telemetry & Visualizer Buffers
    DualVisualizerBuffer limiterVisualizerBuffer;
    DualVisualizerBuffer compVisualizerBuffer;
    DualVisualizerBuffer outputVisualizerBuffer;

    static constexpr size_t EqFftFifoSize = 4096;
    std::array<float, EqFftFifoSize> eqFftFifo {};
    std::atomic<size_t> eqFftWritePos { 0 };

    juce::AudioBuffer<float> scratchBuffer;

    // Atomic Meters
    std::atomic<float> inputPeakMeter   { 0.0f };
    std::atomic<float> outputPeakMeter  { 0.0f };
    std::atomic<float> outputPeakMeterL { 0.0f };
    std::atomic<float> outputPeakMeterR { 0.0f };

    // Parameter pointers
    std::atomic<float>* limiterModeParam   = nullptr;
    std::atomic<float>* limiterLevelParam  = nullptr;
    std::atomic<float>* lowCutFreqParam    = nullptr;
    std::atomic<float>* cutKickParam       = nullptr;
    std::atomic<float>* cutSnareParam      = nullptr;
    std::atomic<float>* eqBodyParam        = nullptr;
    std::atomic<float>* eqClickParam       = nullptr;
    std::atomic<float>* eqRingParam        = nullptr;
    std::atomic<float>* eqOpenDynParam     = nullptr;
    std::atomic<float>* stickSoftParam     = nullptr;
    std::atomic<float>* ringTamerParam     = nullptr;
    std::atomic<float>* brightGainParam    = nullptr;
    std::atomic<float>* compFaderParam     = nullptr;
    std::atomic<float>* compStyleParam     = nullptr;
    std::atomic<float>* outputGainParam    = nullptr;

    std::atomic<float>* limiterBypassParam = nullptr;
    std::atomic<float>* eqBypassParam      = nullptr;
    std::atomic<float>* compBypassParam    = nullptr;
    std::atomic<float>* outputBypassParam  = nullptr;
    std::atomic<float>* bypassParam        = nullptr;

    juce::String currentAudioFilePath;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HatFixAudioProcessor)
};

} // namespace HatFix
