#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "VisualizerComponent.h"
#include "BannerComponent.h"
#include "OutputCardComponent.h"
#include "FaderCardComponent.h"
#include "InfoCardComponent.h"
#include "AcousticStartCard.h"
#include "AcousticDelayCardComponent.h"

class GuitarFixAudioProcessor;

namespace GuitarFixUI
{

class AcousticView : public juce::Component
{
public:
    explicit AcousticView(GuitarFixAudioProcessor& proc);
    ~AcousticView() override;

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
    int currentTab = 0;       // 0 = START, 1 = SIDECHAIN, 2 = EQ
    int currentLanguage = 0;  // 0 = RU, 1 = EN

    VisualizerComponent visualizer;
    BannerComponent banner;
    OutputCardComponent outputCard;

    // Tab 0: START
    std::unique_ptr<AcousticTrackModeCard> trackModeCard;
    std::unique_ptr<AcousticToneRigCard> toneRigCard;
    std::unique_ptr<AcousticDelayCardComponent> delayCard;

    // Tab 1: SIDECHAIN (Snare Ducker 3.8 kHz Dynamic Pocket)
    std::unique_ptr<InfoCardComponent> scInfo;
    std::unique_ptr<FaderCardComponent> scDuck;

    // Tab 2: EQ (5 Studio Acoustic Bands)
    std::unique_ptr<FaderCardComponent> eqBodyWarmth;
    std::unique_ptr<FaderCardComponent> eqBodyNotch;
    std::unique_ptr<FaderCardComponent> eqDebox;
    std::unique_ptr<FaderCardComponent> eqStrum;
    std::unique_ptr<FaderCardComponent> eqSparkle;

    uint32_t lastCheckedHubEpoch = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AcousticView)
};

} // namespace GuitarFixUI
