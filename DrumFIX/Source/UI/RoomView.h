#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "VisualizerComponent.h"
#include "BannerComponent.h"
#include "FaderCardComponent.h"
#include "OutputCardComponent.h"
#include "InfoCardComponent.h"
#include "CompStyleCardComponent.h"
#include "../SubPlugins/RoomFix/PluginProcessor.h"

namespace DrumFixUI
{

class RoomView : public juce::Component
{
public:
    explicit RoomView(RoomFix::RoomFixAudioProcessor& proc);
    ~RoomView() override;

    void setTab(int tabIndex);
    void setLanguage(int langIndex);
    void updateMetering();

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    RoomFix::RoomFixAudioProcessor& processor;
    int currentTab = 0; // 0=START, 1=EQ, 2=COMP
    int currentLanguage = 0;

    VisualizerComponent visualizer;
    BannerComponent banner;
    OutputCardComponent outputCard;

    // Start Tab: Source Selection + Room Size
    std::unique_ptr<InfoCardComponent> startInfo;
    std::unique_ptr<juce::TextButton> sourceRealMicBtn;
    std::unique_ptr<juce::TextButton> sourceGenRoomBtn;
    UnifiedTabLookAndFeel sourceBtnLaf;

    std::unique_ptr<FaderCardComponent> roomSizeFader;

    // EQ Tab: 4 Interactive Studio Faders
    std::unique_ptr<FaderCardComponent> eqHpf;
    std::unique_ptr<FaderCardComponent> eqBell1;
    std::unique_ptr<FaderCardComponent> eqBell3;
    std::unique_ptr<FaderCardComponent> eqLpf;

    // Comp Tab: Radio Buttons (Natural / Calm Glue / Heavy Smash)
    std::unique_ptr<InfoCardComponent> compInfo;
    std::unique_ptr<CompStyleCardComponent> compStyleCard;

    void updateTabVisibility();
    void updateSourceButtons();
    void updateCompInfo(int styleIdx);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RoomView)
};

} // namespace DrumFixUI
