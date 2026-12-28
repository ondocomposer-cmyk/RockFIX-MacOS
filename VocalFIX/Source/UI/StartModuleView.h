#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"
#include "BannerComponent.h"
#include "InfoCardComponent.h"
#include "OutputCardComponent.h"
#include "VisualizerComponent.h"

namespace VocalFixUI
{

class StartModuleView : public juce::Component
{
public:
    StartModuleView(juce::AudioProcessorValueTreeState& apvts);
    ~StartModuleView() override = default;

    void setLanguage(int langIndex);
    void setVocalMode(int modeIndex);
    void syncFromParameters();

    void pushOscilloscopeSample(float s) { visualizer.pushSample(s); }
    void setOutputLevels(float l, float r) { outputCard.setLevels(l, r); }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    juce::AudioProcessorValueTreeState& apvtsRef;
    int currentMode { 0 };
    int currentLanguage { 0 };

    VisualizerComponent visualizer;
    BannerComponent banner;
    InfoCardComponent infoCard;
    InfoCardComponent calibCard;
    OutputCardComponent outputCard;

    void updateInfoText();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StartModuleView)
};

} // namespace VocalFixUI
