#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"
#include "BannerComponent.h"
#include "FaderCardComponent.h"
#include "InfoCardComponent.h"
#include "OutputCardComponent.h"
#include "VisualizerComponent.h"

namespace OthersFixUI
{

class StyleModuleView : public juce::Component
{
public:
    StyleModuleView(juce::AudioProcessorValueTreeState& apvts);
    ~StyleModuleView() override = default;

    void setLanguage(int langIndex);
    void setPreset(int presetIndex);
    void pushOscilloscopeSample(float s) { visualizer.pushSample(s); }
    void setOutputLevels(float l, float r) { outputCard.setLevels(l, r); }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    juce::AudioProcessorValueTreeState& apvtsRef;
    int currentPreset { 0 };
    int currentLanguage { 0 };

    VisualizerComponent visualizer;
    BannerComponent banner;
    InfoCardComponent infoCard;

    std::unique_ptr<FaderCardComponent> faderLowCut;
    std::unique_ptr<FaderCardComponent> faderTrim;
    OutputCardComponent outputCard;

    void updateInfoText();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StyleModuleView)
};

} // namespace OthersFixUI
