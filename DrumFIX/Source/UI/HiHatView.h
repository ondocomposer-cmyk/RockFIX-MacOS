#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "VisualizerComponent.h"
#include "BannerComponent.h"
#include "FaderCardComponent.h"
#include "OutputCardComponent.h"
#include "InfoCardComponent.h"
#include "CompStyleCardComponent.h"
#include "LimitCardComponent.h"
#include "../SubPlugins/HatFix/PluginProcessor.h"

namespace DrumFixUI
{

class HiHatView : public juce::Component
{
public:
    explicit HiHatView(HatFix::HatFixAudioProcessor& proc);
    ~HiHatView() override;

    void setTab(int tabIndex);
    void setLanguage(int langIndex);
    void updateMetering();
    void loadAudioFile(const juce::File& file);

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    HatFix::HatFixAudioProcessor& processor;
    int currentTab = 0; // 0=EQ, 1=COMP
    int currentLanguage = 0;

    VisualizerComponent visualizer;
    BannerComponent banner;
    OutputCardComponent outputCard;

    // EQ Tab (6 Faders + Info Card with Cut Kick & Cut Snare)
    std::unique_ptr<FaderCardComponent> eqLowCut;
    std::unique_ptr<FaderCardComponent> eqBody;
    std::unique_ptr<FaderCardComponent> eqRing;
    std::unique_ptr<FaderCardComponent> eqStickSoft;
    std::unique_ptr<FaderCardComponent> eqRingTamer;
    std::unique_ptr<FaderCardComponent> eqOpenDyn;
    std::unique_ptr<FaderCardComponent> eqAir;

    std::unique_ptr<InfoCardComponent> eqBleedInfo;
    UnifiedTabLookAndFeel eqBtnLaf;
    std::unique_ptr<juce::TextButton> cutKickButton;
    std::unique_ptr<juce::TextButton> cutSnareButton;

    // Comp Tab
    std::unique_ptr<InfoCardComponent> compInfo;
    std::unique_ptr<CompStyleCardComponent> compStyleCard;

    // Limit Tab
    std::unique_ptr<LimitCardComponent> limitCard;

    void updateTabVisibility();
    void updateCompInfo(int styleIdx);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HiHatView)
};

} // namespace DrumFixUI
