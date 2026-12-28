#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"

namespace MasterFixUI
{

class ReverbModuleView : public juce::Component,
                         public juce::Timer
{
public:
    explicit ReverbModuleView(juce::AudioProcessorValueTreeState& apvts);
    ~ReverbModuleView() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    juce::AudioProcessorValueTreeState& apvtsRef;

    // Power Toggles ([ ON ] / [ OFF ])
    juce::TextButton onBtn { "ON" };
    juce::TextButton offBtn { "OFF" };
    UnifiedTabLookAndFeel toggleLaf;

    // Space Size Selector
    juce::ComboBox sizeCombo;
    UnifiedComboBoxLookAndFeel comboLaf;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> sizeAttachment;

    // Fader for Space Amount / Blend
    juce::Slider amountSlider;
    UnifiedFaderLookAndFeel faderLaf { Colors::neonCyan };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amountAttachment;

    void updateToggleStates(bool isEnabled);
    void populateSizeCombo();

    bool isEnabledCached { true };
    int sizeIdxCached { 1 }; // 1 = Medium (Studio Standard)
    bool isLangEnglishCached { false };
    int64_t lastUserEditTimeMs { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ReverbModuleView)
};

} // namespace MasterFixUI
