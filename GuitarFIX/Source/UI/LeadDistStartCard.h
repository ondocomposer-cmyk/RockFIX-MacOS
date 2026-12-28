#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "../Common/Localization.h"
#include <array>
#include <functional>

namespace GuitarFixUI
{

// ==============================================================================
// LeadDistRoleButton: Sleek Vector Radio Button for Solo Vocal Role & Panning
// ==============================================================================
class LeadDistRoleButton : public juce::Button
{
public:
    LeadDistRoleButton(const juce::String& name, juce::Colour accent)
        : juce::Button(name), accentColour(accent)
    {
        setClickingTogglesState(true);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void setTexts(const juce::String& main, const juce::String& sub)
    {
        mainText = main;
        subText = sub;
        repaint();
    }

    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        (void)shouldDrawButtonAsDown;
        auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        const float corner = 7.0f;
        const bool active = getToggleState();

        // Background
        juce::Colour bg = active ? juce::Colour(0xff18242a)
                                 : (shouldDrawButtonAsHighlighted ? juce::Colour(0xff1c222c) : juce::Colour(0xff141820));
        g.setColour(bg);
        g.fillRoundedRectangle(bounds, corner);

        // Border & Glow
        if (active)
        {
            g.setColour(accentColour.withAlpha(0.9f));
            g.drawRoundedRectangle(bounds, corner, 1.6f);

            // Subtle bottom glow line
            g.setColour(accentColour);
            g.fillRoundedRectangle(bounds.getX() + 6.0f, bounds.getBottom() - 3.0f, bounds.getWidth() - 12.0f, 2.0f, 1.0f);
        }
        else
        {
            g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0xff3b4a5d) : juce::Colour(0xff222a36));
            g.drawRoundedRectangle(bounds, corner, 1.0f);
        }

        // Radio indicator circle
        const float radioX = bounds.getX() + 14.0f;
        const float radioY = bounds.getCentreY();
        const float radioR = 5.5f;

        g.setColour(active ? accentColour : juce::Colour(0xff364454));
        g.drawEllipse(radioX - radioR, radioY - radioR, radioR * 2.0f, radioR * 2.0f, 1.5f);

        if (active)
        {
            g.setColour(accentColour);
            g.fillEllipse(radioX - radioR * 0.5f, radioY - radioR * 0.5f, radioR, radioR);
        }

        // Text area (trimmed left for radio circle and right for clean margin)
        auto textBounds = bounds.withTrimmedLeft(28.0f).withTrimmedRight(10.0f);
        if (subText.isNotEmpty())
        {
            auto topRow = textBounds.removeFromTop(textBounds.getHeight() * 0.54f);
            g.setFont(getUnifiedFont(12.0f, true));
            g.setColour(active ? Colors::mintWhite : Colors::mintWhite.withAlpha(0.85f));
            g.drawFittedText(mainText, topRow.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);

            g.setFont(getUnifiedFont(10.0f, false));
            g.setColour(active ? accentColour.withAlpha(0.90f) : Colors::textMuted);
            g.drawFittedText(subText, textBounds.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        }
        else
        {
            g.setFont(getUnifiedFont(12.0f, true));
            g.setColour(active ? Colors::mintWhite : Colors::mintWhite.withAlpha(0.85f));
            g.drawFittedText(mainText, textBounds.toNearestInt(), juce::Justification::centredLeft, 2, 0.75f);
        }
    }

private:
    juce::Colour accentColour;
    juce::String mainText;
    juce::String subText;
};

// ==============================================================================
// LeadDistStepButton: Vector Arrow Button (< and >)
// ==============================================================================
class LeadDistStepButton : public juce::Button
{
public:
    LeadDistStepButton(const juce::String& name, bool isNext)
        : juce::Button(name), forward(isNext)
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        (void)shouldDrawButtonAsDown;
        auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        const float corner = 5.0f;

