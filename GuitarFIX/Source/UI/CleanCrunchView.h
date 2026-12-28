#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "VisualizerComponent.h"
#include "BannerComponent.h"
#include "OutputCardComponent.h"
#include "FaderCardComponent.h"
#include "InfoCardComponent.h"
#include "CleanCrunchStyleCard.h"

class GuitarFixAudioProcessor;

namespace GuitarFixUI
{

class CleanCrunchView : public juce::Component
{
public:
    explicit CleanCrunchView(GuitarFixAudioProcessor& proc);
    ~CleanCrunchView() override;

    void setTab(int tabIndex);
    int getTab() const noexcept { return currentTab; }

    void setLanguage(int langIndex);
    void updateMetering();

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void updateTabVisibility();
    void updateBannerText();
    void updateTexts();
    void syncVisualizerEQ();

    GuitarFixAudioProcessor& processor;
    int currentTab = 0;       // 0 = STYLE, 1 = SIDECHAIN, 2 = EQ
    int currentLanguage = 0;  // 0 = RU, 1 = EN
    uint32_t lastCheckedHubEpoch = 0;

    VisualizerComponent visualizer;
    BannerComponent banner;
    OutputCardComponent outputCard;

    // Tab 0: START
    std::unique_ptr<CleanCrunchTrackModeCard> trackModeCard;
    std::unique_ptr<CleanCrunchToneRigCard> toneRigCard;

    // Tab 1: SIDECHAIN (Snare Ducker 3.9 kHz Dynamic Pocket)
    std::unique_ptr<InfoCardComponent> scInfo;
    std::unique_ptr<FaderCardComponent> scDuck;

    // Tab 2: EQ (5 Clean / Crunch Bands)
    std::unique_ptr<FaderCardComponent> eqTight;
    std::unique_ptr<FaderCardComponent> eqBody;
    std::unique_ptr<FaderCardComponent> eqBox;
    std::unique_ptr<FaderCardComponent> eqBite;
    std::unique_ptr<FaderCardComponent> eqSparkle;

    // Tab 2: COMP (Studio Optical Leveler)
    std::unique_ptr<InfoCardComponent> compInfo;
    std::unique_ptr<FaderCardComponent> compDensity;
    std::unique_ptr<FaderCardComponent> compRelease;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CleanCrunchView)
};

} // namespace GuitarFixUI
