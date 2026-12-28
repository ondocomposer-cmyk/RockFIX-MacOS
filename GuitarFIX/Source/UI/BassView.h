#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "VisualizerComponent.h"
#include "BannerComponent.h"
#include "FaderCardComponent.h"
#include "OutputCardComponent.h"
#include "InfoCardComponent.h"
#include "CompStyleCardComponent.h"

class GuitarFixAudioProcessor;

namespace GuitarFixUI
{

class BassView : public juce::Component
{
public:
    explicit BassView(GuitarFixAudioProcessor& proc);
    ~BassView() override;

    void setTab(int tabIndex);
    int getTab() const noexcept { return currentTab; }
    void setLanguage(int langIndex);
    void updateMetering();

    std::function<void(int newStyleIndex)> onStyleSelected;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    GuitarFixAudioProcessor& processor;
    int currentTab = 0; // 0=SIDECHAIN, 1=SAT, 2=EQ, 3=COMP
    int currentLanguage = 0; // 0=RU, 1=EN

    VisualizerComponent visualizer;
    BannerComponent banner;
    OutputCardComponent outputCard;

    // Tab 0: SIDECHAIN (65 Hz Collision Ducker)
    std::unique_ptr<InfoCardComponent> scInfo;
    std::unique_ptr<FaderCardComponent> scRecovery;

    // Tab 1: SAT (Neural Darkglass Djent Saturation + SansAmp Clank)
    std::unique_ptr<InfoCardComponent> satInfo;
    std::unique_ptr<FaderCardComponent> satClank;
    std::unique_ptr<FaderCardComponent> satGrit;

    // Tab 2: EQ (5 Bands)
    std::unique_ptr<FaderCardComponent> eqBody;
    std::unique_ptr<FaderCardComponent> eqDebox;
    std::unique_ptr<FaderCardComponent> eqGrowl;
    std::unique_ptr<FaderCardComponent> eqBite;
    std::unique_ptr<FaderCardComponent> eqHighCut;

    // Tab 3: COMP (Zero-Guesswork 4 Styles: Natural, Punchy, Solid, Smash)
    std::unique_ptr<InfoCardComponent> compInfo;
    std::unique_ptr<CompStyleCardComponent> compStyleCard;

    float animTime = 0.0f;

    void updateTabVisibility();
    void updateTexts();
    void updateCompInfo(int styleIdx);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BassView)
};

} // namespace GuitarFixUI
