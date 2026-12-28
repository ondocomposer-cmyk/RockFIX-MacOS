#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"
#include "BannerComponent.h"
#include "FaderCardComponent.h"
#include "InfoCardComponent.h"
#include "OutputCardComponent.h"
#include "VisualizerComponent.h"

namespace VocalFixUI
{

class SatModuleView : public juce::Component
{
public:
    SatModuleView(juce::AudioProcessorValueTreeState& apvts);
    ~SatModuleView() override = default;

    void setLanguage(int langIndex);
    void setVocalMode(int modeIndex);
    void syncFromParameters();

    void pushOscilloscopeSample(float s) { visualizer.pushSample(s); }
    void pushSaturationSamples(const float* inSamples, const float* outSamples, int numSamples, float drive, float sub = 0.0f)
    {
        visualizer.pushSaturationSamples(inSamples, outSamples, numSamples, drive, sub);
    }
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

    std::unique_ptr<FaderCardComponent> faderGrit;
    OutputCardComponent outputCard;

    void updateTexts();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SatModuleView)
};

} // namespace VocalFixUI
