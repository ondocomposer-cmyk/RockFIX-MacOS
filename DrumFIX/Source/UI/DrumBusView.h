#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "VisualizerComponent.h"
#include "BannerComponent.h"
#include "FaderCardComponent.h"
#include "OutputCardComponent.h"
#include "InfoCardComponent.h"
#include "DrumBusBalanceComponent.h"
#include "../SubPlugins/DrumBusFix/PluginProcessor.h"

namespace DrumFixUI
{

class DrumBusView : public juce::Component
{
public:
    explicit DrumBusView(DrumBusFix::DrumBusFixAudioProcessor& proc);
    ~DrumBusView() override;

    void setTab(int tabIndex);
    void setLanguage(int langIndex);
    void updateMetering();

    std::function<void()> onTriggerInputBalance;
    std::function<void()> onTriggerTracksBalance;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    DrumBusFix::DrumBusFixAudioProcessor& processor;
    int currentTab = 0; // 0=START (Balance), 1=EQ, 2=SAT, 3=COMP

    VisualizerComponent visualizer;
    BannerComponent banner;
    OutputCardComponent outputCard;

    // Start Tab: Balance & Calibration (input_bal.png and tracks_bal.png)
    std::unique_ptr<DrumBusBalanceComponent> balanceComp;

    // EQ Tab
    std::unique_ptr<FaderCardComponent> eqSub;
    std::unique_ptr<FaderCardComponent> eqMid;
    std::unique_ptr<FaderCardComponent> eqAir;

    // Sat Tab
    std::unique_ptr<InfoCardComponent> satInfo;
    std::unique_ptr<FaderCardComponent> satDrive;

    // Comp Tab
    std::unique_ptr<InfoCardComponent> compInfo;
    std::unique_ptr<FaderCardComponent> compGlue;

    void updateTabVisibility();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrumBusView)
};

} // namespace DrumFixUI
