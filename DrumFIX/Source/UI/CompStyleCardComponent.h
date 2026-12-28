#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"
#include "../Common/Localization.h"
#include <vector>
#include <functional>
#include <cmath>
#include <algorithm>

namespace DrumFixUI
{

struct CompStyleOption
{
    juce::String nameRu;
    juce::String nameEn;
    juce::String descRu;
    juce::String descEn;
    juce::Colour accentColor { Colors::neonCyan };
};

// ==============================================================================
// CompStyleButton: Large hardware-style tile button
// ==============================================================================
class CompStyleButton : public juce::Button
{
public:
    CompStyleButton(const juce::String& ru, const juce::String& en, juce::Colour accent)
        : juce::Button("CompStyleButton"), nameRu(ru), nameEn(en), accentCol(accent)
    {
        setClickingTogglesState(false);
    }

    void setLanguage(int lang)
    {
        currentLang = lang;
        repaint();
    }

    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        auto bounds = getLocalBounds().toFloat();
        const bool isToggled = getToggleState();

        juce::Colour bgCol;
        juce::Colour borderCol;
        juce::Colour textCol;

        if (isToggled)
        {
            bgCol = juce::Colour(0xff262a32);
            borderCol = accentCol;
            textCol = juce::Colours::white;
        }
        else
        {
            bgCol = shouldDrawButtonAsHighlighted ? juce::Colour(0xff22262e) : juce::Colour(0xff1b1d22);
            borderCol = shouldDrawButtonAsHighlighted ? juce::Colour(0xff454e5b) : juce::Colour(0xff30333a);
            textCol = shouldDrawButtonAsHighlighted ? Colors::mintWhite : juce::Colour(0xff8a8f98);
        }

        if (shouldDrawButtonAsDown)
            bgCol = bgCol.darker(0.2f);

        // Fill background
        g.setColour(bgCol);
        g.fillRoundedRectangle(bounds, 6.0f);

        // Active neon glow and border
        if (isToggled)
        {
            g.setColour(accentCol.withAlpha(0.25f));
            g.drawRoundedRectangle(bounds.expanded(1.0f), 7.0f, 2.0f);
            g.setColour(borderCol);
            g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, 1.5f);
        }
        else
        {
            g.setColour(borderCol);
            g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, 1.0f);
        }

        // Button title
        juce::String text = (currentLang == 0) ? nameRu : nameEn;
        g.setFont(getUnifiedFont(13.5f, true));
        g.setColour(textCol);
        g.drawFittedText(text, bounds.toNearestInt().reduced(6, 2), juce::Justification::centred, 1, 0.70f);
    }

    void mouseEnter(const juce::MouseEvent&) override
    {
        if (onHover) onHover(true);
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (onHover) onHover(false);
    }

    std::function<void(bool hovered)> onHover;

private:
    juce::String nameRu;
    juce::String nameEn;
    juce::Colour accentCol;
    int currentLang = 0;
};

// ==============================================================================
// CompStyleCardComponent: Style Selector Radio Group with Integrated GR Meter
// ==============================================================================
class CompStyleCardComponent : public juce::Component
{
public:
    CompStyleCardComponent(const juce::String& tRu,
                           const juce::String& tEn,
                           const std::vector<CompStyleOption>& opts,
                           juce::Colour topAccent = Colors::neonCyan)
        : titleRu(tRu), titleEn(tEn), options(opts), topAccentColor(topAccent)
    {
        for (size_t i = 0; i < options.size(); ++i)
        {
            auto btn = std::make_unique<CompStyleButton>(options[i].nameRu, options[i].nameEn, options[i].accentColor);
            btn->setLanguage(currentLang);
            const int idx = (int)i;

            btn->onClick = [this, idx]()
            {
                setSelectedStyle(idx, true);
            };

            btn->onHover = [this, idx](bool hovered)
            {
                if (onStyleHovered)
                    onStyleHovered(hovered ? idx : -1);
            };

            addAndMakeVisible(*btn);
            buttons.push_back(std::move(btn));
        }

        setSelectedStyle(0, false);
    }

    ~CompStyleCardComponent() override = default;

    void setLanguage(int lang)
    {
        currentLang = lang;
        for (auto& btn : buttons)
            btn->setLanguage(lang);
        repaint();
    }

    void syncFromParameter(int idx)
    {
        setSelectedStyle(idx, false);
    }

    void setSelectedStyle(int index, bool notify = true)
    {
        index = std::clamp(index, 0, (int)buttons.size() - 1);
        selectedIndex = index;
        for (size_t i = 0; i < buttons.size(); ++i)
            buttons[i]->setToggleState((int)i == selectedIndex, juce::dontSendNotification);

        if (notify && onStyleSelected)
            onStyleSelected(selectedIndex);

        repaint();
    }

    int getSelectedStyle() const noexcept { return selectedIndex; }

    const CompStyleOption& getOption(int idx) const
    {
        idx = std::clamp(idx, 0, (int)options.size() - 1);
        return options[(size_t)idx];
    }

    void setGainReduction(float grDb)
    {
        float target = std::max(0.0f, grDb);
        if (target > smoothGR)
            smoothGR = target;
        else
            smoothGR = smoothGR * 0.85f + target * 0.15f;

        if (smoothGR < 0.01f)
            smoothGR = 0.0f;

        repaint();
    }

    std::function<void(int newStyleIndex)> onStyleSelected;
    std::function<void(int hoveredStyleIndex)> onStyleHovered; // -1 if unhovered

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();

