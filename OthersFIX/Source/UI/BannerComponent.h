#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"

namespace OthersFixUI
{

class BannerComponent : public juce::Component
{
public:
    BannerComponent() = default;
    ~BannerComponent() override = default;

    void setTitle(const juce::String& newTitle)
    {
        title = newTitle;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();

        // Dark slate pill matching DrumFIX
        juce::ColourGradient bg(juce::Colour(0xff12171e), bounds.getCentreX(), bounds.getY(),
                                juce::Colour(0xff0d1116), bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(bg);
        g.fillRoundedRectangle(bounds, 5.0f);

        // Frame border
        g.setColour(juce::Colour(0xff1f2a36));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 5.0f, 1.0f);

        // Glowing Top Neon Cyan Line
        auto topLine = juce::Rectangle<float>(bounds.getX() + 6.0f, bounds.getY(), bounds.getWidth() - 12.0f, 2.5f);
        g.setColour(Colors::neonCyan.withAlpha(0.40f));
        g.fillRoundedRectangle(topLine.expanded(0.0f, 1.0f), 2.0f);
        g.setColour(Colors::cyanBright);
        g.fillRoundedRectangle(topLine, 1.25f);

        // Centered Bold Cyan Title Text (15.5pt, Segoe UI Bold)
        g.setFont(getUnifiedFont(15.5f, true));
        g.setColour(Colors::cyanBright);
        g.drawFittedText(title, getLocalBounds().reduced(8, 2), juce::Justification::centred, 1, 0.7f);
    }

private:
    juce::String title;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BannerComponent)
};

} // namespace OthersFixUI