        g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0xff222b3a) : juce::Colour(0xff141822));
        g.fillRoundedRectangle(bounds, corner);

        g.setColour(shouldDrawButtonAsHighlighted ? Colors::neonCyan : juce::Colour(0xff2b3748));
        g.drawRoundedRectangle(bounds, corner, 1.1f);

        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        juce::Path p;
        if (forward)
        {
            p.startNewSubPath(cx - 3.0f, cy - 5.0f);
            p.lineTo(cx + 3.0f, cy);
            p.lineTo(cx - 3.0f, cy + 5.0f);
        }
        else
        {
            p.startNewSubPath(cx + 3.0f, cy - 5.0f);
            p.lineTo(cx - 3.0f, cy);
            p.lineTo(cx + 3.0f, cy + 5.0f);
        }

        g.setColour(shouldDrawButtonAsHighlighted ? Colors::neonCyan : juce::Colour(0xff8c9ba5));
        g.strokePath(p, juce::PathStrokeType(1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    bool forward = true;
};

// ==============================================================================
// LeadDistVocalRoleCard: Vocal Intersect & Lead Duet Position Card (Stacked)
// ==============================================================================
class LeadDistVocalRoleCard : public juce::Component
{
public:
    std::function<void(int modeIndex)> onVocalModeChanged;

    LeadDistVocalRoleCard()
        : btnSoloOnly("btn_dist_solo_only", Colors::accentAmber),
          btnWideDuet("btn_dist_wide_duet", Colors::neonCyan)
    {
        btnSoloOnly.setRadioGroupId(5005);
        btnWideDuet.setRadioGroupId(5005);

        btnSoloOnly.onClick = [this] {
            if (btnSoloOnly.getToggleState() && onVocalModeChanged)
                onVocalModeChanged(0);
        };
        btnWideDuet.onClick = [this] {
            if (btnWideDuet.getToggleState() && onVocalModeChanged)
                onVocalModeChanged(1);
        };

        addAndMakeVisible(btnSoloOnly);
        addAndMakeVisible(btnWideDuet);

        setVocalMode(1, false); // Default: Wide Duet
        updateTexts();
    }

    ~LeadDistVocalRoleCard() override = default;

    void setVocalMode(int modeIndex, bool sendNotification = false)
    {
        currentMode = std::clamp(modeIndex, 0, 1);
        if (currentMode == 0)
            btnSoloOnly.setToggleState(true, sendNotification ? juce::sendNotification : juce::dontSendNotification);
        else
            btnWideDuet.setToggleState(true, sendNotification ? juce::sendNotification : juce::dontSendNotification);

        repaint();
    }

    int getVocalMode() const noexcept { return currentMode; }

    void setLanguage(int langIndex)
    {
        currentLang = langIndex;
        updateTexts();
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(0.5f);
        const float corner = 8.0f;
        const bool isEn = (currentLang == 1);

        // Card Background
        juce::ColourGradient grad(juce::Colour(0xff181d28), bounds.getX(), bounds.getY(),
                                  juce::Colour(0xff0f121a), bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, corner);

        // Border
        g.setColour(juce::Colour(0xff273341));
        g.drawRoundedRectangle(bounds, corner, 1.0f);

        // Top Accent Stripe (Neon Cyan)
        g.setColour(Colors::neonCyan);
        g.fillRect(bounds.getX() + 20.0f, bounds.getY() + 1.0f, bounds.getWidth() - 40.0f, 2.5f);

        // Card Header Title (ПОЗИЦИЯ СОЛО ГИТАРЫ ОТНОСИТЕЛЬНО ВОКАЛА)
        g.setColour(Colors::neonCyan);
        g.setFont(getUnifiedFont(13.5f, true));
        juce::String headerText = isEn ? "SOLO GUITAR POSITION RELATIVE TO VOCALS"
                                       : GUITARFIX_STR("ПОЗИЦИЯ СОЛО ГИТАРЫ ОТНОСИТЕЛЬНО ВОКАЛА");
        g.drawText(headerText, (int)bounds.getX(), (int)bounds.getY() + 10, (int)bounds.getWidth(), 20, juce::Justification::centred);
    }

    void resized() override
    {
        auto bounds = getLocalBounds().reduced(16, 12);
        bounds.removeFromTop(38); // Header space
        bounds.removeFromTop(10); // Spacing under header

        // Stacked vertically: button height 60, gap 12
        const int buttonHeight = 60;
        const int gap = 12;

        btnSoloOnly.setBounds(bounds.removeFromTop(buttonHeight));
        bounds.removeFromTop(gap);
        btnWideDuet.setBounds(bounds.removeFromTop(buttonHeight));
    }

private:
    void updateTexts()
    {
        const bool isEn = (currentLang == 1);

        btnSoloOnly.setTexts(
            isEn ? "SOLO CLEAR OF VOCALS (CENTER 0%)"
                 : GUITARFIX_STR("СОЛО НЕ ПЕРЕСЕКАЕТСЯ С ВОКАЛОМ (ЦЕНТР 0%)"),
            isEn ? "No vocal / Auto-ducks rhythm Mid -1.5 dB"
                 : GUITARFIX_STR("Без вокала / Прижимает ритм в Mid на -1.5 dB")
        );

        btnWideDuet.setTexts(
            isEn ? "VOCAL & SOLO DUET (DOUBLE SOLO 45% L/R)"
                 : GUITARFIX_STR("ДУЭТ ВОКАЛА И СОЛО (ДАБЛ СОЛО 45% L/R)"),
            isEn ? "Doubler 45% L/R / Clear center for vocal"
                 : GUITARFIX_STR("Даблер 45% L/R / Свободный центр для голоса")
        );
    }

    LeadDistRoleButton btnSoloOnly;
    LeadDistRoleButton btnWideDuet;

    int currentMode = 1;
    int currentLang = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadDistVocalRoleCard)
};