        // Card chassis background
        juce::ColourGradient cardGrad(juce::Colour(0xff181d25), bounds.getCentreX(), bounds.getY(),
                                      juce::Colour(0xff12161c), bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(cardGrad);
        g.fillRoundedRectangle(bounds, 10.0f);

        // Outer Border
        g.setColour(Colors::cardBorder);
        g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.0f);

        // Top Glowing Accent Line
        float topW = bounds.getWidth() * 0.45f;
        float topX = bounds.getX() + (bounds.getWidth() - topW) * 0.5f;
        auto topAccent = juce::Rectangle<float>(topX, bounds.getY(), topW, 3.5f);
        g.setColour(topAccentColor.withAlpha(0.40f));
        g.fillRoundedRectangle(topAccent.expanded(1.0f, 1.0f), 2.0f);
        g.setColour(topAccentColor);
        g.fillRoundedRectangle(topAccent, 1.75f);

        // Card Title
        juce::String mainTitle = (currentLang == 0) ? titleRu : titleEn;
        g.setFont(getUnifiedFont(13.0f, true));
        g.setColour(Colors::mintWhite);
        g.drawText(toUpperUnicode(mainTitle), 14, 15, getWidth() - 28, 18, juce::Justification::centred);

        // Subtitle
        juce::String subTitle = (currentLang == 0) ? DRUMFIX_STR("ВЫБОР СТИЛЯ (ZERO-GUESSWORK)") : "ZERO-GUESSWORK STYLE";
        g.setFont(getUnifiedFont(10.0f, false));
        g.setColour(Colors::textMuted);
        g.drawText(subTitle, 14, 35, getWidth() - 28, 16, juce::Justification::centred);

        // Gain Reduction Meter on the right
        const float mW = 9.0f;
        const float mX = (float)getWidth() - 24.0f;
        const float mY = (float)meterY;
        const float mH = (float)meterH;

        if (mH > 20.0f)
        {
            // "GR" title
            g.setFont(getUnifiedFont(8.5f, true));
            g.setColour(Colors::textMuted);
            g.drawText("GR", (int)mX - 6, (int)mY - 15, (int)mW + 12, 12, juce::Justification::centred);

            // Meter groove
            g.setColour(juce::Colour(0xff090c0f));
            g.fillRoundedRectangle(mX, mY, mW, mH, 3.0f);
            g.setColour(juce::Colour(0xff1d2530));
            g.drawRoundedRectangle(mX, mY, mW, mH, 3.0f, 0.8f);

            // Meter fill
            if (smoothGR > 0.05f)
            {
                float maxRangeDb = 12.0f;
                float norm = std::clamp(smoothGR / maxRangeDb, 0.0f, 1.0f);
                float barH = mH * norm;
                if (barH >= 1.0f)
                {
                    juce::Colour col = (smoothGR >= 6.0f) ? Colors::accentRed
                                     : ((smoothGR >= 3.0f) ? Colors::accentAmber : Colors::accentGreen);

                    g.setColour(col);
                    g.fillRoundedRectangle(mX + 1.0f, mY + 1.0f, mW - 2.0f, barH, 2.0f);
                }
            }

            // Scale Ticks
            const float ticksDb[] = { 0.0f, 3.0f, 6.0f, 9.0f, 12.0f };
            g.setFont(getUnifiedFont(7.5f, false));
            for (float db : ticksDb)
            {
                float ty = mY + (db / 12.0f) * mH;
                g.setColour(juce::Colour(0x40ffffff));
                g.drawLine(mX - 3.0f, ty, mX - 1.0f, ty, 1.0f);
                if (db == 0.0f || db == 6.0f || db == 12.0f)
                {
                    g.setColour(Colors::textMuted);
                    g.drawText(juce::String((int)db), (int)mX - 18, (int)ty - 4, 14, 9, juce::Justification::right);
                }
            }
        }
    }

    void resized() override
    {
        const int w = getWidth();
        const int h = getHeight();

        const int workY = 62;
        const int meterRightMargin = 24;
        const int buttonsRightPad = 52;
        const int leftPad = 16;
        const int buttonsAreaW = w - leftPad - buttonsRightPad;

        const size_t num = buttons.size();

        if (num == 4) // 2x2 Grid
        {
            const int gapX = 12;
            const int gapY = 12;
            const int colW = (buttonsAreaW - gapX) / 2;
            const int rowH = std::clamp((h - workY - 24 - gapY) / 2, 48, 70);

            meterY = workY;
            meterH = rowH * 2 + gapY;

            buttons[0]->setBounds(leftPad, workY, colW, rowH);
            buttons[1]->setBounds(leftPad + colW + gapX, workY, colW, rowH);
            buttons[2]->setBounds(leftPad, workY + rowH + gapY, colW, rowH);
            buttons[3]->setBounds(leftPad + colW + gapX, workY + rowH + gapY, colW, rowH);
        }
        else if (num == 3) // 1x3 Stacked Tiles
        {
            const int gapY = 10;
            const int btnW = buttonsAreaW;
            const int rowH = std::clamp((h - workY - 24 - gapY * 2) / 3, 44, 58);

            meterY = workY;
            meterH = rowH * 3 + gapY * 2;

            for (size_t i = 0; i < 3; ++i)
            {
                buttons[i]->setBounds(leftPad, workY + (int)i * (rowH + gapY), btnW, rowH);
            }
        }
    }

private:
    juce::String titleRu;
    juce::String titleEn;
    std::vector<CompStyleOption> options;
    juce::Colour topAccentColor;

    std::vector<std::unique_ptr<CompStyleButton>> buttons;

    int selectedIndex = 0;
    int currentLang = 0;

    float smoothGR = 0.0f;
    int meterY = 62;
    int meterH = 140;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CompStyleCardComponent)
};

} // namespace DrumFixUI
