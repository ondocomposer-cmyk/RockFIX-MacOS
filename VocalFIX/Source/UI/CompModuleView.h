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

class CompModuleView : public juce::Component
{
public:
    CompModuleView(juce::AudioProcessorValueTreeState& apvts);
    ~CompModuleView() override = default;

    void setLanguage(int langIndex);
    void setVocalMode(int modeIndex);
    void syncFromParameters() {}
    void setTelemetry(float comp1GR, float comp2GR);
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
    InfoCardComponent statusCard;
    OutputCardComponent outputCard;

    void updateTexts();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CompModuleView)
};

// Backwards-compatibility alias
using DynamicsModuleView = CompModuleView;

} // namespace VocalFixUI
