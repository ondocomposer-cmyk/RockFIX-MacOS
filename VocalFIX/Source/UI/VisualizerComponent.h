#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "DesignSystem.h"
#include <vector>
#include <array>
#include <functional>

namespace VocalFixUI
{

enum class VisualizerMode
{
    Start = 0,
    Equalizer = 1,
    Dynamics = 2,
    Space = 3,
    Saturation = 4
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
    VisualizerMode getMode() const noexcept { return currentMode; }

    void setLanguage(int langIndex);
    void setVocalMode(int mode);

    void pushSample(float sample);
    void pushAudioBuffer(const float* samples, int numSamples);
    void pushSaturationSamples(const float* inSamples, const float* outSamples, int numSamples, float drive = 0.0f, float sub = 0.0f);
    void setEQBands(const std::vector<EQBandNode>& bands);
    void updateEQBandGain(int bandIndex, float gainDb);
    void updateEQBandFreq(int bandIndex, float freqHz);
    std::function<void(int bandIndex, float newGainDb, float newFreqHz)> onEQNodeDragged;

    void setDynamicsTelemetry(float comp1GR, float comp2GR, float deEsserGR, float gritDrive);

    void timerCallback() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    VisualizerMode currentMode { VisualizerMode::Start };
    int currentLanguage { 0 };
    int currentVocalMode { 0 };

    // Oscilloscope ring buffer
    static constexpr int scopeSize = 256;
    std::vector<float> rawWaveform;
    std::vector<float> displayWaveform;
    int writeIndex { 0 };

    // Dynamics Rolling History (matching DrumFIX)
    static constexpr int dynHistorySize = 120;
    std::vector<float> dynInPeakHistory;
    std::vector<float> dynOutPeakHistory;
    std::vector<float> dynGrHistory;
    int dynHistoryWritePos { 0 };
    float dynPeakHoldIn { 0.0f };
    float dynPeakHoldOut { 0.0f };

    // Saturation Dual Waveform buffers & telemetry (from DrumFIX Kick SAT)
    static constexpr int satWaveformSize = 512;
    std::array<float, satWaveformSize> rawInWaveform {};
    std::array<float, satWaveformSize> rawOutWaveform {};
    std::array<float, satWaveformSize> displayInWaveform {};
    std::array<float, satWaveformSize> displayOutWaveform {};
    float tapeDrive { 0.0f };
    float subEnergy { 0.0f };
    float animPhase { 0.0f };

    // EQ Nodes
    std::vector<EQBandNode> eqBands;
    int draggingBandIndex { -1 };
    std::function<float(float)> eqMagCallback;

    // Dynamics Telemetry
    float tComp1GR { 0.0f };
    float tComp2GR { 0.0f };
    float tDeEssGR { 0.0f };
    float tGritDrive { 0.0f };

    float freqToX(float freqHz, float width) const noexcept;
    float gainToY(float gainDb, float height) const noexcept;
    float xToFreq(float x, float width) const noexcept;
    float yToGain(float y, float height) const noexcept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VisualizerComponent)
};

} // namespace VocalFixUI
