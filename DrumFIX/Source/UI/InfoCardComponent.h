#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include <vector>

namespace DrumFixUI
{

struct InfoEntry
{
    juce::String keyword;
    juce::Colour keywordColor = Colors::neonCyan;
    juce::String bodyText;
};

class InfoCardComponent : public juce::Component
{
public:
    InfoCardComponent() = default;
    ~InfoCardComponent() override = default;

    void setTopAccentColor(juce::Colour col) { topAccentColor = col; repaint(); }

    void clearEntries() { entries.clear(); footerText.clear(); repaint(); }
    void addEntry(const juce::String& keyword, juce::Colour col, const juce::String& body)
    {
        entries.push_back({ keyword, col, body });
        repaint();
    }
    void setFooterText(const juce::String& footer)
    {
        footerText = footer;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();

        // Dark Slate Card Gradient (matching FaderCardComponent)
        juce::ColourGradient cardGrad(juce::Colour(0xff181d25), bounds.getCentreX(), bounds.getY(),
                                     juce::Colour(0xff12161c), bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(cardGrad);
        g.fillRoundedRectangle(bounds, 10.0f);

        // Subtle Outer Border
        g.setColour(Colors::cardBorder);
        g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.0f);

        // Top Glowing Accent Line (Centered, ~45% width, height 3.5px) matching fader cards
        float topW = bounds.getWidth() * 0.45f;
        float topX = bounds.getX() + (bounds.getWidth() - topW) * 0.5f;
        auto topAccent = juce::Rectangle<float>(topX, bounds.getY(), topW, 3.5f);

        g.setColour(topAccentColor.withAlpha(0.40f));
        g.fillRoundedRectangle(topAccent.expanded(1.0f, 1.0f), 2.0f);
        g.setColour(topAccentColor);
        g.fillRoundedRectangle(topAccent, 1.75f);

        const float leftPad = 18.0f;
        const float textW = bounds.getWidth() - leftPad * 2.0f;
        float currentY = 18.0f;

        for (const auto& entry : entries)
        {
            juce::AttributedString as;
            as.setWordWrap(juce::AttributedString::WordWrap::byWord);
            as.setJustification(juce::Justification::centred);
            as.setLineSpacing(3.0f);

            juce::String upperKeyword = toUpperUnicode(entry.keyword);
            juce::String upperBody = toUpperUnicode(entry.bodyText);

            if (upperKeyword.isNotEmpty())
            {
                as.append(upperKeyword + " ", getUnifiedFont(14.0f, true), entry.keywordColor);
                as.append(upperBody, getUnifiedFont(14.0f, true), Colors::mintWhite);
            }
            else
            {
                as.append(upperBody, getUnifiedFont(14.0f, true), Colors::mintWhite);
            }

            juce::TextLayout layout;
            layout.createLayout(as, textW);
            layout.draw(g, juce::Rectangle<float>(leftPad, currentY, textW, layout.getHeight()));

            currentY += layout.getHeight() + 16.0f;
        }

        juce::String effectiveFooter = footerText;
        if (effectiveFooter.isEmpty())
            effectiveFooter = DRUMFIX_STR("ПРИ НАСТРОЙКЕ СЛУШАТЬ СО ВСЕЙ БАРАБАННОЙ УСТАНОВКОЙ, ЧТОБЫ ПОДОБРАТЬ НУЖНЫЙ ЗВУК.");

        if (effectiveFooter.isNotEmpty())
        {
            juce::AttributedString asFoot;
            asFoot.setWordWrap(juce::AttributedString::WordWrap::byWord);
            asFoot.setJustification(juce::Justification::centred);
            asFoot.setLineSpacing(3.0f);
            asFoot.append(toUpperUnicode(effectiveFooter), getUnifiedFont(12.5f, true), Colors::textMuted);

            juce::TextLayout footLayout;
            footLayout.createLayout(asFoot, textW);

            float footH = footLayout.getHeight();
            float footY = std::max(currentY + 10.0f, bounds.getHeight() - footH - 18.0f);
            footLayout.draw(g, juce::Rectangle<float>(leftPad, footY, textW, footH));
        }
    }

private:
    std::vector<InfoEntry> entries;
    juce::String footerText;
    juce::Colour topAccentColor { Colors::accentYellow };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InfoCardComponent)
};

} // namespace DrumFixUI
