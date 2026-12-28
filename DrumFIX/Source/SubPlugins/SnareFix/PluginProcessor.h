#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "DSP/EqualizerDSP.h"
#include "DSP/GateDSP.h"
#include "DSP/SaturationDSP.h"
#include "DSP/CompressorDSP.h"
#include "DSP/AutoVolumeDSP.h"
#include "DSP/OutputStripDSP.h"
#include "InterPluginSnareBus.h"
#include "InterPluginSnareHitBus.h"
#include "ARA/SnareFixDocumentController.h"

namespace SnareFix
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

class SnareFixAudioProcessor : public juce::AudioProcessor
#if JucePlugin_Enable_ARA
                             , public juce::AudioProcessorARAExtension
#endif
{
public:
    SnareFixAudioProcessor();
    ~SnareFixAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return false; }

    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override
    {
#if JucePlugin_Enable_ARA
        if (isBoundToARA())
        {
            double tail = 0.0;
            if (getTailLengthSecondsForARA(tail))
                return tail;
        }
#endif
        return 0.0;
    }

#if JucePlugin_Enable_ARA
    bool isAraBound() const noexcept { return isBoundToARA(); }

    std::vector<juce::ARAAudioSource*> getAraAudioSources()
    {
        if (!isBoundToARA())
            return {};

        std::vector<juce::ARAAudioSource*> sources;
        auto addSource = [&sources](juce::ARAAudioSource* s) {
            if (s != nullptr)
            {
                if (std::find(sources.begin(), sources.end(), s) == sources.end())
                    sources.push_back(s);
            }
        };

        // 1. Check PlaybackRenderer regions
        if (auto* pr = getPlaybackRenderer<juce::ARAPlaybackRenderer>())
        {
            for (auto* reg : pr->getPlaybackRegions<juce::ARAPlaybackRegion>())
            {
                if (reg != nullptr)
                {
                    if (auto* mod = reg->getAudioModification<juce::ARAAudioModification>())
                        addSource(mod->getAudioSource<juce::ARAAudioSource>());
                }
            }
        }

        // 2. Check EditorRenderer regions
        if (auto* er = getEditorRenderer<juce::ARAEditorRenderer>())
        {
            for (auto* reg : er->getPlaybackRegions<juce::ARAPlaybackRegion>())
            {
                if (reg != nullptr)
                {
                    if (auto* mod = reg->getAudioModification<juce::ARAAudioModification>())
                        addSource(mod->getAudioSource<juce::ARAAudioSource>());
                }
            }
        }

        // 3. Check Document Controller directly
        if (auto* dc = getDocumentController())
        {
            if (auto* doc = dc->getDocument<juce::ARADocument>())
            {
                for (auto* s : doc->getAudioSources<juce::ARAAudioSource>())
                    addSource(s);

                for (auto* rs : doc->getRegionSequences<juce::ARARegionSequence>())
                {
                    if (rs != nullptr)
                    {
                        for (auto* reg : rs->getPlaybackRegions<juce::ARAPlaybackRegion>())
                        {
                            if (reg != nullptr)
                            {
                                if (auto* mod = reg->getAudioModification<juce::ARAAudioModification>())
                                    addSource(mod->getAudioSource<juce::ARAAudioSource>());
                            }
                        }
                    }
                }
            }
        }

        return sources;
    }

    int getAraSourceCount()
    {
        return (int)getAraAudioSources().size();
    }
#else
    bool isAraBound() const noexcept { return false; }
    int getAraSourceCount() const noexcept { return 0; }
