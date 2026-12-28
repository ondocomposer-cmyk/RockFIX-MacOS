#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "VisualizerComponent.h"
#include "BannerComponent.h"
#include "FaderCardComponent.h"
#include "OutputCardComponent.h"
#include "LeadDistStartCard.h"
#include "LeadCleanDelayCardComponent.h"
#include "../Common/LeadDistSyncHub.h"
#include <memory>

class GuitarFixAudioProcessor;

namespace GuitarFixUI
{

class LeadDistView : public juce::Component
{
public:
    explicit LeadDistView(GuitarFixAudioProcessor& proc);
    ~LeadDistView() override;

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
    std::unique_ptr<LeadDistVocalRoleCard> roleCard;
    std::unique_ptr<LeadDistToneRigCard> toneRigCard;
    std::unique_ptr<LeadCleanDelayCardComponent> delayCard;

    // Tab 1: EQ (3 Bands + Fixed HPF)
    std::unique_ptr<FaderCardComponent> eqHpf;
    std::unique_ptr<FaderCardComponent> eqBody;
    std::unique_ptr<FaderCardComponent> eqAggression;
    std::unique_ptr<FaderCardComponent> eqBright;

    void createStartComponents();
    void createEqComponents();
    void updateBannerText();
    void syncVisualizerEQ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadDistView)
};

} // namespace GuitarFixUI