// ==============================================================================
// LeadDistToneRigCard: Dedicated High-Gain Rig Modeling Card (13.5pt)
// ==============================================================================
class LeadDistToneRigCard : public juce::Component
{
public:
    std::function<void(int presetIndex)> onPresetChanged;
    std::function<void(bool enabled)> onAmpSimToggled;
    std::function<void(int modeIndex)> onSourceModeChanged;

    LeadDistToneRigCard()
        : btnPrev("btn_dist_prev", false),
          btnNext("btn_dist_next", true)
    {
        presetBox.setLookAndFeel(&comboLaf);
        presetBox.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        presetBox.onChange = [this] {
            int selected = presetBox.getSelectedItemIndex();
            if (selected >= 0 && selected < 6)
            {
                currentPreset = selected;
                updateRigDetails();
                if (onPresetChanged)
                    onPresetChanged(selected);
            }
        };

        btnPrev.onClick = [this] {
            int nextIdx = (currentPreset - 1 + 6) % 6;
            setPreset(nextIdx, true);
        };

        btnNext.onClick = [this] {
            int nextIdx = (currentPreset + 1) % 6;
            setPreset(nextIdx, true);
        };

        sourceModeBtn.onModeChanged = [this](int mode) {
            setSourceMode(mode);
            if (onSourceModeChanged)
                onSourceModeChanged(mode);
            if (onAmpSimToggled)
                onAmpSimToggled(mode != 2);
        };

        addAndMakeVisible(sourceModeBtn);
        addAndMakeVisible(presetBox);
        addAndMakeVisible(btnPrev);
        addAndMakeVisible(btnNext);

        setPreset(0, false);
        updateTexts();
    }

    ~LeadDistToneRigCard() override
    {
        presetBox.setLookAndFeel(nullptr);
    }

    void setSourceMode(int mode)
    {
        sourceModeBtn.setMode(mode, false);
        const bool rigsActive = (mode != 2);
        presetBox.setEnabled(rigsActive);
        btnPrev.setEnabled(rigsActive);
        btnNext.setEnabled(rigsActive);
        repaint();
    }

    int getSourceMode() const noexcept { return sourceModeBtn.getMode(); }

    void setAmpSimEnabled(bool enabled)
    {
        setSourceMode(enabled ? 0 : 2);
    }

    bool isAmpSimEnabled() const noexcept { return sourceModeBtn.getMode() != 2; }

    void setPreset(int presetIndex, bool sendNotification = false)
    {
        currentPreset = std::clamp(presetIndex, 0, 5);
        if (presetBox.getSelectedItemIndex() != currentPreset)
            presetBox.setSelectedItemIndex(currentPreset, juce::dontSendNotification);

        updateRigDetails();

        if (sendNotification && onPresetChanged)
            onPresetChanged(currentPreset);

        repaint();
    }