#endif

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

    // Saturation Parameters & Metrics
    float getTapeAmount() const noexcept       { return tapeParam ? tapeParam->load(std::memory_order_relaxed) : 0.0f; }
    float getTapeDriveMeter() const noexcept   { return saturation.getTapeDriveMeter(); }

    // Compressor Parameters & Metrics
    float getPunchAmount() const noexcept      { return punchParam ? punchParam->load(std::memory_order_relaxed) : 0.0f; }
    float getEnergyAmount() const noexcept     { return energyParam ? energyParam->load(std::memory_order_relaxed) : 50.0f; }
    float getGainReductionDb() const noexcept  { return compressor.getGainReductionDb(); }
    float getCompActivityMeter() const noexcept { return compressor.getCompActivityMeter(); }

    // Equalizer Parameters
    float getBodyDb() const noexcept   { return bodyParam ? bodyParam->load(std::memory_order_relaxed) : 0.0f; }
    float getBoxDb() const noexcept    { return boxParam ? -boxParam->load(std::memory_order_relaxed) : 0.0f; }
    float getBiteDb() const noexcept   { return biteParam ? biteParam->load(std::memory_order_relaxed) : 0.0f; }
    float getAttackDb() const noexcept { return attackParam ? attackParam->load(std::memory_order_relaxed) : 0.0f; }
    float getWiresDb() const noexcept  { return wiresParam ? wiresParam->load(std::memory_order_relaxed) : 0.0f; }

    // Auto Volume RMS Leveler (АВТОГРОМКОСТЬ / Leveler)
    AutoVolumeDSP& getAutoVolume() noexcept { return autoVolume; }
    float getAutoVolumeGainDeltaDb() const noexcept { return autoVolume.getCurrentGainDeltaDb(); }
    float getAutoVolumeOutputPeak() const noexcept  { return autoVolume.getOutputPeak(); }

    // State Persistence & Analysis Tracking
    const juce::String& getCurrentAudioFilePath() const noexcept { return currentAudioFilePath; }
    void setCurrentAudioFilePath(const juce::String& path) { currentAudioFilePath = path; isAnalysisLoaded = true; }
    bool getIsAnalysisLoaded() const noexcept { return isAnalysisLoaded || autoVolume.hasAnalysis(); }
    bool getIsRestoredFromProject() const noexcept { return isRestoredFromProject; }
    float getCalculatedGainDb() const noexcept { return calculatedGainDb; }

    // Final Output Strip (VOL)
    OutputStripDSP& getOutputStrip() noexcept { return outputStrip; }
    float getOutputGain() const noexcept      { return outputGainParam ? outputGainParam->load(std::memory_order_relaxed) : 75.0f; }
    float getOutputPeakL() const noexcept     { return outputStrip.getOutputPeakL(); }
    float getOutputPeakR() const noexcept     { return outputStrip.getOutputPeakR(); }
    float getOutputStripGR() const noexcept   { return outputStrip.getGainReductionDb(); }

    // Visualizer Buffers
    void getDualVisualizerSamples(DualVisualizerBuffer& target, float* inDest, float* outDest, size_t numSamples) const
    {
        target.getSamples(inDest, outDest, numSamples);
    }

    void getLatestSaturationSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        satBuffer.getSamples(inDest, outDest, numSamples);
    }

    void getLatestCompressorSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        compBuffer.getSamples(inDest, outDest, numSamples);
    }

    void getLatestAutoVolSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        autoVolBuffer.getSamples(inDest, outDest, numSamples);
    }

    void getLatestOutputSamples(float* inDest, float* outDest, size_t numSamples) const noexcept
    {
        outputBuffer.getSamples(inDest, outDest, numSamples);
    }

    DualVisualizerBuffer gateBuffer;
    DualVisualizerBuffer compBuffer;
    DualVisualizerBuffer satBuffer;
    DualVisualizerBuffer autoVolBuffer;
    DualVisualizerBuffer outputBuffer;

    void getLatestAudioSamples(float* dest, int numSamples)
    {
        if (numSamples <= 0 || dest == nullptr) return;
        const int ringSize = (int)waveformRingBuffer.size();
        const int readStart = (ringWritePos - numSamples + ringSize) % ringSize;
        for (int i = 0; i < numSamples; ++i)
        {
            dest[i] = waveformRingBuffer[(size_t)((readStart + i) % ringSize)];
        }
    }

    void getLatestInputSamples(float* dest, int numSamples)
    {
        if (numSamples <= 0 || dest == nullptr) return;
        const int ringSize = (int)inputWaveformRing.size();
        const int readStart = (inputRingWritePos - numSamples + ringSize) % ringSize;
        for (int i = 0; i < numSamples; ++i)
        {
            dest[i] = inputWaveformRing[(size_t)((readStart + i) % ringSize)];
        }
    }

    void getLatestOutputSamples(float* dest, int numSamples)
    {
        if (numSamples <= 0 || dest == nullptr) return;
        const int ringSize = (int)outputWaveformRing.size();
        const int readStart = (outputRingWritePos - numSamples + ringSize) % ringSize;
        for (int i = 0; i < numSamples; ++i)
        {
            dest[i] = outputWaveformRing[(size_t)((readStart + i) % ringSize)];
        }
    }

    void getLatestFftSamples(float* dest, int numSamples)
    {
        if (numSamples <= 0 || dest == nullptr) return;
        const int ringSize = (int)fftRingBuffer.size();
        const int readStart = (fftRingWritePos - numSamples + ringSize) % ringSize;
        for (int i = 0; i < numSamples; ++i)
        {
            dest[i] = fftRingBuffer[(size_t)((readStart + i) % ringSize)];
        }
    }

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

    // DSP Processors
    GateDSP gate;
    EqualizerDSP equalizer;
    SaturationDSP saturation;
    CompressorDSP compressor;
    AutoVolumeDSP autoVolume;
    OutputStripDSP outputStrip;

    // State Persistence
    juce::String currentAudioFilePath;
    bool isAnalysisLoaded = false;
    bool isRestoredFromProject = false;
    float calculatedGainDb = 0.0f;

    // Parameter Pointers
    std::atomic<float>* gateTightnessParam = nullptr;
    std::atomic<float>* gateThresholdParam = nullptr;
    std::atomic<float>* bodyParam          = nullptr;
    std::atomic<float>* boxParam           = nullptr;
    std::atomic<float>* biteParam          = nullptr;
    std::atomic<float>* attackParam        = nullptr;
    std::atomic<float>* wiresParam         = nullptr;
    std::atomic<float>* tapeParam          = nullptr;
    std::atomic<float>* punchParam         = nullptr;
    std::atomic<float>* energyParam        = nullptr;
    std::atomic<float>* compStyleParam     = nullptr;
    std::atomic<float>* outputGainParam    = nullptr;

    std::atomic<float>* gateBypassParam    = nullptr;
    std::atomic<float>* autoVolBypassParam = nullptr;
    std::atomic<float>* eqBypassParam      = nullptr;
    std::atomic<float>* satBypassParam     = nullptr;
    std::atomic<float>* compBypassParam    = nullptr;
    std::atomic<float>* outputBypassParam  = nullptr;
    std::atomic<float>* bypassParam        = nullptr;

    // Visualizer Ring Buffers
    std::array<float, 4096> waveformRingBuffer {};
    int ringWritePos = 0;

    std::array<float, 4096> inputWaveformRing {};
    int inputRingWritePos = 0;

    std::array<float, 4096> outputWaveformRing {};
    int outputRingWritePos = 0;

    std::array<float, 4096> fftRingBuffer {};
    int fftRingWritePos = 0;

    // Inter-Plugin Snare Sidechain Bus Output
    juce::AudioBuffer<float> sidechainScratchBuffer;
    float snarePrevEnvelope = 0.0f;
    int snareOnsetHoldoff = 0;
    static constexpr int snareMinHoldoffSamples = 1323; // ~30 ms at 44.1 kHz

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnareFixAudioProcessor)
};

} // namespace SnareFix
