#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "VisualizerComponent.h"
#include "BannerComponent.h"
#include "FaderCardComponent.h"
#include "OutputCardComponent.h"
#include "LeadCleanCrunchStartCard.h"
#include "LeadCleanDelayCardComponent.h"
#include "../Common/LeadCleanCrunchSyncHub.h"
#include <memory>

class GuitarFixAudioProcessor;

namespace GuitarFixUI
{

class LeadCleanCrunchView : public juce::Component
{
public:
    explicit LeadCleanCrunchView(GuitarFixAudioProcessor& proc);
    ~LeadCleanCrunchView() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    void setTab(int tabIndex);
    int getTab() const noexcept { return currentTab; }

    void setLanguage(int langIndex);
    void updateMetering();

private:
    GuitarFixAudioProcessor& processor;

    int currentTab = 0; // 0 = START, 1 = EQ
    int currentLanguage = 0;
    uint32_t lastLocalSyncEpoch { 0 };

    VisualizerComponent visualizer;
    BannerComponent banner;
    OutputCardComponent outputCard;

    // Tab 0: START
    std::unique_ptr<LeadCleanVocalRoleCard> roleCard;
    std::unique_ptr<LeadCleanToneRigCard> toneRigCard;
    std::unique_ptr<LeadCleanDelayCardComponent> delayCard;

    // Tab 1: EQ (5 Surgical Bands)
    std::unique_ptr<FaderCardComponent> eqHpf;
    std::unique_ptr<FaderCardComponent> eqBody;
    std::unique_ptr<FaderCardComponent> eqNose;
    std::unique_ptr<FaderCardComponent> eqSing;
    std::unique_ptr<FaderCardComponent> eqSilk;

    // Tab 2: COMP (Opto Sustain Engine)
    std::unique_ptr<FaderCardComponent> compSustain;
    std::unique_ptr<FaderCardComponent> compRelease;
    std::unique_ptr<juce::Component> compInfoCard;

    void createStartComponents();
    void createEqComponents();
    void createCompComponents();
    void updateBannerText();
    void syncVisualizerEQ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadCleanCrunchView)
};

} // namespace GuitarFixUI
