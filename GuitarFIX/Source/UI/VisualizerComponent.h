#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "DesignSystem.h"
#include <vector>
#include <array>
#include <functional>

namespace GuitarFixUI
{

enum class VisualizerMode
{
    Waveform,
    Sidechain,
    Saturation,
    Equalizer,
    Compressor
};

enum class SidechainSource
{
    Kick,
    Snare
};

struct EQBandNode
{
    float freqHz = 1000.0f;
    float gainDb = 0.0f;
    juce::Colour nodeColor = Colors::neonCyan;
    juce::String label;
    bool isDragging = false;
};

class VisualizerComponent : public juce::Component, public juce::Timer
{
public:
    VisualizerComponent();
    ~VisualizerComponent() override;

    void setMode(VisualizerMode newMode);
    VisualizerMode getMode() const noexcept { return mode; }

    void setLanguage(int lang) { currentLanguage = lang; repaint(); }
    int getLanguage() const noexcept { return currentLanguage; }

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

    // Sidechain telemetry
    void setSidechainSource(SidechainSource src) { scSource = src; repaint(); }
    void updateSidechain(bool isKickLinked, float currentGrDb, float inWaveSample);

    // Saturation telemetry
    void updateSaturation(float subRms, float clankRms, float gritRms, float peakL, float peakR);
    void pushSaturationSamples(const float* inSamples, const float* outSamples, int numSamples, float drive = 0.0f, float sub = 0.0f);

    // Compressor telemetry
    void updateCompressor(float grDb, float inSample);
    void setCompressorTitle(const juce::String& title) { customCompressorTitle = title; repaint(); }

    // General waveform
    void pushSample(float sample);

    // EQ Nodes & Curve
    void setEQBands(const std::vector<EQBandNode>& bands);
    void updateEQBandGain(int bandIndex, float gainDb);
    void updateEQBandFreq(int bandIndex, float freqHz);
    void setHighCutFreq(float hz) { highCutFreqHz = hz; repaint(); }
    void setLowCutFreq(float hz)  { lowCutFreqHz = hz; repaint(); }
    std::function<void(int bandIndex, float newGainDb)> onEQNodeDragged;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    VisualizerMode mode = VisualizerMode::Waveform;
    int currentLanguage = 0;
    float animPhase = 0.0f;

    // General Waveform Ring Buffer
    static constexpr size_t waveSize = 256;
    std::array<float, waveSize> waveBuffer {};
    size_t waveWritePos = 0;

    // Sidechain Ducker Data
    SidechainSource scSource = SidechainSource::Kick;
    bool kickLinked = false;
    float latestGrDb = 0.0f;
    static constexpr size_t scHistorySize = 256;
    std::array<float, scHistorySize> scGrHistory {};
    size_t scWritePos = 0;

    // Saturation Tri-Band RMS & Lissajous
    float meterSubRms   = 0.0f;
    float meterClankRms = 0.0f;
    float meterGritRms  = 0.0f;
    float meterPeakL    = 0.0f;
    float meterPeakR    = 0.0f;

    // Saturation Dual Waveform buffers & telemetry (matching Kick SAT)
    static constexpr int satWaveformSize = 512;
    std::array<float, satWaveformSize> rawInWaveform {};
    std::array<float, satWaveformSize> rawOutWaveform {};
    std::array<float, satWaveformSize> displayInWaveform {};
    std::array<float, satWaveformSize> displayOutWaveform {};
    float tapeDrive = 0.0f;
    float subEnergy = 0.0f;

    // Compressor Data
    float compGR = 0.0f;
    static constexpr size_t compHistorySize = 256;
    std::array<float, compHistorySize> compGrHistory {};
    size_t compWritePos = 0;
    juce::String customCompressorTitle;

    // EQ Nodes
    std::vector<EQBandNode> eqBands;
    int draggedNodeIndex = -1;
    float highCutFreqHz = 12000.0f;
    float lowCutFreqHz  = 0.0f;

    void drawGrid(juce::Graphics& g, juce::Rectangle<float> plotArea);
    void drawSidechainView(juce::Graphics& g, juce::Rectangle<float> plotArea);
    void drawSaturationView(juce::Graphics& g, juce::Rectangle<float> plotArea);
    void drawEqualizerView(juce::Graphics& g, juce::Rectangle<float> plotArea);
    void drawCompressorView(juce::Graphics& g, juce::Rectangle<float> plotArea);
    void drawWaveformView(juce::Graphics& g, juce::Rectangle<float> plotArea);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VisualizerComponent)
};

} // namespace GuitarFixUI
