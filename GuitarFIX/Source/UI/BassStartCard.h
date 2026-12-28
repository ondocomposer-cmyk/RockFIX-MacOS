#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "../Common/InterPluginLearnHub.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

// ==============================================================================
// VectorBalanceButton: Sleek Vector Button for Input Level Calibration
// ==============================================================================
class VectorBalanceButton : public juce::Button
{
public:
    VectorBalanceButton() : juce::Button("InputBalanceVectorBtn")
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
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

    void setAnimationTime(float t)
    {
        animTime = t;
        if (isActivePulse)
            repaint();
    }

    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(1.5f);
        const float corner = 6.0f;

        juce::Colour bgTop = juce::Colour(0xff16202c);
        juce::Colour bgBot = juce::Colour(0xff0d141d);
        juce::Colour borderCol = Colors::neonCyan;
        float borderWidth = 1.3f;

        if (isActivePulse)
        {
            float pulse = 0.5f + 0.5f * std::sin(animTime * 6.0f);
            borderCol = statusCol.withAlpha(0.40f + 0.60f * pulse);
            bgTop = bgTop.interpolatedWith(statusCol.withAlpha(0.28f), pulse * 0.45f);
            borderWidth = 1.8f;

            // Outer pulse glow
            g.setColour(borderCol.withAlpha(0.25f * pulse));
            g.drawRoundedRectangle(bounds.expanded(2.0f), corner + 1.0f, 1.5f);
        }
        else if (shouldDrawButtonAsHighlighted)
        {
            borderCol = Colors::accentCyan;
            bgTop = juce::Colour(0xff1e2d3d);
            bgBot = juce::Colour(0xff121d28);
            borderWidth = 1.6f;

            g.setColour(borderCol.withAlpha(0.20f));
            g.drawRoundedRectangle(bounds.expanded(1.5f), corner + 1.0f, 1.0f);
        }

        if (shouldDrawButtonAsDown)
        {
            bgTop = juce::Colour(0xff090f15);
            bgBot = juce::Colour(0xff121b25);
        }

        // Background Gradient
        juce::ColourGradient grad(bgTop, bounds.getCentreX(), bounds.getY(),
                                  bgBot, bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, corner);

        // Border Outline
        g.setColour(borderCol);
        g.drawRoundedRectangle(bounds, corner, borderWidth);

        // Label
        juce::String textToDraw = statusText.isNotEmpty() ? statusText : "INPUT BALANCE";
        juce::Colour textCol = isActivePulse ? statusCol : (shouldDrawButtonAsHighlighted ? Colors::accentCyan : Colors::mintWhite);

        g.setFont(getUnifiedFont(13.5f, true));
        g.setColour(textCol);
        g.drawFittedText(textToDraw, bounds.toNearestInt(), juce::Justification::centred, 1);
    }

private:
    juce::String statusText;
    juce::Colour statusCol { Colors::neonCyan };
    bool isActivePulse = false;
    float animTime = 0.0f;
};

// ==============================================================================
// BassStartCard: Calibration Guide & Vector Button on START Tab
// ==============================================================================
class BassStartCard : public juce::Component
{
public:
    std::function<void()> onTrigger;

    BassStartCard()
    {
        button.onClick = [this]() {
            if (onTrigger)
                onTrigger();
        };
        addAndMakeVisible(button);
    }

    ~BassStartCard() override
    {
        button.onClick = nullptr;
    }

    void setLanguage(int lang)
    {
        currentLanguage = lang;
        repaint();
    }

