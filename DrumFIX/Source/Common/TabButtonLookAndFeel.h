#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace DrumFixUI
{

class TabButtonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour&,
                              bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
        const bool isToggled = button.getToggleState();

        if (isToggled || shouldDrawButtonAsDown)
        {
            // Active tab: deep navy/glass gradient
            juce::ColourGradient grad(juce::Colour(0xff222b3d), bounds.getX(), bounds.getY(),
                                      juce::Colour(0xff141824), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(bounds, 6.0f);

            // Active cyan border
            g.setColour(juce::Colour(0xff00d4ff));
            g.drawRoundedRectangle(bounds, 6.0f, 1.2f);

            // Glowing bottom accent indicator
            g.setColour(juce::Colour(0xff00d4ff));
            g.fillRoundedRectangle(bounds.getX() + 8.0f, bounds.getBottom() - 3.0f, bounds.getWidth() - 16.0f, 2.5f, 1.0f);
        }
        else
        {
            // Inactive tab with clean static cool bluish border (no flickering)
            juce::Colour bg = shouldDrawButtonAsHighlighted ? juce::Colour(0xff182230) : juce::Colour(0xff11141c);
            g.setColour(bg);
            g.fillRoundedRectangle(bounds, 6.0f);

            auto coolBorder = shouldDrawButtonAsHighlighted ? juce::Colour(0xff00d4ff).withAlpha(0.60f) : juce::Colour(0xff00d4ff).withAlpha(0.25f);
            g.setColour(coolBorder);
            g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
        }
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool) override
    {
        auto bounds = button.getLocalBounds().toFloat();
        const bool isToggled = button.getToggleState();

        // Active tab has small glowing LED dot
        if (isToggled)
        {
            float dotSize = 6.0f;
            float dotX = bounds.getX() + 8.0f;
            float dotY = bounds.getCentreY() - dotSize * 0.5f;

            g.setColour(juce::Colour(0xff00d4ff));
            g.fillEllipse(dotX, dotY, dotSize, dotSize);
            g.setColour(juce::Colour(0xff00d4ff).withAlpha(0.35f));
            g.drawEllipse(dotX - 1.5f, dotY - 1.5f, dotSize + 3.0f, dotSize + 3.0f, 1.0f);
        }

#if JUCE_MAC
        g.setFont(juce::FontOptions("Helvetica Neue", 12.0f, isToggled ? juce::Font::bold : juce::Font::plain));
#else
        g.setFont(juce::FontOptions("Segoe UI", 12.0f, isToggled ? juce::Font::bold : juce::Font::plain));
#endif
        g.setColour(isToggled ? juce::Colours::white : juce::Colour(0xff8a9bb0));
        auto textBounds = isToggled ? bounds.withTrimmedLeft(12.0f) : bounds;
        g.drawText(button.getButtonText(), textBounds.toNearestInt(), juce::Justification::centred);
    }
};

} // namespace DrumFixUI