    int getPreset() const noexcept { return currentPreset; }

    void setLanguage(int langIndex)
    {
        currentLang = langIndex;
        sourceModeBtn.setLanguage(langIndex);
        updateTexts();
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(0.5f);
        const float corner = 8.0f;
        const bool isEn = (currentLang == 1);

        // Card Background
        juce::ColourGradient grad(juce::Colour(0xff181d28), bounds.getX(), bounds.getY(),
                                  juce::Colour(0xff0f121a), bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, corner);

        // Border
        g.setColour(juce::Colour(0xff273341));
        g.drawRoundedRectangle(bounds, corner, 1.0f);

        // Top Accent Stripe (Amber / Orange)
        g.setColour(Colors::accentAmber);
        g.fillRect(bounds.getX() + 20.0f, bounds.getY() + 1.0f, bounds.getWidth() - 40.0f, 2.5f);

        // Card Header Title (ТЕМБР ЭЛЕКТРОГИТАРЫ (СЕТАП ПРЕАМПОВ И МИКРОФОНОВ))
        g.setColour(Colors::accentAmber);
        g.setFont(getUnifiedFont(13.5f, true));
        juce::String headerText = isEn ? "ELECTRIC GUITAR TONE (PREAMP & MIC RIG)"
                                       : GUITARFIX_STR("ТЕМБР ЭЛЕКТРОГИТАРЫ (СЕТАП ПРЕАМПОВ И МИКРОФОНОВ)");
        g.drawText(headerText, (int)bounds.getX(), (int)bounds.getY() + 8, (int)bounds.getWidth(), 20, juce::Justification::centred);

        // Rig Details Screen Well
        const float wellY = (float)presetBox.getBottom() + 10.0f;
        const float wellH = std::max(60.0f, bounds.getBottom() - wellY - 12.0f);
        juce::Rectangle<float> wellF(bounds.getX() + 16.0f, wellY, bounds.getWidth() - 32.0f, wellH);

        g.setColour(juce::Colour(0xff10141b));
        g.fillRoundedRectangle(wellF, 6.0f);
        g.setColour(juce::Colour(0xff222a36));
        g.drawRoundedRectangle(wellF.reduced(0.5f), 6.0f, 1.0f);

        auto contentArea = wellF.reduced(14.0f, 8.0f);

        // 1. Rig Title (13.0pt Bold Segoe UI, mintWhite)
        auto titleArea = contentArea.removeFromTop(22.0f);
        g.setFont(getUnifiedFont(13.0f, true));
        g.setColour((sourceModeBtn.getMode() != 2) ? Colors::mintWhite : Colors::mintWhite.withAlpha(0.35f));
        g.drawFittedText(currentRigTitle, titleArea.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);

        contentArea.removeFromTop(3.0f);

        // 2. Rig Subtitle (11.5pt Segoe UI, neonCyan)
        auto subArea = contentArea.removeFromTop(18.0f);
        g.setFont(getUnifiedFont(11.5f, false));
        g.setColour((sourceModeBtn.getMode() != 2) ? Colors::neonCyan : Colors::neonCyan.withAlpha(0.35f));
        g.drawFittedText(currentRigSubtitle, subArea.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);

        contentArea.removeFromTop(4.0f);

        // 3. Rig Note (11.0pt Segoe UI, textWhite)
        g.setFont(getUnifiedFont(11.0f, false));
        g.setColour((sourceModeBtn.getMode() != 2) ? Colors::mintWhite.withAlpha(0.90f) : Colors::mintWhite.withAlpha(0.30f));
        g.drawFittedText(currentRigNote, contentArea.toNearestInt(), juce::Justification::topLeft, 3, 0.7f);
    }

    void resized() override
    {
        auto bounds = getLocalBounds().reduced(16, 10);
        bounds.removeFromTop(26); // Header space

        auto simRow = bounds.removeFromTop(86);
        sourceModeBtn.setBounds(simRow);
        bounds.removeFromTop(8);

        // ComboBox + Prev/Next Buttons Row
        auto selectRow = bounds.removeFromTop(32);
        btnPrev.setBounds(selectRow.removeFromLeft(30));
        selectRow.removeFromLeft(6);
        btnNext.setBounds(selectRow.removeFromRight(30));
        selectRow.removeFromRight(6);
        presetBox.setBounds(selectRow);
    }

