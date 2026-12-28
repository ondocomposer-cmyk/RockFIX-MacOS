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
#include "../SubPlugins/SnareFix/PluginProcessor.h"

namespace DrumFixUI
{

class SnareView : public juce::Component
{
public:
    explicit SnareView(SnareFix::SnareFixAudioProcessor& proc);
    ~SnareView() override;

    void setTab(int tabIndex);
    void setLanguage(int langIndex);
    void updateMetering();
    void loadAudioFile(const juce::File& file);

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    SnareFix::SnareFixAudioProcessor& processor;
    int currentTab = 0; // 0=GATE, 1=EQ, 2=SAT, 3=COMP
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
    std::unique_ptr<FaderCardComponent> eqBox;
    std::unique_ptr<FaderCardComponent> eqBite;
    std::unique_ptr<FaderCardComponent> eqAttack;
    std::unique_ptr<FaderCardComponent> eqWires;

    // Sat Tab
    std::unique_ptr<InfoCardComponent> satInfo;
    std::unique_ptr<FaderCardComponent> satTape;

    // Comp Tab
    std::unique_ptr<InfoCardComponent> compInfo;
    std::unique_ptr<CompStyleCardComponent> compStyleCard;

    // Limit Tab (AutoVolume Leveler)
    std::unique_ptr<LimitCardComponent> limitCard;

    void updateTabVisibility();
    void updateCompInfo(int styleIdx);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnareView)
};

} // namespace DrumFixUI
