#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "UI/HeaderComponent.h"
#include "UI/ModuleTabBar.h"
#include "UI/StartModuleView.h"
#include "UI/MixModuleView.h"
#include "UI/ReverbModuleView.h"
#include "UI/PlaceholderView.h"
#include "UI/OutputCardComponent.h"

class MasterFixAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      public juce::Timer
{
public:
    explicit MasterFixAudioProcessorEditor(MasterFixAudioProcessor&);
    ~MasterFixAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    MasterFixAudioProcessor& audioProcessor;

    MasterFixUI::HeaderComponent header;
    MasterFixUI::ModuleTabBar tabBar;
    MasterFixUI::OutputCardComponent outputCard;

    std::unique_ptr<MasterFixUI::StartModuleView> startView;
    std::unique_ptr<MasterFixUI::MixModuleView> mixView;
    std::unique_ptr<MasterFixUI::ReverbModuleView> reverbView;
    std::unique_ptr<MasterFixUI::PlaceholderView> placeholderView;

    static constexpr int headerHeight = 54;
    static constexpr int tabBarHeight = 44;
    static constexpr int footerHeight = 24;

    bool isChorusHovered { false };
    bool isPumpHovered { false };
    bool isAutoBalanceHovered { false };
    int lastSeenLocalPreset { -1 };
    uint32_t lastSeenGlobalSnapshotEpoch { 0 };
    bool lastCanUndo { false };
    int lastUndoCount { -1 };
    bool lastCanRedo { false };
    int lastRedoCount { -1 };

    void switchTab(int tabIndex);
    void handlePresetChange(int targetPreset);
    void updateUndoRedoButtons();
    void syncUIFromProcessorHistory();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MasterFixAudioProcessorEditor)
};
