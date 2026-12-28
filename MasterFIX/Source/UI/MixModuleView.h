#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"
#include "../Common/InterPluginGlobalHub.h"
#include <vector>
#include <memory>
#include <array>

class MasterFixAudioProcessor;

namespace MasterFixUI
{

// ==============================================================================
// VcaSlider: Vertical slider with double-click reset to 0 dB and wheel support
// ==============================================================================
class VcaSlider : public juce::Slider
{
public:
    VcaSlider();
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
};

// ==============================================================================
// SoloMuteLookAndFeel: Styling for S / M buttons
// ==============================================================================
class SoloMuteLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SoloMuteLookAndFeel() = default;

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool isMouseOverButton, bool isButtonDown) override;

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool isMouseOverButton, bool isButtonDown) override;
};

// ==============================================================================
// AutoBalanceLookAndFeel: Styling for [ AUTO BALANCE ] button (#212328, #00D2FF, 10pt Bold)
// ==============================================================================
class AutoBalanceLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AutoBalanceLookAndFeel() = default;

    enum class State { Idle, Balancing, Success };
    State currentState = State::Idle;
    float pulseAlpha = 0.0f;

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour&,
                              bool isMouseOverButton, bool isButtonDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        const float corner = 4.0f;

        if (currentState == State::Balancing)
        {
            juce::Colour bgCol = juce::Colour(0xff00d2ff).withAlpha(0.20f + 0.35f * pulseAlpha);
            g.setColour(bgCol);
            g.fillRoundedRectangle(bounds, corner);

            g.setColour(juce::Colour(0xff00d2ff));
            g.drawRoundedRectangle(bounds, corner, 1.5f);
        }
        else if (currentState == State::Success)
        {
            g.setColour(juce::Colour(0xff00e676).withAlpha(0.25f));
            g.fillRoundedRectangle(bounds, corner);

            g.setColour(juce::Colour(0xff00e676));
            g.drawRoundedRectangle(bounds, corner, 1.5f);
        }
        else // Idle
        {
            juce::Colour bg = isButtonDown ? juce::Colour(0xff181a1f)
                                           : (isMouseOverButton ? juce::Colour(0xff2a2d34) : juce::Colour(0xff212328));
            g.setColour(bg);
            g.fillRoundedRectangle(bounds, corner);

            juce::Colour border = isMouseOverButton ? Colors::neonCyan : juce::Colour(0xff343b47);
            g.setColour(border);
            g.drawRoundedRectangle(bounds, corner, 1.0f);
        }
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool isMouseOverButton, bool isButtonDown) override
    {
        g.setFont(getUnifiedFont(10.0f, true));
        juce::Colour textCol;

        if (currentState == State::Balancing)
            textCol = Colors::neonCyan;
        else if (currentState == State::Success)
            textCol = juce::Colour(0xff00e676);
        else
            textCol = (isMouseOverButton || isButtonDown) ? Colors::neonCyan : Colors::mintWhite;

        g.setColour(textCol);
        g.drawFittedText(button.getButtonText(), button.getLocalBounds(), juce::Justification::centred, 1);
    }
};

// ==============================================================================
// VcaChannelStrip: Strip for each track group (DRUMS, BASS, RHY GTR, etc.)
// ==============================================================================
class VcaChannelStrip : public juce::Component
{
public:
    VcaChannelStrip(AsanovSound::VcaGroupId grp,
                    juce::AudioProcessorValueTreeState& apvts,
                    juce::LookAndFeel* faderLaf,
                    SoloMuteLookAndFeel* smLaf);
    ~VcaChannelStrip() override;

    void updatePeak();
    void setTrackCount(int count);
    int getTrackCount() const noexcept { return trackCount; }
    AsanovSound::VcaGroupId getGroupId() const noexcept { return groupId; }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    AsanovSound::VcaGroupId groupId;
    int trackCount = 0;
    float currentPeakLin = 0.0f;

    juce::TextButton soloBtn { "S" };
    juce::TextButton muteBtn { "M" };
    VcaSlider slider;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> soloAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VcaChannelStrip)
};

// ==============================================================================
// MasterReverbStrip: Compact master reverb & space processing card
// ==============================================================================
class MasterReverbStrip : public juce::Component
{
public:
    MasterReverbStrip(MasterFixAudioProcessor& processor,
                      juce::LookAndFeel* faderLaf,
                      SoloMuteLookAndFeel* smLaf);
    ~MasterReverbStrip() override;

    void updatePeak();

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    MasterFixAudioProcessor& processorRef;

    // Power Toggle ([ ON ] / [ OFF ])
    juce::TextButton onBtn { "ON" };
    juce::TextButton offBtn { "OFF" };
    UnifiedTabLookAndFeel powerLaf;

    // Preset selector buttons ([ SMALL ] [ MEDIUM ] [ LARGE ])
    juce::TextButton smallBtn { "SMALL" };
    juce::TextButton mediumBtn { "MEDIUM" };
    juce::TextButton largeBtn { "LARGE" };
    UnifiedTabLookAndFeel presetLaf;

    // Solo & Mute
    juce::TextButton soloBtn { "S" };
    juce::TextButton muteBtn { "M" };

    // Space Amount / Blend Fader
    juce::Slider amountSlider;
    float currentPeakLin = 0.0f;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> soloAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amountAttachment;

    void updatePresetButtonStates(int selectedIdx);
    void updatePowerButtonStates(bool isEnabled);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MasterReverbStrip)
};

// ==============================================================================
// MixModuleView: Unified Session VCA & Master Reverb Mixer
// ==============================================================================
class MixModuleView : public juce::Component,
                      public juce::Timer
{
public:
    explicit MixModuleView(MasterFixAudioProcessor& processor);
    ~MixModuleView() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    MasterFixAudioProcessor& processorRef;

    UnifiedFaderLookAndFeel faderLaf { Colors::neonCyan };
    SoloMuteLookAndFeel soloMuteLaf;

    juce::TextButton clearSmBtn { "CLEAR S/M" };
    juce::TextButton resetAllBtn { "RESET (0 dB)" };
    UnifiedTabLookAndFeel headerBtnLaf;

    AutoBalanceLookAndFeel autoBalanceLaf;
    juce::TextButton autoBalanceBtn { "AUTO BALANCE" };

    bool isAutoBalancing = false;
    int64_t autoBalanceStartTimeMs = 0;
    bool showBalanceSuccess = false;
    int64_t balanceSuccessEndTimeMs = 0;
    std::array<double, (size_t)AsanovSound::VcaGroupId::Count> autoBalancePowerSum {};
    std::array<int, (size_t)AsanovSound::VcaGroupId::Count> autoBalanceFrameCount {};
    bool lastAutoBalanceHovered = false;

    std::vector<std::unique_ptr<VcaChannelStrip>> channelStrips;
    std::unique_ptr<MasterReverbStrip> reverbStrip;

    int lastActiveMask = -1;

    void clearAllSoloMute();
    void resetAllFaders();
    void startAutoBalance();
    void applyAutoBalanceSnapshot();
    void updateAutoBalanceButtonText(int secRemaining);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MixModuleView)
};

} // namespace MasterFixUI
