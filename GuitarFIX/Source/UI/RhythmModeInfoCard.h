#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

class RhythmModeInfoCard : public juce::Component
{
public:
    RhythmModeInfoCard() = default;

    void setMode(int modeIndex)
    {
        currentMode = modeIndex;
        repaint();
    }

    void setLanguage(int langIndex)
    {
        currentLang = langIndex;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(0.5f);
        const float corner = 8.0f;
        const bool isEn = (currentLang == 1);

        juce::Colour accent = Colors::neonCyan;
        if (currentMode == 1) accent = Colors::accentAmber;
        else if (currentMode == 2) accent = Colors::accentGreen;

        // Card Background
        juce::ColourGradient grad(juce::Colour(0xff181d28), bounds.getX(), bounds.getY(),
                                  juce::Colour(0xff0f121a), bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, corner);

        // Border with subtle mode accent tint
        g.setColour(juce::Colour(0xff222a3a));
        g.drawRoundedRectangle(bounds, corner, 1.0f);

        // Top Accent Stripe
        g.setColour(accent);
        g.fillRect(bounds.getX() + 20.0f, bounds.getY() + 1.0f, bounds.getWidth() - 40.0f, 2.5f);

        // Card Header Title
        g.setColour(accent);
        g.setFont(getUnifiedFont(16.0f, true));
        juce::String headerText = isEn ? "STEREO FIELD CONFIGURATION" : GUITARFIX_STR("КОНФИГУРАЦИЯ СТЕРЕОПОЛЯ");
        g.drawText(headerText, (int)bounds.getX(), (int)bounds.getY() + 12, (int)bounds.getWidth(), 22, juce::Justification::centred);

        // Subtitle Badge
        juce::String badgeText;
        if (currentMode == 0)
            badgeText = isEn ? "ACTIVE: DOUBLE-TRACK (LEFT CHANNEL)" : GUITARFIX_STR("АКТИВЕН РЕЖИМ: ДАБЛ-ТРЕК (ЛЕВЫЙ КАНАЛ)");
        else if (currentMode == 1)
            badgeText = isEn ? "ACTIVE: DOUBLE-TRACK (RIGHT CHANNEL)" : GUITARFIX_STR("АКТИВЕН РЕЖИМ: ДАБЛ-ТРЕК (ПРАВЫЙ КАНАЛ)");
        else
            badgeText = isEn ? "ACTIVE: MONO-SAFE PSEUDO-STEREO" : GUITARFIX_STR("АКТИВЕН РЕЖИМ: MONO-SAFE ПСЕВДОСТЕРЕО");

        g.setColour(accent.withAlpha(0.95f));
        g.setFont(getUnifiedFont(12.5f, true));
        g.drawText(badgeText, (int)bounds.getX(), (int)bounds.getY() + 34, (int)bounds.getWidth(), 18, juce::Justification::centred);

        // Divider
        g.setColour(juce::Colour(0xff263242));
        g.drawHorizontalLine((int)(bounds.getY() + 58.0f), bounds.getX() + 20.0f, bounds.getRight() - 20.0f);

        // Bullets container
        auto contentRect = bounds.reduced(22.0f, 14.0f);
        contentRect.removeFromTop(56.0f);

        struct Bullet
        {
            juce::String tag;
            juce::String text;
            juce::Colour tagCol;
        };

        std::vector<Bullet> bullets;

        if (currentMode == 0)
        {
            bullets = {
                { isEn ? "PAN 90% L" : GUITARFIX_STR("ПАНОРАМА 90% L"),
                  isEn ? "Constant Power Pan Law (-3 dB). Leaves 7.8% residual energy on right for natural binaural balance."
                       : GUITARFIX_STR("Constant Power Pan Law (-3 дБ). Оставляет 7.8% энергии справа для естественного бинаурального баланса."),
                  Colors::neonCyan },
                { isEn ? "5150 + TS808" : GUITARFIX_STR("5150 + TS808"),
                  isEn ? "Neural Peavey 5150 / Dual Rectifier tube lead channel with TS808 Screamer pre-boost (110 Hz HPF + 1.2 kHz push)."
                       : GUITARFIX_STR("Нейронный стек Peavey 5150 / Dual Rectifier с грелкой TS808 (срез 110 Гц + подъем 1.2 кГц)."),
                  Colors::accentAmber },
                { isEn ? "4x12 V30 + R-121" : GUITARFIX_STR("4x12 V30 + R-121"),
                  isEn ? "Royer R-121 Ribbon Cone, 45 deg Off-Axis (2-3 cm). Thick 150 Hz body, warm fundamental mass, silky top, zero fizz."
                       : GUITARFIX_STR("Royer R-121 на Cone, Off-Axis 45 град (2-3 см). Плотное тело (150 Гц), фундаментальная масса, шелковистый верх."),
                  Colors::accentCyan },
                { isEn ? "STUDIO PRO-TIP" : GUITARFIX_STR("СТУДИЙНЫЙ СОВЕТ"),
                  isEn ? "Record a second live take on an adjacent track and set it to 'Right Guitar' for the iconic R-121 + SM57 pairing."
                       : GUITARFIX_STR("Запишите второй тейк на соседний трек и выберите для него «Правая гитара» для связки Royer R-121 + SM57."),
                  Colors::accentGreen }
            };
        }
        else if (currentMode == 1)
        {
            bullets = {
                { isEn ? "PAN 90% R" : GUITARFIX_STR("ПАНОРАМА 90% R"),
                  isEn ? "Constant Power Pan Law (-3 dB). Leaves 7.8% residual energy on left for natural binaural balance."
                       : GUITARFIX_STR("Constant Power Pan Law (-3 дБ). Оставляет 7.8% энергии слева для естественного бинаурального баланса."),
                  Colors::accentAmber },
                { isEn ? "5150 + TS808" : GUITARFIX_STR("5150 + TS808"),
                  isEn ? "Neural Peavey 5150 / Dual Rectifier tube lead channel with TS808 Screamer pre-boost (110 Hz HPF + 1.2 kHz push)."
                       : GUITARFIX_STR("Нейронный стек Peavey 5150 / Dual Rectifier с грелкой TS808 (срез 110 Гц + подъем 1.2 кГц)."),
                  Colors::accentOrange },
                { isEn ? "4x12 V30 + SM57" : GUITARFIX_STR("4x12 V30 + SM57"),
                  isEn ? "Shure SM57 Cap Edge, On-Axis (0.5-1 cm). Aggressive 3.8 kHz upper-mid bite, punchy pick attack and riff scrape."
                       : GUITARFIX_STR("Shure SM57 на Cap Edge, On-Axis (0.5-1 см). Злая верхняя середина (3.8 кГц), отчетливая атака медиатора."),
                  Colors::accentGreen },
                { isEn ? "STUDIO PRO-TIP" : GUITARFIX_STR("СТУДИЙНЫЙ СОВЕТ"),
                  isEn ? "Pairing the dark, thick Royer ribbon on left with the biting SM57 on right creates a massive, wall-of-sound rock rhythm tone."
                       : GUITARFIX_STR("Сведение теплой плотной ленты Royer R-121 слева с ярким SM57 справа создает массивную фирменную стену рок-гитар."),
                  Colors::neonCyan }
            };
        }
        else
        {
            bullets = {
                { isEn ? "5150 DUAL-MIC" : GUITARFIX_STR("5150 DUAL-MIC"),
                  isEn ? "4x12 Celestion V30 dual-mic blend: Royer R-121 on Left, Shure SM57 on Right through 5150 neural tube stack."
                       : GUITARFIX_STR("4x12 V30 связка микрофонов: Royer R-121 слева, Shure SM57 справа через нейронный 5150 стек."),
                  Colors::accentGreen },
                { isEn ? "HAAS DELAY" : GUITARFIX_STR("МИКРОЗАДЕРЖКА"),
                  isEn ? "12.5 ms micro-delay between L (R-121) and R (SM57) channels for instant stereo width from a single mono track."
                       : GUITARFIX_STR("12.5 мс между L (R-121) и R (SM57) для мгновенного широкого объема из одной моно-дорожки."),
                  Colors::neonCyan },
                { isEn ? "ALL-PASS NETWORK" : GUITARFIX_STR("ФАЗОВЫЙ СЕТ"),
                  isEn ? "Cascaded 2nd-order All-Pass filters (750 Hz & 2.5 kHz) rotate phase across spectrum, eliminating hollow notches."
                       : GUITARFIX_STR("Каскад 2nd-order All-Pass фильтров (750 Гц / 2.5 кГц) разворачивает фазу и предотвращает гребенчатые вычитания."),
                  Colors::accentPurple },
                { isEn ? "LFO MICRO-DETUNE" : GUITARFIX_STR("LFO ДЕТОНАЦИЯ"),
                  isEn ? "Dynamic +/-6 cents modulation eliminates static comb filtering and mimics an authentic second performance."
                       : GUITARFIX_STR("Динамическая микродетонация +/-6 центов устраняет стоячую волну и имитирует второй живой дубль."),
                  Colors::accentAmber },
                { isEn ? "MONO-SAFE" : GUITARFIX_STR("100% МОНО-СОВМЕСТИМО"),
                  isEn ? "Complementary R-121 + SM57 spectrums sum flat in mono: guitars stay punchy, full and clear on phones & mono speakers."
                       : GUITARFIX_STR("Спектры R-121 и SM57 взаимно дополняются в моно: гитара звучит собранно и мощно на смартфонах и колонках."),
                  Colors::accentGreen }
            };
        }

        const float rowH = contentRect.getHeight() / (float)bullets.size();
        for (size_t i = 0; i < bullets.size(); ++i)
        {
            auto rowRect = contentRect.removeFromTop(rowH).reduced(0.0f, 2.0f);

            // Tag badge
            float tagW = isEn ? 120.0f : 140.0f;
            auto tagRect = rowRect.removeFromLeft(tagW).withTrimmedBottom(rowRect.getHeight() * 0.15f);

            g.setColour(bullets[i].tagCol.withAlpha(0.20f));
            g.fillRoundedRectangle(tagRect.toFloat(), 4.0f);
            g.setColour(bullets[i].tagCol.withAlpha(0.70f));
            g.drawRoundedRectangle(tagRect.toFloat(), 4.0f, 1.0f);

            g.setColour(bullets[i].tagCol);
            g.setFont(getUnifiedFont(11.0f, true));
            g.drawFittedText(bullets[i].tag, tagRect.toNearestInt(), juce::Justification::centred, 1);

            // Description text
            rowRect.removeFromLeft(10.0f);
            g.setColour(Colors::mintWhite);
            g.setFont(getUnifiedFont(11.5f, false));
            g.drawFittedText(bullets[i].text, rowRect.toNearestInt(), juce::Justification::centredLeft, 3, 0.85f);
        }
    }

private:
    int currentMode = 0;
    int currentLang = 0;
};

} // namespace GuitarFixUI
