#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "DSP/DrumBusFixDSP.h"
#include <array>
#include <atomic>

namespace DrumBusFix
{

class DrumBusFixAudioProcessor : public juce::AudioProcessor
{
public:
    DrumBusFixAudioProcessor();
    ~DrumBusFixAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return false; }

    const juce::String getName() const override { return "DrumBusFIX"; }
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

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override
    {
        if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
            return false;
        if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::stereo())
            return false;
        return true;
    }

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    DrumBusFixEngine& getDSP() noexcept { return dsp; }

    float getGainReductionDb() const noexcept { return dsp.getGainReductionDb(); }
    float getDynamicMudCutDb() const noexcept { return dsp.getDynamicMudCutDb(); }
    float getClipActivity() const noexcept    { return dsp.getClipActivity(); }
    float getInPeakL() const noexcept         { return dsp.getInPeakL(); }
    float getInPeakR() const noexcept         { return dsp.getInPeakR(); }
    float getOutPeakL() const noexcept        { return postGainPeakL.load(std::memory_order_relaxed); }
    float getOutPeakR() const noexcept        { return postGainPeakR.load(std::memory_order_relaxed); }
    float getOutputGain() const noexcept      { return outputGainParam ? outputGainParam->load(std::memory_order_relaxed) : 75.0f; }

    static constexpr int visualizerWaveformSize = 512;
    void copyVisualizerWaveform(std::array<float, visualizerWaveformSize>& dest) const noexcept
    {
        for (size_t i = 0; i < (size_t)visualizerWaveformSize; ++i)
            dest[i] = visWaveformBuffer[i].load(std::memory_order_relaxed);
    }

private:
    juce::AudioProcessorValueTreeState apvts;
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    DrumBusFixEngine dsp;
    std::atomic<float>* bypassParam = nullptr;
    std::atomic<float>* outputGainParam = nullptr;

    std::atomic<float> postGainPeakL { 0.0f };
    std::atomic<float> postGainPeakR { 0.0f };

    // Visualizer thread-safe telemetry buffers
    std::array<std::atomic<float>, visualizerWaveformSize> visWaveformBuffer {};
    size_t visWaveformWritePos = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrumBusFixAudioProcessor)
};

} // namespace DrumBusFix