    void paintOverChildren(juce::Graphics& g) override
    {
        if (!(sourceModeBtn.getMode() != 2))
        {
            auto bounds = getLocalBounds().toFloat().reduced(16.0f, 10.0f);
            bounds.removeFromTop(26.0f + 86.0f + 8.0f); // Cover below toggle button

            g.setColour(juce::Colour(0xeb101318));
            g.fillRoundedRectangle(bounds, 8.0f);
            g.setColour(juce::Colour(0xff2d3746));
            g.drawRoundedRectangle(bounds, 8.0f, 1.2f);

            auto textRect = bounds.reduced(14.0f).toNearestInt();
            const bool isEn = (currentLang == 1);
            g.setFont(getUnifiedFont(12.5f, false));
            g.setColour(Colors::textWhite);
            juce::String msg = isEn ? "Amp & Cab simulation bypassed.\nStudio EQ, compression, saturation, space, and sidechain ducking remain active."
                                    : GUITARFIX_STR("Эмуляция усилителя и кабинета отключена.\nАктивны студийный EQ, компрессия, сатурация, пространство и сайдчейн-дакинг под микс.");
            g.drawFittedText(msg, textRect, juce::Justification::centred, 3, 0.85f);
        }
    }

private:
    void updateTexts()
    {
        const bool isEn = (currentLang == 1);

        int savedIdx = presetBox.getSelectedItemIndex();
        presetBox.clear(juce::dontSendNotification);

        if (isEn)
        {
            presetBox.addItemList({
                "1. MODERN LEAD (5150 III / V30 + SM57/R-121)",
                "2. LIQUID HIGH-GAIN (Mesa Mark V / Petrucci)",
                "3. VINTAGE PLEXI (Marshall 1959 / Greenback)",
                "4. HOT-ROD 80s (JCM800 + TS9 Boost)",
                "5. BOUTIQUE DRIVE (Dumble ODS / Klon)",
                "6. FUZZ SUSTAINER (Muff / Silvertone)"
            }, 1);
        }
        else
        {
            presetBox.addItemList({
                GUITARFIX_STR("1. МОДЕРН ЛИД (5150 III / V30 + SM57/R-121)"),
                GUITARFIX_STR("2. ТЕКУЧИЙ ХАЙ-ГЕЙН (Mesa Mark V / Petrucci)"),
                GUITARFIX_STR("3. ВИНТАЖНЫЙ ПЛЕКСИ (Marshall 1959 / Greenback)"),
                GUITARFIX_STR("4. ХОТ-РОД 80-Х (JCM800 + TS9 Boost)"),
                GUITARFIX_STR("5. БУТИК ДРАЙВ (Dumble ODS / Klon)"),
                GUITARFIX_STR("6. ФУЗЗ СУСТЕЙНЕР (Muff / Silvertone)")
            }, 1);
        }

        presetBox.setSelectedItemIndex(savedIdx >= 0 ? savedIdx : currentPreset, juce::dontSendNotification);
        updateRigDetails();
    }

