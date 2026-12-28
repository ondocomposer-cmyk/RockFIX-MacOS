#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/DesignSystem.h"
#include "UI/HeaderComponent.h"
#include "UI/ModuleTabBar.h"
#include "UI/FirstBootScreen.h"
#include "UI/KickView.h"
#include "UI/SnareView.h"
#include "UI/TomsView.h"
#include "UI/HiHatView.h"
#include "UI/OverheadsView.h"
#include "UI/RoomView.h"
#include "UI/DrumBusView.h"

namespace DrumFixContainer
{

class DrumFixContainerAudioProcessorEditor : public juce::AudioProcessorEditor,
                                             public juce::Timer,
                                             public juce::FileDragAndDropTarget
{
public:
    explicit DrumFixContainerAudioProcessorEditor(DrumFixContainerAudioProcessor&);
    ~DrumFixContainerAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

    void setSubPluginSlot(int slotIndex);
    void updateWelcomeVisibility();
    void syncPresetUI(int presetIndex);

private:
    DrumFixContainerAudioProcessor& processor;

    DrumFixUI::HeaderComponent header;
    DrumFixUI::ModuleTabBar tabBar;
    DrumFixUI::FirstBootScreen firstBoot;

    std::unique_ptr<DrumFixUI::KickView> kickView;
    std::unique_ptr<DrumFixUI::SnareView> snareView;
    std::unique_ptr<DrumFixUI::TomsView> tomsView;
    std::unique_ptr<DrumFixUI::HiHatView> hiHatView;
    std::unique_ptr<DrumFixUI::OverheadsView> overheadsView;
    std::unique_ptr<DrumFixUI::RoomView> roomView;
    std::unique_ptr<DrumFixUI::DrumBusView> drumBusView;

    int currentSlotIndex = -1;
    bool lastSeenConfigured { false };
    int lastSeenLocalPreset { -1 };
    uint32_t lastSeenPresetEpoch { 0 };
    uint32_t lastSeenGlobalSnapshotEpoch { 0 };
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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrumFixContainerAudioProcessorEditor)
};

} // namespace DrumFixContainer
