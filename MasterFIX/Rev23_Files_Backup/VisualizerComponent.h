#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include "DesignSystem.h"
#include <vector>
#include <array>
#include <functional>

namespace MasterFixUI
{

enum class VisualizerMode
{
    Waveform,
    Equalizer,
    Compressor,
    Limiter,
    Saturation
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

    // Audio Waveform feed
    void pushSample(float sample);
    void pushBuffer(const float* samples, int numSamples);
    void setReductionDb(float redDb) { reductionDb = redDb; }

    // EQ Nodes
    void setEQBands(const std::vector<EQBandNode>& bands);
    void updateEQBandGain(int bandIndex, float gainDb);
    void updateEQBandFreq(int bandIndex, float freqHz);
    std::function<void(int bandIndex, float newGainDb)> onEQNodeDragged;

    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    VisualizerMode mode = VisualizerMode::Waveform;
    int currentLanguage = 0;
    float reductionDb = 0.0f;

    // Waveform ring buffer
    static constexpr int bufferSize = 256;
    std::vector<float> waveBuffer;
    int writeIndex = 0;

    std::vector<EQBandNode> eqBands;
    int activeDraggingBand = -1;

    float freqToX(float freqHz, float width) const;
    float gainToY(float gainDb, float height) const;
    float yToGain(float y, float height) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VisualizerComponent)
};

} // namespace MasterFixUI
