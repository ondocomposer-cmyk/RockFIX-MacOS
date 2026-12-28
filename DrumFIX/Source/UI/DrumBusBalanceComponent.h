#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "InterPluginLearnHub.h"
#include "SnapshotBalanceManager.h"

namespace DrumFixUI
{

class BalanceActionButton : public juce::Button
{
public:
    BalanceActionButton(const juce::String& defaultTitle, juce::Colour accent)
        : juce::Button(defaultTitle), title(defaultTitle), baseAccent(accent)
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void setTitle(const juce::String& newTitle)
    {
        title = newTitle;
        repaint();
    }

    void setStatus(const juce::String& text, juce::Colour col, bool active)
    {
        if (statusText != text || statusCol != col || isActivePulse != active)
        {
            statusText = text;
            statusCol = col;
            isActivePulse = active;
            repaint();
        }
    }

    void updateAnimation(float deltaSec)
    {
        if (isActivePulse)
        {
            animTime += deltaSec * 6.0f;
            if (animTime > juce::MathConstants<float>::twoPi * 10.0f)
                animTime = 0.0f;
            repaint();
        }
    }

    void paintButton(juce::Graphics& g, bool /*shouldDrawButtonAsHighlighted*/, bool /*shouldDrawButtonAsDown*/) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        float radius = 7.0f;

        if (!isEnabled())
        {
            g.setColour(juce::Colour(0xff12161c));
            g.fillRoundedRectangle(bounds, radius);
            g.setColour(juce::Colour(0xff1e2632));
            g.drawRoundedRectangle(bounds, radius, 1.0f);
            g.setFont(getUnifiedFont(13.0f, true));
            g.setColour(Colors::textMuted.withAlpha(0.45f));
            auto textRect = bounds.withTrimmedLeft(14.0f).withTrimmedRight(14.0f);
            g.drawFittedText(title, textRect.toNearestInt(), juce::Justification::centred, 1, 0.7f);
            return;
        }

        juce::Colour currentAccent = (isActivePulse || statusText.isNotEmpty()) ? statusCol : baseAccent;

        // Background
        juce::Colour fillTop = isDown() ? juce::Colour(0xff161d25) : (isOver() ? juce::Colour(0xff2d3745) : juce::Colour(0xff222a35));
        juce::Colour fillBot = isDown() ? juce::Colour(0xff0f141a) : (isOver() ? juce::Colour(0xff1b222c) : juce::Colour(0xff151b22));

        if (isActivePulse)
        {
            float pulse = 0.5f + 0.5f * std::sin(animTime);
            fillTop = fillTop.interpolatedWith(statusCol.withAlpha(0.28f), pulse);
            fillBot = fillBot.interpolatedWith(statusCol.withAlpha(0.14f), pulse);
        }
        else if (statusText.isNotEmpty())
        {
            fillTop = fillTop.interpolatedWith(statusCol.withAlpha(0.22f), 0.7f);
            fillBot = fillBot.interpolatedWith(statusCol.withAlpha(0.12f), 0.7f);
        }

        juce::ColourGradient grad(fillTop, bounds.getCentreX(), bounds.getY(),
                                  fillBot, bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, radius);

        // Top edge light highlight
        g.setColour(juce::Colour(0x35ffffff));
        g.drawLine(bounds.getX() + 3.0f, bounds.getY() + 1.0f, bounds.getRight() - 3.0f, bounds.getY() + 1.0f, 1.0f);

        // Pulse glow halo
        if (isActivePulse)
        {
            float pulse = 0.5f + 0.5f * std::sin(animTime);
            g.setColour(statusCol.withAlpha(0.35f * pulse));
            g.drawRoundedRectangle(bounds.expanded(2.0f), radius + 1.0f, 1.5f);
        }

        // Subtle accent border
        float borderW = (isActivePulse || statusText.isNotEmpty()) ? 1.6f : 1.2f;
        juce::Colour borderCol = isOver() ? currentAccent.withAlpha(0.85f) : currentAccent.withAlpha(0.40f);
        if (isActivePulse)
        {
            float pulse = 0.6f + 0.4f * std::sin(animTime);
            borderCol = statusCol.withAlpha(pulse);
        }
        else if (statusText.isNotEmpty())
        {
            borderCol = statusCol;
        }
        g.setColour(borderCol);
        g.drawRoundedRectangle(bounds, radius, borderW);

        // Glowing bottom accent line (3.0px)
        float lineWidth = bounds.getWidth() * 0.60f;
        float lineX = bounds.getX() + (bounds.getWidth() - lineWidth) * 0.5f;
        auto bottomLine = juce::Rectangle<float>(lineX, bounds.getBottom() - 3.5f, lineWidth, 2.5f);

        g.setColour(currentAccent.withAlpha(isOver() ? 0.60f : 0.35f));
        g.fillRoundedRectangle(bottomLine.expanded(1.0f, 1.0f), 2.0f);
        g.setColour(currentAccent);
        g.fillRoundedRectangle(bottomLine, 1.25f);

        // Status LED on left side
        const float ledSize = 6.5f;
        auto ledRect = juce::Rectangle<float>(bounds.getX() + 14.0f, bounds.getCentreY() - (ledSize * 0.5f), ledSize, ledSize);
        g.setColour(currentAccent);
        g.fillEllipse(ledRect);
        g.setColour(currentAccent.withAlpha(0.4f));
        g.drawEllipse(ledRect.expanded(1.5f), 1.0f);

        // Text rendering
        auto textRect = bounds.withTrimmedLeft(26.0f).withTrimmedRight(14.0f);
        if (isDown()) textRect.translate(0, 1);

        g.setFont(getUnifiedFont(13.0f, true));
        if (statusText.isNotEmpty())
        {
            g.setColour(statusCol);
            g.drawFittedText(statusText, textRect.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
        else
        {
            g.setColour(isDown() ? currentAccent : (isOver() ? juce::Colours::white : Colors::mintWhite));
            g.drawFittedText(title, textRect.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
    }

private:
    juce::String title;
    juce::Colour baseAccent;
    juce::String statusText;
    juce::Colour statusCol { juce::Colours::white };
    bool isActivePulse = false;
    float animTime = 0.0f;
};

class DrumBusBalanceComponent : public juce::Component,
                                public juce::Timer
{
public:
    DrumBusBalanceComponent();
    ~DrumBusBalanceComponent() override;

    std::function<void()> onInputBalanceClicked;
    std::function<void()> onTracksBalanceClicked;

    void setLanguage(int lang);
    void updateTimerTick();
    void timerCallback() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    int currentLanguage = 0;

    BalanceActionButton inputBalBtn { "INPUT BALANCE", Colors::neonCyan };
    BalanceActionButton tracksBalBtn { "TRACKS BALANCE", Colors::accentAmber };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrumBusBalanceComponent)
};

} // namespace DrumFixUI
