#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "VisualizerComponent.h"
#include "BannerComponent.h"
#include "OutputCardComponent.h"
#include "FaderCardComponent.h"
#include "InfoCardComponent.h"
#include "RhythmStartCard.h"

class GuitarFixAudioProcessor;

namespace GuitarFixUI
{

class RhythmView : public juce::Component
{
public:
    explicit RhythmView(GuitarFixAudioProcessor& proc);
    ~RhythmView() override;

    void setTab(int tabIndex);
    int getTab() const noexcept { return currentTab; }

    void setLanguage(int langIndex);
    void updateMetering();

    void paint(juce::Graphics&) override;
    void resized() override;

    std::function<void(const juce::String&)> onFooterHint;

private:
    void updateTabVisibility();
    void updateBannerText();
    void updateTexts();

    GuitarFixAudioProcessor& processor;
    int currentTab = 0; // 0 = START, 1 = SIDECHAIN, 2 = EQ
    int currentLanguage = 0; // 0 = RU, 1 = EN
    float animTime = 0.0f;
    uint32_t lastSeenRhythmPresetEpoch = 0;

    VisualizerComponent visualizer;
    BannerComponent banner;
    OutputCardComponent outputCard;

    // Tab 0: START (Audio Track Type + Tone Rig Matrix)
    std::unique_ptr<RhythmTrackModeCard> trackModeCard;
    std::unique_ptr<RhythmToneRigCard> toneRigCard;

    // Tab 1: SIDECHAIN (Snare Ducker)
    std::unique_ptr<InfoCardComponent> scInfo;
    std::unique_ptr<FaderCardComponent> scDuck;

    // Tab 2: EQ (5 Surgical Bands: Tight, Clarity, Depth, Bite, Harsh)
    std::unique_ptr<FaderCardComponent> eqClarity;
    std::unique_ptr<FaderCardComponent> eqTight;
    std::unique_ptr<FaderCardComponent> eqDepth;
    std::unique_ptr<FaderCardComponent> eqBite;
    std::unique_ptr<FaderCardComponent> eqHarsh;
    bool wasHarshHovered = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RhythmView)
};

} // namespace GuitarFixUI
