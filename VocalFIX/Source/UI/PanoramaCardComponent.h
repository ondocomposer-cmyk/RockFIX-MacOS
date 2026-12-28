#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"

namespace VocalFixUI
{

class PanoramaCardComponent : public juce::Component
{
public:
    PanoramaCardComponent();
    ~PanoramaCardComponent() override = default;

    void attachToParameter(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID);
    void setVocalMode(int modeIndex);
    void setLanguage(int langIndex);
    void syncFromParameter();

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseUp(const juce::MouseEvent& e) override;
    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;

private:
    juce::AudioProcessorValueTreeState* apvtsRef = nullptr;
    juce::String parameterID { "backing_spread" };

    int currentMode { 0 };
    int currentLanguage { 0 };
    bool isSpreadActive { true };

    juce::Colour accentColor { Colors::neonCyan };

    // Hover state for interactive buttons in mode 2
    int hoveredButton { -1 }; // 0: Center, 1: Spread, -1: None
    juce::Rectangle<float> btnCenterBounds;
    juce::Rectangle<float> btnSpreadBounds;

    void updateTexts();
    void setSpreadParameter(bool spread);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PanoramaCardComponent)
};

} // namespace VocalFixUI
