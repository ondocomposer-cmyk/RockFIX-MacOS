#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "VisualizerComponent.h"
#include "BannerComponent.h"
#include "OutputCardComponent.h"
#include "InfoCardComponent.h"

class GuitarFixAudioProcessor;

namespace GuitarFixUI
{

class PlaceholderView : public juce::Component
{
public:
    explicit PlaceholderView(GuitarFixAudioProcessor& proc);
    ~PlaceholderView() override;

    void setSlotIndex(int slotIndex);
    void setLanguage(int langIndex);
    void updateMetering();

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    GuitarFixAudioProcessor& processor;
    int currentSlotIndex = 1;
    int currentLanguage = 0;

    VisualizerComponent visualizer;
    BannerComponent banner;
    OutputCardComponent outputCard;
    InfoCardComponent infoCard;

    void updateTexts();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlaceholderView)
};

} // namespace GuitarFixUI
