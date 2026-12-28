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
#include "../SubPlugins/KickFixer/PluginProcessor.h"

namespace DrumFixUI
{

class KickView : public juce::Component
{
public:
    explicit KickView(KickFixer::KickFixerAudioProcessor& proc);
    ~KickView() override;

    void setTab(int tabIndex);
    void setLanguage(int langIndex);
    void updateMetering();
    void loadAudioFile(const juce::File& file);

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    KickFixer::KickFixerAudioProcessor& processor;
    int currentTab = 1; // 0=GATE, 1=EQ, 2=SAT, 3=COMP
    int currentLanguage = 0; // 0=RU, 1=EN

    VisualizerComponent visualizer;
    BannerComponent banner;
    OutputCardComponent outputCard;

    // Gate Tab
    std::unique_ptr<InfoCardComponent> gateInfo;
    std::unique_ptr<FaderCardComponent> threshFader;
    std::unique_ptr<FaderCardComponent> gateFader;

    // EQ Tab
    std::unique_ptr<FaderCardComponent> eqBody;
    std::unique_ptr<FaderCardComponent> eqMud;
    std::unique_ptr<FaderCardComponent> eqPlastic;
    std::unique_ptr<FaderCardComponent> eqAttack;
    std::unique_ptr<FaderCardComponent> eqClick;

    // Sat Tab
    std::unique_ptr<InfoCardComponent> satInfo;
    std::unique_ptr<FaderCardComponent> satTape;
    std::unique_ptr<FaderCardComponent> satSub;

    // Comp Tab
    std::unique_ptr<InfoCardComponent> compInfo;
    std::unique_ptr<CompStyleCardComponent> compStyleCard;

    // Limit Tab
    std::unique_ptr<LimitCardComponent> limitCard;

    void updateTabVisibility();
    void updateCompInfo(int styleIdx);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KickView)
};

} // namespace DrumFixUI
