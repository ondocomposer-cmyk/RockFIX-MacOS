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
#include "../SubPlugins/TomFix/PluginProcessor.h"
#include "../SubPlugins/TomFix/TomsSyncBus.h"

namespace DrumFixUI
{

class TomsView : public juce::Component
{
public:
    explicit TomsView(TomFix::TomFixAudioProcessor& proc);
    ~TomsView() override;

    void setTab(int tabIndex);
    void setTomIndex(int tomIndex, bool notifyHost = true);
    void setLanguage(int langIndex);
    void updateMetering();

    void loadAudioFile(const juce::File& f);
    void broadcastTomSync(const juce::String& paramId, float value, const juce::String& textData = {});

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    TomFix::TomFixAudioProcessor& processor;
    int currentTab = 0; // 0=START, 1=GATE, 2=EQ, 3=SAT, 4=COMP
    int currentTom = 0;
    int currentLanguage = 0;
    uint64_t lastSyncSeq = 0;

    UnifiedTabLookAndFeel tomBtnLaf;
    std::array<std::unique_ptr<juce::TextButton>, 5> tomButtons;
    std::unique_ptr<juce::TextButton> tomSyncButton;
    void updateSyncButtonText();

    VisualizerComponent visualizer;
    BannerComponent banner;
    OutputCardComponent outputCard;

    // Start Tab (Tom Track Selection)
    std::unique_ptr<InfoCardComponent> startInfo;

    // Gate Tab (combines Gate & De-Bleed)
    std::unique_ptr<InfoCardComponent> gateInfo;
    std::unique_ptr<FaderCardComponent> threshFader;
    std::unique_ptr<FaderCardComponent> gateFader;
    std::unique_ptr<FaderCardComponent> debleedFader;

    // EQ Tab
    std::unique_ptr<FaderCardComponent> eqBody;
    std::unique_ptr<FaderCardComponent> eqMud;
    std::unique_ptr<FaderCardComponent> eqAttack;
    std::unique_ptr<FaderCardComponent> eqClick;

    // Sat Tab
    std::unique_ptr<InfoCardComponent> satInfo;
    std::unique_ptr<FaderCardComponent> satDrive;

    // Comp Tab
    std::unique_ptr<InfoCardComponent> compInfo;
    std::unique_ptr<CompStyleCardComponent> compStyleCard;

    // Limit Tab
    std::unique_ptr<LimitCardComponent> limitCard;

    void updateTabVisibility();
    void updateCompInfo(int styleIdx);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TomsView)
};

} // namespace DrumFixUI
