#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "DesignSystem.h"
#include <vector>
#include <functional>

namespace OthersFixUI
{

enum class VisualizerMode
{
    Style = 0,
    Equalizer = 1,
    Comp = 2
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

    void pushSample(float sample);
    void setEQBands(const std::vector<EQBandNode>& bands);
    void updateEQBandGain(int bandIndex, float gainDb);
    void updateEQBandFreq(int bandIndex, float freqHz);
    std::function<void(int bandIndex, float newGainDb, float newFreqHz)> onEQNodeDragged;

    void setTelemetry(float compGR, bool vocalDuck, bool snareDuck);

    void timerCallback() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    VisualizerMode currentMode { VisualizerMode::Style };
    int currentLanguage { 0 };

    // Oscilloscope ring buffer
    static constexpr int scopeSize = 256;
    std::vector<float> rawWaveform;
    std::vector<float> displayWaveform;
    int writeIndex { 0 };

    // Dynamics Rolling History
    static constexpr int dynHistorySize = 120;
    std::vector<float> dynInPeakHistory;
    std::vector<float> dynOutPeakHistory;
    std::vector<float> dynGrHistory;
    int dynHistoryWritePos { 0 };
    float dynPeakHoldIn { 0.0f };
    float dynPeakHoldOut { 0.0f };

    // EQ Nodes
    std::vector<EQBandNode> eqBands;
    int draggingBandIndex { -1 };

    // Dynamics Telemetry
    float tCompGR { 0.0f };
    bool tVocalDuck { false };
    bool tSnareDuck { false };

    float freqToX(float freqHz, float width) const noexcept;
    float gainToY(float gainDb, float height) const noexcept;
    float xToFreq(float x, float width) const noexcept;
    float yToGain(float y, float height) const noexcept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VisualizerComponent)
};

} // namespace OthersFixUI
