#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include <array>
#include <functional>

namespace OthersFixUI
{

class FirstBootScreen : public juce::Component
{
public:
    FirstBootScreen();
    ~FirstBootScreen() override = default;

    std::function<void(int presetIndex)> onInstrumentSelected;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct InstrumentTile : public juce::Component
    {
        int presetIndex = 0;
        juce::String nameRu;
        juce::String nameEn;
        juce::Colour glowColor;
        juce::Image iconImage;
        bool isHovered = false;
        std::function<void(int)> onClick;

        void mouseEnter(const juce::MouseEvent&) override { isHovered = true; repaint(); }
        void mouseExit(const juce::MouseEvent&) override { isHovered = false; repaint(); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (e.mouseWasClicked() && onClick)
                onClick(presetIndex);
        }

        void paint(juce::Graphics& g) override;
    };

    std::array<std::unique_ptr<InstrumentTile>, 5> tiles;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FirstBootScreen)
};

} // namespace OthersFixUI
