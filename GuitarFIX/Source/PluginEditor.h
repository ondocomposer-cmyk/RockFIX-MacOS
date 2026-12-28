#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/DesignSystem.h"
#include "UI/HeaderComponent.h"
#include "UI/ModuleTabBar.h"
#include "UI/FirstBootScreen.h"
#include "UI/SetupWizardComponent.h"
#include "UI/BassView.h"
#include "UI/RhythmView.h"
#include "UI/AcousticView.h"
#include "UI/CleanCrunchView.h"
#include "UI/LeadCleanCrunchView.h"
#include "UI/LeadDistView.h"
#include "UI/PlaceholderView.h"

class GuitarFixAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      public juce::Timer,
                                      public juce::FileDragAndDropTarget
{
public:
    explicit GuitarFixAudioProcessorEditor(GuitarFixAudioProcessor&);
    ~GuitarFixAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    void setGuitarSlot(int slotIndex);
    void updateWelcomeVisibility();
    void syncPresetUI(int presetIndex);

private:
    GuitarFixAudioProcessor& processorRef;

    GuitarFixUI::HeaderComponent header;
    GuitarFixUI::ModuleTabBar tabBar;
    GuitarFixUI::SetupWizardComponent wizard;
    GuitarFixUI::FirstBootScreen firstBoot;

    std::unique_ptr<GuitarFixUI::BassView> bassView;
    std::unique_ptr<GuitarFixUI::AcousticView> acousticView;
    std::unique_ptr<GuitarFixUI::RhythmView> rhythmView;
    std::unique_ptr<GuitarFixUI::CleanCrunchView> cleanCrunchView;
    std::unique_ptr<GuitarFixUI::LeadCleanCrunchView> leadCleanCrunchView;
    std::unique_ptr<GuitarFixUI::LeadDistView> leadDistView;
    std::unique_ptr<GuitarFixUI::PlaceholderView> placeholderView;

    int currentSlotIndex = -1;
    bool lastSeenWelcomeDismissed { false };
    int lastSeenLocalPreset { -1 };
    uint32_t lastSeenPresetEpoch { 0 };
    uint32_t lastSeenGlobalSnapshotEpoch { 0 };
    juce::String footerHoverHint;
    bool lastCanUndo { false };
    int lastUndoCount { -1 };
    bool lastCanRedo { false };
    int lastRedoCount { -1 };
    static constexpr int headerHeight = 54;
    static constexpr int tabBarHeight = 44;

    void refreshPresetList();
    void updateModuleTabs(int slotIndex);
    void updateLanguage(int lang);
    void updateUndoRedoButtons();
    void syncUIFromProcessorHistory();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GuitarFixAudioProcessorEditor)
};
