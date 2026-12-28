#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"
#include "BannerComponent.h"
#include "FaderCardComponent.h"
#include "OutputCardComponent.h"
#include "VisualizerComponent.h"

namespace VocalFixUI
{

class EqModuleView : public juce::Component
{
public:
    EqModuleView(juce::AudioProcessorValueTreeState& apvts);
    ~EqModuleView() override;

    std::function<void(bool isHovered)> onBrightSandHoverChanged;

    void setLanguage(int langIndex);
    void setVocalMode(int modeIndex);
    void syncFromParameters();
    void updateTelemetryFromParameters();
    void setDeEsserGR(float deEsserGR);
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

    std::unique_ptr<FaderCardComponent> faderMud;
    std::unique_ptr<FaderCardComponent> faderForward;
    std::unique_ptr<FaderCardComponent> faderClarity;
    std::unique_ptr<FaderCardComponent> faderBrightSand;
    std::unique_ptr<FaderCardComponent> faderBiteAir;
    std::unique_ptr<FaderCardComponent> faderDeEsser;

    OutputCardComponent outputCard;

    void updateTexts();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EqModuleView)
};

} // namespace VocalFixUI
