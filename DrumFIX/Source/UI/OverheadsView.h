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
#include "../SubPlugins/OverFix/PluginProcessor.h"

namespace DrumFixUI
{

class OverheadsView : public juce::Component
{
public:
    explicit OverheadsView(OverFix::OverFixAudioProcessor& proc);
    ~OverheadsView() override;

    void setTab(int tabIndex);
    void setCymbalIndex(int cymbalIndex, bool notifyHost = true);
    void setLanguage(int langIndex);
    void updateMetering();

    void loadAudioFile(const juce::File& f);
    void broadcastOverheadsSync(const juce::String& paramId, float value, const juce::String& textData = {});

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    OverFix::OverFixAudioProcessor& processor;
    int currentTab = 0; // 0=START, 1=GATE, 2=EQ, 3=COMP
    int currentCymbal = 0;
    int currentLanguage = 0;
    uint64_t lastSyncSeq = 0;

    UnifiedTabLookAndFeel cymbalBtnLaf;
    std::array<std::unique_ptr<juce::TextButton>, 5> cymbalButtons;
    std::unique_ptr<juce::TextButton> overheadSyncButton;
    void updateSyncButtonText();
    std::unique_ptr<juce::TextButton> cutKickButton;
    std::unique_ptr<juce::TextButton> cutSnareButton;

    VisualizerComponent visualizer;
    BannerComponent banner;
    OutputCardComponent outputCard;

    // Start Tab
    std::unique_ptr<InfoCardComponent> startInfo;

    // Gate Tab (formerly De-Bleed, inheriting Snare GATE design)
    std::unique_ptr<InfoCardComponent> gateInfo;
    std::unique_ptr<FaderCardComponent> tightnessFader;

    // EQ Tab
    std::unique_ptr<FaderCardComponent> eqSmooth;
    std::unique_ptr<FaderCardComponent> eqAir;

    // Comp Tab
    std::unique_ptr<InfoCardComponent> compInfo;
    std::unique_ptr<CompStyleCardComponent> compStyleCard;

    // Limit Tab
    std::unique_ptr<LimitCardComponent> limitCard;

    void updateTabVisibility();
    void updateCompInfo(int styleIdx);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OverheadsView)
};

} // namespace DrumFixUI
