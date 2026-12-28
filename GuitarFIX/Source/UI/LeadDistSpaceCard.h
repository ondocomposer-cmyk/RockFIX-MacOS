#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

// ==============================================================================
// AutoDuckToggleButton: Sleek Vector Toggle Switch with Glowing Cyan/Amber LED
// ==============================================================================
class AutoDuckToggleButton : public juce::Button
{
public:
    explicit AutoDuckToggleButton(const juce::String& name = "autoduck_toggle")
        : juce::Button(name)
    {
        setClickingTogglesState(true);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void setLanguage(int langIndex)
    {
        currentLang = langIndex;
        repaint();
    }

    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        (void)shouldDrawButtonAsDown;
        auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        const bool isToggled = getToggleState();
        const float corner = 6.0f;
        const bool isEn = (currentLang == 1);

        if (isToggled)
        {
            // Active ON state
            juce::ColourGradient grad(juce::Colour(0xff182e38), bounds.getX(), bounds.getY(),
                                      juce::Colour(0xff0d1820), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(bounds, corner);

            g.setColour(Colors::neonCyan);
            g.drawRoundedRectangle(bounds, corner, 1.4f);

            // Bottom glow line
            g.setColour(Colors::neonCyan.withAlpha(0.70f));
            g.fillRoundedRectangle(bounds.getX() + 8.0f, bounds.getBottom() - 3.0f, bounds.getWidth() - 16.0f, 2.0f, 1.0f);
        }
        else
        {
            // Inactive OFF state
            juce::Colour bg = shouldDrawButtonAsHighlighted ? juce::Colour(0xff1c232e) : juce::Colour(0xff12161d);
            g.setColour(bg);
            g.fillRoundedRectangle(bounds, corner);

            g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0xff3b4a5d) : juce::Colour(0xff222a36));
            g.drawRoundedRectangle(bounds, corner, 1.0f);
        }

        // Status LED Dot
        const float dotSize = 8.0f;
        const float dotX = bounds.getX() + 14.0f;
        const float dotY = bounds.getCentreY() - dotSize * 0.5f;

        if (isToggled)
        {
            g.setColour(Colors::neonCyan.withAlpha(0.35f));
            g.fillEllipse(dotX - 2.0f, dotY - 2.0f, dotSize + 4.0f, dotSize + 4.0f);
            g.setColour(Colors::cyanBright);
            g.fillEllipse(dotX, dotY, dotSize, dotSize);
        }
        else
        {
            g.setColour(juce::Colour(0xff2b3746));
            g.fillEllipse(dotX, dotY, dotSize, dotSize);
        }

        // Text
        auto textRect = bounds.reduced(32.0f, 2.0f);
        auto topRow = textRect.removeFromTop(textRect.getHeight() * 0.55f);

        g.setFont(getUnifiedFont(13.0f, true));
        g.setColour(isToggled ? Colors::mintWhite : Colors::mintWhite.withAlpha(0.85f));
        g.drawFittedText(isEn ? "AUTO-DUCK FX" : GUITARFIX_STR("АВТО-ДАКИНГ FX"),
                         topRow.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);

        g.setFont(getUnifiedFont(10.5f, false));
        g.setColour(isToggled ? Colors::neonCyan : Colors::textMuted);
        g.drawFittedText(isToggled ? (isEn ? "ENABLED (-4.0 dB during play)" : GUITARFIX_STR("АКТИВЕН (-4.0 dB во время игры)"))
                                   : (isEn ? "BYPASSED (constant tails)" : GUITARFIX_STR("ОТКЛЮЧЕН (постоянные хвосты)")),
                         textRect.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }

private:
    int currentLang = 0;
};

// ==============================================================================
// LeadDistSpaceInfoCard: Information and Auto-Duck Control for Solo Space
// ==============================================================================
class LeadDistSpaceInfoCard : public juce::Component
{
public:
    AutoDuckToggleButton duckButton;

