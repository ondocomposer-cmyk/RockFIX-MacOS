#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"
#include "../Common/InterPluginOfflineScanner.h"
#include "../Common/InterPluginGlobalHub.h"

class MasterFixAudioProcessor;

namespace MasterFixUI
{

class StartModuleView : public juce::Component, public juce::Timer
{
public:
    StartModuleView(MasterFixAudioProcessor& processor, juce::AudioProcessorValueTreeState& apvts);
    ~StartModuleView() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

    std::function<void(bool isChorusHovered)> onChorusHoverChanged;
    std::function<void(bool isPumpHovered)> onPumpHoverChanged;
    std::function<void(bool isAutoBalanceHovered)> onAutoBalanceHoverChanged;

private:
    MasterFixAudioProcessor& processorRef;
    juce::AudioProcessorValueTreeState& apvtsRef;

    class LearnScanButton : public juce::Button
    {
    public:
        LearnScanButton();
        void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;
        void setScanState(AsanovSound::OfflineScannerState state, int calibratedCount);
        void clicked() override;
        void mouseUp(const juce::MouseEvent& e) override;

    private:
        AsanovSound::OfflineScannerState currentState { AsanovSound::OfflineScannerState::Idle };
        int count { 0 };
        float pulsePhase { 0.0f };
    };

    LearnScanButton learnBtn;

    class AutoChorusLiftCard : public juce::Button
    {
    public:
        AutoChorusLiftCard();
        void paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown) override;
        void setChorusStatus(bool enabled, bool chorusActive);
        void mouseEnter(const juce::MouseEvent& e) override;
        void mouseExit(const juce::MouseEvent& e) override;

        std::function<void(bool isHovered)> onHoverChanged;

    private:
        bool isEnabled { true };
        bool isChorusActive { false };
    };

    AutoChorusLiftCard chorusCard;

    class SegmentedModeBar : public juce::Component
    {
    public:
        SegmentedModeBar(const char* titleEn, const char* titleRuUtf8,
                         std::initializer_list<const char*> labelsEn,
                         std::initializer_list<const char*> labelsRuUtf8);
        void paint(juce::Graphics& g) override;
        void resized() override;
        void mouseMove(const juce::MouseEvent& e) override;
        void mouseEnter(const juce::MouseEvent& e) override;
        void mouseExit(const juce::MouseEvent& e) override;
        void mouseUp(const juce::MouseEvent& e) override;

        void setSelectedMode(int modeIdx);

        std::function<void(int modeIdx)> onModeSelected;
        std::function<void(bool isHovered)> onHoverChanged;

    private:
        juce::String labelEn;
        juce::String labelRu;
        std::vector<juce::String> btnLabelsEn;
        std::vector<juce::String> btnLabelsRu;
        std::vector<juce::Rectangle<int>> buttonRects;
        int selectedMode { 0 };
        int hoveredBtn { -1 };
    };

    SegmentedModeBar pumpSelector;
    SegmentedModeBar autoBalanceSelector;

    // Macro Fader 1: Clean Mud (Mid 280-320 Hz cut)
    juce::Slider cleanMudSlider;
    UnifiedFaderLookAndFeel cleanMudLaf { Colors::accentAmber };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> cleanMudAttachment;

    // Macro Fader 2: Stereo Air (Side 10-12 kHz shelf boost)
    juce::Slider stereoAirSlider;
    UnifiedFaderLookAndFeel stereoAirLaf { Colors::neonCyan };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> stereoAirAttachment;

    int cachedProfileIdx { 1 };
    bool cachedIsEnglish { false };
    float cachedCleanMud { 0.0f };
    float cachedStereoAir { 0.0f };
    AsanovSound::SessionHealthSummary cachedHealth;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StartModuleView)
};

} // namespace MasterFixUI
