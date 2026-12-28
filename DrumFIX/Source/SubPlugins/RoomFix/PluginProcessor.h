#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "DSP/RoomFixDSP.h"

namespace RoomFix
{

class RoomFixAudioProcessor : public juce::AudioProcessor
{
public:
    RoomFixAudioProcessor();
    ~RoomFixAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override
    {
        if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
            return false;
        return (layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo() ||
                layouts.getMainInputChannelSet() == juce::AudioChannelSet::mono());
    }

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return false; }

    const juce::String getName() const override { return "RoomFIX (ASANOV-SOUND)"; }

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
    RoomFixDSP& getDSP() noexcept { return dsp; }

    bool isBypassed() const noexcept
    {
        return bypassParam != nullptr && bypassParam->load(std::memory_order_relaxed) > 0.5f;
    }

    float getGainReductionDb() const noexcept
    {
        return dsp.getGainReductionDb();
    }

    void getLatestAudioSamples(float* dest, int numSamples) const noexcept
    {
        dsp.getLatestInputSamples(dest, numSamples);
    }

    void getLatestSaturationSamples(float* destIn, float* destOut, int numSamples) const noexcept
    {
        dsp.getLatestOutputSamples(destIn, destOut, numSamples);
    }

    void getLatestCompressorSamples(float* destIn, float* destOut, int numSamples) const noexcept
    {
        dsp.getLatestOutputSamples(destIn, destOut, numSamples);
    }

    void getLatestErSamples(float* destIn, float* destOut, int numSamples) const noexcept
    {
        dsp.getLatestErSamples(destIn, destOut, numSamples);
    }

    int getRoomSource() const noexcept
    {
        return (sourceParam != nullptr) ? (int)std::round(sourceParam->load(std::memory_order_relaxed)) : 0;
    }

    float getRoomSizeMs() const noexcept
    {
        return (roomSizeParam != nullptr) ? roomSizeParam->load(std::memory_order_relaxed) : 35.0f;
    }

    float getStereoSpread() const noexcept
    {
        return (stereoSpreadParam != nullptr) ? stereoSpreadParam->load(std::memory_order_relaxed) : 100.0f;
    }

    bool isDrumBusActive() const noexcept
    {
        return dsp.isDrumBusActive();
    }

    float getDrumBusPeak() const noexcept
    {
        return dsp.getDrumBusPeak();
    }

    float getOutputPeakL() const noexcept
    {
        return dsp.getOutPeakL();
    }

    float getOutputPeakR() const noexcept
    {
        return dsp.getOutPeakR();
    }

    float getCrushNorm() const noexcept
    {
        return (crushParam != nullptr) ? (crushParam->load(std::memory_order_relaxed) * 0.01f) : 0.40f;
    }

    float getEqHpf() const noexcept { return eqHpfParam != nullptr ? eqHpfParam->load(std::memory_order_relaxed) : 80.0f; }
    float getEqBell1() const noexcept { return eqBell1Param != nullptr ? eqBell1Param->load(std::memory_order_relaxed) : 2.5f; }
    float getEqBell2() const noexcept { return eqBell2Param != nullptr ? eqBell2Param->load(std::memory_order_relaxed) : 3.0f; }
    float getEqBell3() const noexcept { return eqBell3Param != nullptr ? eqBell3Param->load(std::memory_order_relaxed) : 2.5f; }
    float getEqBell4() const noexcept { return eqBell4Param != nullptr ? eqBell4Param->load(std::memory_order_relaxed) : 2.0f; }
    float getEqBell5() const noexcept { return eqBell5Param != nullptr ? eqBell5Param->load(std::memory_order_relaxed) : 3.0f; }
    float getEqLpfFreq() const noexcept
    {
        float lpfVal = (eqLpfParam != nullptr) ? eqLpfParam->load(std::memory_order_relaxed) : 53.4f;
        return 18000.0f - (lpfVal * 0.01f) * 14000.0f;
    }

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    RoomFixDSP dsp;
    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float>* panWidthParam     = nullptr;
    std::atomic<float>* sourceParam       = nullptr;
    std::atomic<float>* roomSizeParam     = nullptr;
    std::atomic<float>* stereoSpreadParam = nullptr;
    std::atomic<float>* compStyleParam    = nullptr;
    std::atomic<float>* modeParam         = nullptr;
    std::atomic<float>* crushParam        = nullptr;
    std::atomic<float>* levelParam        = nullptr;
    std::atomic<float>* chorusSwellParam  = nullptr;
    std::atomic<float>* bypassParam       = nullptr;

    // 7-Band EQ Parameters
    std::atomic<float>* eqHpfParam        = nullptr;
    std::atomic<float>* eqBell1Param      = nullptr;
    std::atomic<float>* eqBell2Param      = nullptr;
    std::atomic<float>* eqBell3Param      = nullptr;
    std::atomic<float>* eqBell4Param      = nullptr;
    std::atomic<float>* eqBell5Param      = nullptr;
    std::atomic<float>* eqLpfParam        = nullptr;

    juce::String currentAudioFilePath;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RoomFixAudioProcessor)
};

} // namespace RoomFix
