#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"

namespace VocalFixUI
{

class FaderCardComponent : public juce::Component,
                           public juce::Slider::Listener
{
public:
    FaderCardComponent(const juce::String& titleText,
                       const juce::String& subtitleText,
                       juce::Colour accentCol = Colors::neonCyan,
                       bool showGR = false);
    ~FaderCardComponent() override;

    void setTitle(const juce::String& newTitle);
    void setSubtitle(const juce::String& newSubtitle);
    void setAccentColor(juce::Colour newColor);

    void setGainReduction(float grDb);
    void setShowGRMeter(bool show) { showGRMeter = show; repaint(); }

    juce::Slider& getSlider() noexcept { return slider; }

    std::function<void(float)> onValueChanged;
    std::function<void(bool isHovered)> onHoverChanged;

    void attachToParameter(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID);

    void sliderValueChanged(juce::Slider* s) override;
    void mouseEnter(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    juce::String title;
    juce::String subtitle;
    juce::Colour accentColor;
    juce::String unitSuffix;
    bool showGRMeter = false;
    bool isCardHovered = false;
    float currentGR = 0.0f;

    UnifiedFaderLookAndFeel faderLaf;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FaderCardComponent)
};

} // namespace VocalFixUI