    void updateLearnState(float animTime, float currentTrimDb)
    {
        button.setAnimationTime(animTime);

        auto& hub = AsanovSound::InterPluginLearnHub::getInstance();
        auto learnState = hub.getState();
        float learnSec = hub.getSecondsRemaining();
        const bool isEn = (currentLanguage == 1);

        if (learnState == AsanovSound::LearnState::Listening)
        {
            int s = juce::jlimit(1, 5, (int)std::ceil(learnSec));
            juce::String txt = isEn ? ("CALIBRATING: " + juce::String(s) + "s...")
                                    : (GUITARFIX_STR("КАЛИБРОВКА: ") + juce::String(s) + "с...");
            button.setStatus(txt, Colors::accentAmber, true);
        }
        else if (learnState == AsanovSound::LearnState::WaitingForPlayback)
        {
            button.setStatus(isEn ? "PLAY AUDIO IN DAW..." : GUITARFIX_STR("ПУСК DAW..."),
                             Colors::neonCyan, true);
        }
        else if (learnState == AsanovSound::LearnState::Calibrated)
        {
            juce::String trimStr = (currentTrimDb >= 0.0f ? "+" : "") + juce::String(currentTrimDb, 1) + " dB";
            juce::String txt = (isEn ? "CALIBRATED! (" : GUITARFIX_STR("ГОТОВО! (")) + trimStr + ")";
            button.setStatus(txt, Colors::accentGreen, false);
        }
        else
        {
            if (std::abs(currentTrimDb) > 0.05f)
            {
                juce::String trimStr = (currentTrimDb >= 0.0f ? "+" : "") + juce::String(currentTrimDb, 1) + " dB";
                button.setStatus("INPUT BALANCE (" + trimStr + ")", Colors::neonCyan, false);
            }
            else
            {
                button.setStatus("INPUT BALANCE", Colors::mintWhite, false);
            }
        }
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        const int btnW = 260;
        const int btnH = 42;
        const int btnX = (bounds.getWidth() - btnW) / 2;
        const int btnY = 46;
        button.setBounds(btnX, btnY, btnW, btnH);
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        const bool isEn = (currentLanguage == 1);

        // Dark Slate Card Gradient
        juce::ColourGradient cardGrad(juce::Colour(0xff181d25), bounds.getCentreX(), bounds.getY(),
                                      juce::Colour(0xff12161c), bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(cardGrad);
        g.fillRoundedRectangle(bounds, 10.0f);

        // Subtle Outer Border
        g.setColour(Colors::cardBorder);
        g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.0f);

        // Top Glowing Cyan Accent Line
        float topW = bounds.getWidth() * 0.45f;
        float topX = bounds.getX() + (bounds.getWidth() - topW) * 0.5f;
        auto topAccent = juce::Rectangle<float>(topX, bounds.getY(), topW, 3.5f);
        g.setColour(Colors::neonCyan.withAlpha(0.40f));
        g.fillRoundedRectangle(topAccent.expanded(1.0f, 1.0f), 2.0f);
        g.setColour(Colors::neonCyan);
        g.fillRoundedRectangle(topAccent, 1.75f);

        // Card Header Title
        g.setFont(getUnifiedFont(14.0f, true));
        g.setColour(Colors::mintWhite);
        juce::String headerText = isEn ? "STEP 1. LEVEL CALIBRATION (INPUT BALANCE)"
                                       : GUITARFIX_STR("ШАГ 1. КАЛИБРОВКА ВХОДА (INPUT BALANCE)");
        g.drawFittedText(headerText,
                         (int)bounds.getX() + 10, (int)bounds.getY() + 14,
                         (int)bounds.getWidth() - 20, 24,
                         juce::Justification::centred, 1, 0.7f);

        // Horizontal Divider Line below button
        float divY = 104.0f;
        g.setColour(juce::Colour(0xff222b38));
        g.drawLine(bounds.getX() + 16.0f, divY, bounds.getRight() - 16.0f, divY, 1.0f);

        // Step by Step Instructions (Numbered 1 to 5)
        const float padX = 20.0f;
        const float textW = bounds.getWidth() - padX * 2.0f;
        float stepY = divY + 12.0f;

        struct StepItem
        {
            juce::String num;
            juce::String textRu;
            juce::String textEn;
            juce::Colour numColor;
        };

        const StepItem steps[] = {
            { "1.", GUITARFIX_STR("Добавьте плагин GuitarFIX на дорожку бас-гитары."),
                    "Insert GuitarFIX on the bass guitar track.", Colors::neonCyan },
            { "2.", GUITARFIX_STR("Убедитесь, что выбран инструмент БАС-ГИТАРА."),
                    "Ensure BASS GUITAR instrument is selected.", Colors::neonCyan },
            { "3.", GUITARFIX_STR("Переместите курсор за 1 сек до самого громкого места (припев)."),
                    "Place playhead 1s before loudest section (e.g. chorus).", Colors::accentAmber },
            { "4.", GUITARFIX_STR("Нажмите INPUT BALANCE и включите трек на 5 секунд."),
                    "Click INPUT BALANCE and run playback for 5 seconds.", Colors::accentGreen },
            { "5.", GUITARFIX_STR("После калибровки настройте нужный звук бас-гитары по вашему вкусу."),
                    "After calibration, dial in your desired bass tone to your taste.", Colors::accentOrange }
        };

        for (const auto& step : steps)
        {
            juce::AttributedString as;
            as.setWordWrap(juce::AttributedString::WordWrap::byWord);
            as.setJustification(juce::Justification::topLeft);
            as.setLineSpacing(2.0f);

            as.append(step.num + " ", getUnifiedFont(13.0f, true), step.numColor);
            as.append(isEn ? step.textEn : step.textRu, getUnifiedFont(12.5f, false), Colors::mintWhite);

            juce::TextLayout layout;
            layout.createLayout(as, textW);
            layout.draw(g, juce::Rectangle<float>(padX, stepY, textW, layout.getHeight()));

            stepY += layout.getHeight() + 12.0f;
        }

        // Footer Note Box at Bottom
        float footerBoxH = 42.0f;
        float footerY = bounds.getBottom() - footerBoxH - 12.0f;
        auto footerRect = juce::Rectangle<float>(padX, footerY, textW, footerBoxH);

        g.setColour(juce::Colour(0xff141820));
        g.fillRoundedRectangle(footerRect, 6.0f);
        g.setColour(juce::Colour(0xff263140));
        g.drawRoundedRectangle(footerRect, 6.0f, 1.0f);

        juce::String footerText = isEn
            ? "THE PLUGIN AUTOMATICALLY CALIBRATES BASS INPUT LEVEL FOR OPTIMAL PROCESSING."
            : GUITARFIX_STR("ПЛАГИН АВТОМАТИЧЕСКИ ВЫСТАВИТ ИДЕАЛЬНЫЙ ВХОД БАСА ДЛЯ ЦЕПИ ОБРАБОТКИ.");

        g.setFont(getUnifiedFont(11.0f, true));
        g.setColour(Colors::textMuted);
        g.drawFittedText(footerText,
                         (int)footerRect.getX() + 8, (int)footerRect.getY() + 4,
                         (int)footerRect.getWidth() - 16, (int)footerRect.getHeight() - 8,
                         juce::Justification::centred, 2, 0.75f);
    }

private:
    VectorBalanceButton button;
    int currentLanguage = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BassStartCard)
};

} // namespace GuitarFixUI