    LeadDistSpaceInfoCard()
    {
        addAndMakeVisible(duckButton);
    }

    void setLanguage(int langIndex)
    {
        currentLang = langIndex;
        duckButton.setLanguage(langIndex);
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(0.5f);
        const float corner = 8.0f;
        const bool isEn = (currentLang == 1);

        juce::ColourGradient grad(juce::Colour(0xff181d28), bounds.getX(), bounds.getY(),
                                  juce::Colour(0xff0f121a), bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, corner);

        g.setColour(juce::Colour(0xff273341));
        g.drawRoundedRectangle(bounds, corner, 1.0f);

        // Accent bar
        g.setColour(Colors::neonCyan);
        g.fillRoundedRectangle(bounds.getX() + 40.0f, bounds.getY() + 14.0f, bounds.getWidth() - 80.0f, 3.0f, 1.5f);

        auto area = bounds.reduced(18.0f, 24.0f);

        auto drawSection = [&](const juce::String& title, const juce::String& desc, juce::Colour col)
        {
            auto row = area.removeFromTop(44.0f);
            g.setFont(getUnifiedFont(12.0f, true));
            g.setColour(col);
            g.drawText(title, row.removeFromTop(18.0f).toNearestInt(), juce::Justification::left);

            g.setFont(getUnifiedFont(10.5f, false));
            g.setColour(Colors::mintWhite.withAlpha(0.85f));
            g.drawFittedText(desc, row.toNearestInt(), juce::Justification::left, 2, 0.7f);
            area.removeFromTop(8.0f);
        };

        drawSection(
            isEn ? "PING-PONG DELAY (1/8 L + 1/4 R):" : GUITARFIX_STR("ПИНГ-ПОНГ ДИЛЕЙ (1/8 L + 1/4 R):"),
            isEn ? "Tempo-synced dual delay with 200 Hz HPF & 5.0 kHz LPF filtering. 30% feedback for 3-4 warm repeats."
                 : GUITARFIX_STR("Темпо-синхронный дилей с фильтрацией 200 Гц - 5.0 кГц и 30% фидбеком для 3-4 мягких повторов."),
            Colors::neonCyan);

        drawSection(
            isEn ? "AMBIENT PLATE REVERB (25 ms PRE-DELAY):" : GUITARFIX_STR("ПЛЕЙТ-РЕВЕРБЕРАЦИЯ (25 мс PRE-DELAY):"),
            isEn ? "Lush studio plate acoustics providing soaring dimension without clouding guitar articulation."
                 : GUITARFIX_STR("Деликатный студийный плейт с предзадержкой 25 мс для объема без размытия нот соло."),
            Colors::accentOrange);

        drawSection(
            isEn ? "INTELLIGENT AUTO-DUCKING:" : GUITARFIX_STR("УМНЫЙ ДАКИНГ ХВОСТОВ:"),
            isEn ? "Ducks wet tails by -4.0 dB while soloist is actively playing, blossoming in note pauses."
                 : GUITARFIX_STR("Прижимает хвосты на -4.0 dB во время игры, позволяя пространству всплывать в паузах между фразами."),
            Colors::accentGreen);

        // Footer advice
        g.setFont(getUnifiedFont(10.5f, true));
        g.setColour(Colors::neonCyan);
        g.drawFittedText(isEn ? "RECOMMENDED: LEAVE AUTO-DUCK FX ENABLED FOR CLEAN SHREDDING."
                              : GUITARFIX_STR("РЕКОМЕНДАЦИЯ: ОСТАВЛЯЙТЕ АВТО-ДАКИНГ ВКЛЮЧЕННЫМ ДЛЯ ЧИТАЕМОСТИ."),
                         area.removeFromBottom(24.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(18, 20);
        // Place duckButton near the bottom before footer advice
        duckButton.setBounds(area.getX(), area.getBottom() - 72, area.getWidth(), 38);
    }

private:
    int currentLang = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadDistSpaceInfoCard)
};

} // namespace GuitarFixUI
