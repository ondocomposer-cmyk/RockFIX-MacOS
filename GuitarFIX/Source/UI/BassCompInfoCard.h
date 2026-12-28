#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "InputBalImageData.h"
#include "../Common/InterPluginLearnHub.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

// ==============================================================================
// BalanceActionButton: Round Metallic Button for Input Level Learning
// ==============================================================================
class BalanceActionButton : public juce::Button
{
public:
    BalanceActionButton() : juce::Button("InputBalanceBtn")
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        loadImage();
    }

    void loadImage()
    {
        if (inputBalButtonPngSize > 0)
        {
            img = juce::ImageFileFormat::loadFrom(inputBalButtonPngData, inputBalButtonPngSize);
        }

        if (!img.isValid())
        {
            juce::File f1("D:/impact/DrumFIX/image/input_bal.png");
            if (f1.existsAsFile())
                img = juce::ImageFileFormat::loadFrom(f1);
        }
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
        if (!img.isValid())
            loadImage();

        auto bounds = getLocalBounds().toFloat();
        const float textHeight = 22.0f;
        const float btnMaxH = bounds.getHeight() - textHeight - 2.0f;
        const float btnSize = std::floor(std::min(bounds.getWidth() - 8.0f, btnMaxH));

        auto imgRect = juce::Rectangle<float>((bounds.getWidth() - btnSize) * 0.5f,
                                              2.0f,
                                              btnSize, btnSize);

        // Pulsing glow when calibrating or waiting for playback
        if (isActivePulse)
        {
            float pulse = 0.5f + 0.5f * std::sin(animTime * 6.0f);
            g.setColour(statusCol.withAlpha(0.35f * pulse));
            g.fillEllipse(imgRect.expanded(4.0f));
            g.setColour(statusCol.withAlpha(0.85f * pulse));
            g.drawEllipse(imgRect.expanded(4.0f), 2.0f);
        }
        else if (shouldDrawButtonAsHighlighted)
        {
            g.setColour(Colors::neonCyan.withAlpha(0.20f));
            g.fillEllipse(imgRect.expanded(3.0f));
            g.setColour(Colors::neonCyan.withAlpha(0.65f));
            g.drawEllipse(imgRect.expanded(3.0f), 1.5f);
        }

        if (img.isValid())
        {
            float alpha = shouldDrawButtonAsDown ? 0.75f : (shouldDrawButtonAsHighlighted ? 1.0f : 0.95f);
            g.setOpacity(alpha);
            g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
            g.drawImage(img, imgRect, juce::RectanglePlacement::centred);
        }

        // Status text underneath button
        if (statusText.isNotEmpty())
        {
            auto txtRect = juce::Rectangle<float>(0.0f, bounds.getBottom() - textHeight, bounds.getWidth(), textHeight);
            g.setFont(getUnifiedFont(12.5f, true));
            g.setColour(statusCol);
            g.drawFittedText(statusText, txtRect.toNearestInt(), juce::Justification::centred, 1);
        }
    }

private:
    juce::Image img;
    juce::String statusText;
    juce::Colour statusCol { juce::Colours::white };
    bool isActivePulse = false;
    float animTime = 0.0f;
};

// ==============================================================================
// BassCompInfoCard: Step 1 Input Calibration Guide & Action Button
// ==============================================================================
class BassCompInfoCard : public juce::Component
{
public:
    std::function<void()> onTrigger;

    BassCompInfoCard()
    {
        button.onClick = [this]() {
            if (onTrigger)
                onTrigger();
        };
        addAndMakeVisible(button);
    }

    ~BassCompInfoCard() override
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
                juce::String txt = (isEn ? "INPUT TRIM: " : GUITARFIX_STR("ВХОДНОЙ ТРИМ: ")) + trimStr;
                button.setStatus(txt, Colors::neonCyan.withAlpha(0.85f), false);
            }
            else
            {
                button.setStatus(isEn ? "CLICK TO CALIBRATE" : GUITARFIX_STR("НАЖМИТЕ ДЛЯ КАЛИБРОВКИ"),
                                 Colors::textMuted, false);
            }
        }
    }

    void resized() override
    {
        auto bounds = getLocalBounds();
        const int btnW = 96;
        const int btnH = 104;
        const int btnX = (bounds.getWidth() - btnW) / 2;
        const int btnY = 38;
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
        juce::String headerText = isEn ? "STEP 1. LEVEL CALIBRATION FOR OPTIMAL PROCESSING:"
                                       : GUITARFIX_STR("ШАГ 1. КАЛИБРОВКА ДЛЯ ЛУЧШЕЙ ОБРАБОТКИ:");
        g.drawFittedText(headerText,
                         (int)bounds.getX() + 10, (int)bounds.getY() + 12,
                         (int)bounds.getWidth() - 20, 24,
                         juce::Justification::centred, 1, 0.7f);

        // Horizontal Divider Line below button
        float divY = 148.0f;
        g.setColour(juce::Colour(0xff222b38));
        g.drawLine(bounds.getX() + 16.0f, divY, bounds.getRight() - 16.0f, divY, 1.0f);

        // Step by Step Instructions (Numbered 1 to 5)
        const float padX = 18.0f;
        const float textW = bounds.getWidth() - padX * 2.0f;
        float stepY = divY + 8.0f;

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
            as.setLineSpacing(1.5f);

            as.append(step.num + " ", getUnifiedFont(12.5f, true), step.numColor);
            as.append(isEn ? step.textEn : step.textRu, getUnifiedFont(12.0f, false), Colors::mintWhite);

            juce::TextLayout layout;
            layout.createLayout(as, textW);
            layout.draw(g, juce::Rectangle<float>(padX, stepY, textW, layout.getHeight()));

            stepY += layout.getHeight() + 6.0f;
        }

        // Footer Note Box at Bottom
        float footerBoxH = 40.0f;
        float footerY = bounds.getBottom() - footerBoxH - 10.0f;
        auto footerRect = juce::Rectangle<float>(padX, footerY, textW, footerBoxH);

        g.setColour(juce::Colour(0xff141820));
        g.fillRoundedRectangle(footerRect, 6.0f);
        g.setColour(juce::Colour(0xff263140));
        g.drawRoundedRectangle(footerRect, 6.0f, 1.0f);

        juce::String footerText = isEn
            ? "THE PLUGIN AUTOMATICALLY CALIBRATES BASS INPUT LEVEL FOR OPTIMAL PROCESSING."
            : GUITARFIX_STR("ПЛАГИН АВТОМАТИЧЕСКИ ВЫСТАВИТ ИДЕАЛЬНЫЙ ВХОД БАСА ДЛЯ ЦЕПИ ОБРАБОТКИ.");

        g.setFont(getUnifiedFont(10.5f, true));
        g.setColour(Colors::textMuted);
        g.drawFittedText(footerText,
                         (int)footerRect.getX() + 8, (int)footerRect.getY() + 4,
                         (int)footerRect.getWidth() - 16, (int)footerRect.getHeight() - 8,
                         juce::Justification::centred, 2, 0.75f);
    }

private:
    BalanceActionButton button;
    int currentLanguage = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BassCompInfoCard)
};

} // namespace GuitarFixUI
