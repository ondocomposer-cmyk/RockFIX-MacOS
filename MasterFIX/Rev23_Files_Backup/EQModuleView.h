#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"

namespace MasterFixUI
{

class EQModuleView : public juce::Component, public juce::Timer
{
public:
    explicit EQModuleView(juce::AudioProcessorValueTreeState& apvts);
    ~EQModuleView() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    juce::AudioProcessorValueTreeState& apvtsRef;

    // Genre Profile Selector
    juce::ComboBox profileCombo;
    UnifiedComboBoxLookAndFeel comboLaf;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> profileAttachment;

    // Macro Fader 1: Clean Mud (Mid 280-320 Hz cut)
    juce::Slider cleanMudSlider;
    UnifiedFaderLookAndFeel cleanMudLaf { Colors::accentAmber };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> cleanMudAttachment;

    // Macro Fader 2: Stereo Air (Side 10-12 kHz shelf boost)
    juce::Slider stereoAirSlider;
    UnifiedFaderLookAndFeel stereoAirLaf { Colors::neonCyan };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> stereoAirAttachment;

    void populateProfileCombo();

    int cachedProfileIdx { 1 };
    bool cachedIsEnglish { false };
    float cachedCleanMud { 0.0f };
    float cachedStereoAir { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EQModuleView)
};

} // namespace MasterFixUI
