#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/DesignSystem.h"
#include "UI/HeaderComponent.h"
#include "UI/ModuleTabBar.h"
#include "UI/FirstBootScreen.h"
#include "UI/StyleModuleView.h"
#include "UI/EqMatrixModuleView.h"
#include "UI/CompModuleView.h"

namespace AsanovSound
{

class OthersFixAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      public juce::Timer
{
public:
    explicit OthersFixAudioProcessorEditor(OthersFixAudioProcessor&);
    ~OthersFixAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

    void setTab(int tabIndex);
    void setPreset(int presetIndex);
    void setLanguage(int langIndex);
    void updateWelcomeVisibility();

private:
    OthersFixAudioProcessor& processor;

    OthersFixUI::HeaderComponent header;
    OthersFixUI::ModuleTabBar tabBar;
    OthersFixUI::FirstBootScreen firstBoot;

    OthersFixUI::StyleModuleView styleView;
    OthersFixUI::EqMatrixModuleView eqView;
    OthersFixUI::CompModuleView compView;

    int currentTab { 0 };
    int currentPreset { 0 };
    bool lastSeenConfigured { false };
    int currentLanguage { 0 };
    int lastSeenLocalPreset { -1 };
    uint32_t lastSeenGlobalSnapshotEpoch { 0 };
    bool lastCanUndo { false };
    int lastUndoCount { -1 };
    bool lastCanRedo { false };
    int lastRedoCount { -1 };

    static constexpr int headerHeight = 54;
    static constexpr int tabBarHeight = 44;

    void refreshPresetList();
    void updateUndoRedoButtons();
    void syncUIFromProcessorHistory();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(OthersFixAudioProcessorEditor)
};

} // namespace AsanovSound
