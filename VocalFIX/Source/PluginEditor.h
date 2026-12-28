#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/DesignSystem.h"
#include "UI/HeaderComponent.h"
#include "UI/ModuleTabBar.h"
#include "UI/FirstBootScreen.h"
#include "UI/StartModuleView.h"
#include "UI/EqModuleView.h"
#include "UI/CompModuleView.h"
#include "UI/SatModuleView.h"
#include "UI/SpaceModuleView.h"

namespace AsanovSound
{

class VocalFixAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     public juce::Timer
{
public:
    explicit VocalFixAudioProcessorEditor(VocalFixAudioProcessor&);
    ~VocalFixAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

    void setTab(int tabIndex);
    void setMode(int modeIndex, bool applyDefaults = false);
    void setLanguage(int langIndex);
    void updateWelcomeVisibility();

private:
    VocalFixAudioProcessor& processor;

    VocalFixUI::HeaderComponent header;
    VocalFixUI::ModuleTabBar tabBar;
    VocalFixUI::FirstBootScreen firstBoot;

    VocalFixUI::StartModuleView startView;
    VocalFixUI::EqModuleView eqView;
    VocalFixUI::CompModuleView compView;
    VocalFixUI::SatModuleView satView;
    VocalFixUI::SpaceModuleView spaceView;

    int currentTab { 0 };
    int currentMode { 0 };
    bool lastSeenConfigured { false };
    int currentLanguage { 0 };
    int lastSeenLocalPreset { -1 };
    uint32_t lastSeenGlobalSnapshotEpoch { 0 };
    bool lastCanUndo { false };
    int lastUndoCount { -1 };
    bool lastCanRedo { false };
    int lastRedoCount { -1 };
    bool isBrightSandHovered { false };

    static constexpr int headerHeight = 54;
    static constexpr int tabBarHeight = 44;

    void refreshPresetList();
    void updateUndoRedoButtons();
    void syncUIFromProcessorHistory();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VocalFixAudioProcessorEditor)
};

} // namespace AsanovSound