    void updateRigDetails()
    {
        const bool isEn = (currentLang == 1);

        switch (currentPreset)
        {
            case 0:
                currentRigTitle = isEn ? "MODERN LEAD - EVH 5150 III & Celestion V30"
                                       : GUITARFIX_STR("МОДЕРН ЛИД - EVH 5150 III и Celestion V30");
                currentRigSubtitle = isEn ? "Singing Midrange Focus (SM57 / R-121 Blend) | -14 dB Unity Trim"
                                          : GUITARFIX_STR("Певучая сфокусированная середина (SM57 / R-121) | -14 dB Unity Trim");
                currentRigNote = isEn ? "Tight bass roll-off at 120 Hz with aggressive 2.8 kHz cut through any wall of rhythm guitars."
                                      : GUITARFIX_STR("Плотный срез низа на 120 Гц и пробивная середина 2.8 кГц для соло в тяжелом миксе.");
                break;

            case 1:
                currentRigTitle = isEn ? "LIQUID HIGH-GAIN - Mesa Boogie Mark V Lead"
                                       : GUITARFIX_STR("ТЕКУЧИЙ ХАЙ-ГЕЙН - Mesa Boogie Mark V Lead");
                currentRigSubtitle = isEn ? "Petrucci Style Warmth & Ultra-Sustain | -14 dB Unity Trim"
                                          : GUITARFIX_STR("Теплый певучий тон в стиле Петруччи | -14 dB Unity Trim");
                currentRigNote = isEn ? "Creamy smoothed top-end with rich harmonic overtone bloom for legato passages."
                                      : GUITARFIX_STR("Сглаженный шелковистый верх и богатый сустейн для быстрых легато-пассажей.");
                break;

            case 2:
                currentRigTitle = isEn ? "VINTAGE PLEXI - Marshall 1959 Super Lead"
                                       : GUITARFIX_STR("ВИНТАЖНЫЙ ПЛЕКСИ - Marshall 1959 Super Lead");
                currentRigSubtitle = isEn ? "Celestion Greenback 4x12 Dynamic Crunch Lead | -14 dB Unity Trim"
                                          : GUITARFIX_STR("Открытый динамичный кранч-лид Greenback 4x12 | -14 dB Unity Trim");
                currentRigNote = isEn ? "Woody organic midrange with touch-sensitive pick attack response."
                                      : GUITARFIX_STR("Древесная органичная середина, чутко реагирующая на силу удара медиатора.");
                break;

            case 3:
                currentRigTitle = isEn ? "HOT-ROD 80s - Modded JCM800 + Ibanez TS9"
                                       : GUITARFIX_STR("ХОТ-РОД 80-Х - Модифицированный JCM800 + TS9");
                currentRigSubtitle = isEn ? "Screaming Upper Mid Shredder | -14 dB Unity Trim"
                                          : GUITARFIX_STR("Визжащая верхняя середина для скоростных соло | -14 dB Unity Trim");
                currentRigNote = isEn ? "Pre-overdrive TS9 mid-hump at 1.8 kHz pushes lead riffs to the forefront."
                                      : GUITARFIX_STR("Поджатая середина 1.8 кГц от грелки TS9 выводит солирующую партию на передний план.");
                break;

            case 4:
                currentRigTitle = isEn ? "BOUTIQUE DRIVE - Dumble ODS & Klon Centaur"
                                       : GUITARFIX_STR("БУТИК ДРАЙВ - Dumble ODS и Klon Centaur");
                currentRigSubtitle = isEn ? "Rounded Tube Compression & Smooth Harmonics | -14 dB Unity Trim"
                                          : GUITARFIX_STR("Округлая ламповая компрессия и гармоники | -14 dB Unity Trim");
                currentRigNote = isEn ? "Velvety singing lead tone with transparent natural touch dynamics."
                                      : GUITARFIX_STR("Бархатный певучий тон с прозрачной ламповой компрессией без резкости.");
                break;

            case 5:
            default:
                currentRigTitle = isEn ? "FUZZ SUSTAINER - Big Muff & Silvertone Twin"
                                       : GUITARFIX_STR("ФУЗЗ СУСТЕЙНЕР - Big Muff и Silvertone Twin");
                currentRigSubtitle = isEn ? "Dense Wall of Singing Fuzz | -14 dB Unity Trim"
                                          : GUITARFIX_STR("Плотная стена поющего фузза | -14 dB Unity Trim");
                currentRigNote = isEn ? "Massive saturated sustain and singing feedback for epic soaring solos."
                                      : GUITARFIX_STR("Массивный бесконечный сустейн и певучий фидбек для эпических соло.");
                break;
        }

        repaint();
    }

    LeadDistStepButton btnPrev;
    LeadDistStepButton btnNext;
    SourceModeSegmentedButton sourceModeBtn;
    juce::ComboBox presetBox;
    UnifiedComboBoxLookAndFeel comboLaf;

    juce::String currentRigTitle;
    juce::String currentRigSubtitle;
    juce::String currentRigNote;

    int currentPreset = 0;
    int currentLang = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadDistToneRigCard)
};

// Compatibility aliases
using LeadDistStartCard = LeadDistVocalRoleCard;

} // namespace GuitarFixUI
