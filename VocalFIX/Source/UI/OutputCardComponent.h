#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"

namespace VocalFixUI
{

class OutputCardComponent : public juce::Component, public juce::Timer
{
public:
    OutputCardComponent();
    ~OutputCardComponent() override;

    void setLevels(float leftPeak, float rightPeak);
    void attachToParameter(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID = "master_output_gain");

    juce::Slider& getSlider() noexcept { return slider; }

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    UnifiedFaderLookAndFeel faderLaf { Colors::neonCyan };
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    float currentPeakL = 0.0f;
    float currentPeakR = 0.0f;
    float peakHoldL = 0.0f;
    float peakHoldR = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OutputCardComponent)
};

} // namespace VocalFixUI
