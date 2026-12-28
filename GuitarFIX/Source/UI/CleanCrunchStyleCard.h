#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include "DesignSystem.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

// ==============================================================================
// CleanPanButton: Sleek Vector Radio Button for 55° Panning & Stereo Modes
// ==============================================================================
class CleanPanButton : public juce::Button
{
public:
    CleanPanButton(const juce::String& name, juce::Colour accentCol)
        : juce::Button(name), accent(accentCol)
    {
        setClickingTogglesState(true);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void setAccentColour(juce::Colour newCol)
    {
        accent = newCol;
        repaint();
    }

    void setDisplayText(const juce::String& title, const juce::String& sub)
    {
        mainText = title;
        subText = sub;
        repaint();
    }

    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        (void)shouldDrawButtonAsDown;
        auto bounds = getLocalBounds().toFloat().reduced(1.5f);
        const bool isToggled = getToggleState();
        const float corner = 7.0f;

        if (isToggled)
        {
            juce::ColourGradient grad(accent.withAlpha(0.24f), bounds.getX(), bounds.getY(),
                                      juce::Colour(0xff0e131b), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(bounds, corner);

            // Glowing Accent Border
            g.setColour(accent);
            g.drawRoundedRectangle(bounds, corner, 1.5f);

            g.setColour(accent.withAlpha(0.25f));
            g.drawRoundedRectangle(bounds.expanded(1.2f), corner + 1.2f, 1.0f);

            // Bottom neon indicator line
            g.setColour(accent);
            g.fillRoundedRectangle(bounds.getX() + 14.0f, bounds.getBottom() - 2.8f, bounds.getWidth() - 28.0f, 2.0f, 1.0f);
        }
        else
        {
            juce::Colour bg = shouldDrawButtonAsHighlighted ? juce::Colour(0xff18202c) : juce::Colour(0xff101319);
            g.setColour(bg);
            g.fillRoundedRectangle(bounds, corner);

            g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0xff364459) : juce::Colour(0xff202735));
            g.drawRoundedRectangle(bounds, corner, 1.0f);
        }

        // Left Status LED Dot
        const float dotSize = 8.0f;
        const float dotX = bounds.getX() + 12.0f;
        const float dotY = bounds.getCentreY() - dotSize * 0.5f;

        g.setColour(isToggled ? accent : juce::Colour(0xff2f3a4d));
        g.fillEllipse(dotX, dotY, dotSize, dotSize);

        if (isToggled)
        {
            g.setColour(accent.withAlpha(0.45f));
            g.drawEllipse(dotX - 2.0f, dotY - 2.0f, dotSize + 4.0f, dotSize + 4.0f, 1.2f);
        }

        // Text labels (cleanly centered without subText)
        auto textRect = bounds.withTrimmedLeft(28.0f).withTrimmedRight(10.0f);
        if (subText.isNotEmpty())
        {
            auto topRect = textRect.removeFromTop(textRect.getHeight() * 0.54f);
            g.setFont(getUnifiedFont(13.0f, isToggled));
            g.setColour(isToggled ? Colors::mintWhite : Colors::mintWhite.withAlpha(0.75f));
            g.drawFittedText(mainText, topRect.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);

            g.setFont(getUnifiedFont(10.0f, false));
            g.setColour(isToggled ? accent.withAlpha(0.90f) : Colors::textMuted);
            g.drawFittedText(subText, textRect.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        }
        else
        {
            g.setFont(getUnifiedFont(13.0f, isToggled));
            g.setColour(isToggled ? Colors::mintWhite : Colors::mintWhite.withAlpha(0.85f));
            g.drawFittedText(mainText, textRect.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        }
    }

private:
    juce::Colour accent;
    juce::String mainText;
    juce::String subText;
};

// ==============================================================================
// CleanStepButton: Vector Arrow Button (< and >)
// ==============================================================================
class CleanStepButton : public juce::Button
{
public:
    CleanStepButton(const juce::String& name, bool isNext)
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
// CleanCrunchTrackModeCard: 3 Track Mode Selection Buttons (No Subtitles)
// ==============================================================================
class CleanCrunchTrackModeCard : public juce::Component
{
public:
    std::function<void(int modeIndex)> onTrackModeChanged;

    CleanCrunchTrackModeCard()
        : btnLeft("btn_clean_left", Colors::neonCyan),
          btnRight("btn_clean_right", Colors::accentAmber),
          btnSingleTrack("btn_clean_single", Colors::accentGreen)
    {
        btnLeft.setRadioGroupId(3003);
        btnRight.setRadioGroupId(3003);
        btnSingleTrack.setRadioGroupId(3003);

        btnLeft.onClick = [this] {
            if (btnLeft.getToggleState() && onTrackModeChanged)
                onTrackModeChanged(0);
        };
        btnRight.onClick = [this] {
            if (btnRight.getToggleState() && onTrackModeChanged)
                onTrackModeChanged(1);
        };
        btnSingleTrack.onClick = [this] {
            if (btnSingleTrack.getToggleState() && onTrackModeChanged)
                onTrackModeChanged(2);
        };

        addAndMakeVisible(btnLeft);
        addAndMakeVisible(btnRight);
        addAndMakeVisible(btnSingleTrack);

        setTrackMode(2, false);
        updateTexts();
    }

    ~CleanCrunchTrackModeCard() override = default;

    void setTrackMode(int modeIndex, bool sendNotification = false)
    {
        currentMode = std::clamp(modeIndex, 0, 2);
        if (currentMode == 0)
            btnLeft.setToggleState(true, sendNotification ? juce::sendNotification : juce::dontSendNotification);
        else if (currentMode == 1)
            btnRight.setToggleState(true, sendNotification ? juce::sendNotification : juce::dontSendNotification);
        else if (currentMode == 2)
            btnSingleTrack.setToggleState(true, sendNotification ? juce::sendNotification : juce::dontSendNotification);

        repaint();
    }

    int getTrackMode() const noexcept { return currentMode; }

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
        g.setColour(juce::Colour(0xff222a3a));
        g.drawRoundedRectangle(bounds, corner, 1.0f);

        // Top Accent Stripe (Neon Cyan)
        g.setColour(Colors::neonCyan);
        g.fillRect(bounds.getX() + 20.0f, bounds.getY() + 1.0f, bounds.getWidth() - 40.0f, 2.5f);

        // Card Header Title (ВЫБОР ТИПА АУДИОТРЕКА / AUDIO TRACK TYPE)
        g.setColour(Colors::neonCyan);
        g.setFont(getUnifiedFont(14.0f, true));
        juce::String headerText = isEn ? "AUDIO TRACK TYPE" : GUITARFIX_STR("ВЫБОР ТИПА АУДИОТРЕКА");
        g.drawText(headerText, (int)bounds.getX(), (int)bounds.getY() + 10, (int)bounds.getWidth(), 20, juce::Justification::centred);
    }

    void resized() override
    {
        auto bounds = getLocalBounds().reduced(16, 12);
        bounds.removeFromTop(38); // Header space

        // 3 Track Mode Buttons
        const int buttonHeight = 52;
        const int gap = 12;

        btnLeft.setBounds(bounds.removeFromTop(buttonHeight));
        bounds.removeFromTop(gap);
        btnRight.setBounds(bounds.removeFromTop(buttonHeight));
        bounds.removeFromTop(gap);
        btnSingleTrack.setBounds(bounds.removeFromTop(buttonHeight));
    }

private:
    void updateTexts()
    {
        const bool isEn = (currentLang == 1);

        // In buttons: remove subtitle descriptions under titles
        btnLeft.setDisplayText(
            isEn ? "Left Guitar (55% L)" : GUITARFIX_STR("Левая гитара (55% L)"),
            ""
        );

        btnRight.setDisplayText(
            isEn ? "Right Guitar (55% R)" : GUITARFIX_STR("Правая гитара (55% R)"),
            ""
        );

        btnSingleTrack.setDisplayText(
            isEn ? "Single Track (Auto-Doubler)" : GUITARFIX_STR("Одиночный трек (Авто-даблер)"),
            ""
        );
    }

    CleanPanButton btnLeft;
    CleanPanButton btnRight;
    CleanPanButton btnSingleTrack;

    int currentMode = 2; // 0 = Left, 1 = Right, 2 = SingleTrack (AutoDoubler)
    int currentLang = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CleanCrunchTrackModeCard)
};

// ==============================================================================
// CleanCrunchToneRigCard: Dedicated Tone Rig Card with Larger Font (13.5pt)
// ==============================================================================
class CleanCrunchToneRigCard : public juce::Component
{
public:
    std::function<void(int presetIndex)> onPresetChanged;
    std::function<void(bool enabled)> onAmpSimToggled;
    std::function<void(int modeIndex)> onSourceModeChanged;

    CleanCrunchToneRigCard()
        : btnPrev("btn_clean_prev", false),
          btnNext("btn_clean_next", true)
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

    ~CleanCrunchToneRigCard() override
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
        g.setColour(juce::Colour(0xff222a3a));
        g.drawRoundedRectangle(bounds, corner, 1.0f);

        // Top Accent Stripe (Neon Cyan)
        g.setColour(Colors::neonCyan);
        g.fillRect(bounds.getX() + 20.0f, bounds.getY() + 1.0f, bounds.getWidth() - 40.0f, 2.5f);

        // Card Header Title (ТЕМБР ЭЛЕКТРОГИТАРЫ (СЕТАП ПРЕАМПОВ И МИКРОФОНОВ))
        g.setColour(Colors::neonCyan);
        g.setFont(getUnifiedFont(14.0f, true));
        juce::String toneHeader = isEn ? "ELECTRIC GUITAR TONE (PREAMP & MIC RIG)"
                                       : GUITARFIX_STR("ТЕМБР ЭЛЕКТРОГИТАРЫ (СЕТАП ПРЕАМПОВ И МИКРОФОНОВ)");
        g.drawText(toneHeader, (int)bounds.getX(), (int)bounds.getY() + 8, (int)bounds.getWidth(), 20, juce::Justification::centred);

        // Rig Details Display Well
        const float wellY = (float)presetBox.getBottom() + 10.0f;
        const float wellH = std::max(70.0f, bounds.getBottom() - wellY - 12.0f);
        juce::Rectangle<float> rigWell(bounds.getX() + 16.0f, wellY, bounds.getWidth() - 32.0f, wellH);

        g.setColour(juce::Colour(0xff111620));
        g.fillRoundedRectangle(rigWell, 6.0f);
        g.setColour(juce::Colour(0xff222d3d));
        g.drawRoundedRectangle(rigWell, 6.0f, 1.0f);

        // Setup texts: Left Rig (Cyan) & Right Rig (Amber) with LARGER font (13.5pt Bold Segoe UI)
        auto textRect = rigWell.reduced(14.0f, 6.0f);
        auto topRow = textRect.removeFromTop(textRect.getHeight() * 0.50f);

        g.setFont(getUnifiedFont(13.0f, true));
        g.setColour((sourceModeBtn.getMode() != 2) ? Colors::neonCyan : Colors::neonCyan.withAlpha(0.35f));
        g.drawFittedText(currentRigL, topRow.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);

        g.setFont(getUnifiedFont(13.0f, true));
        g.setColour((sourceModeBtn.getMode() != 2) ? Colors::accentAmber : Colors::accentAmber.withAlpha(0.35f));
        g.drawFittedText(currentRigR, textRect.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    }

    void resized() override
    {
        auto bounds = getLocalBounds().reduced(16, 10);
        bounds.removeFromTop(26); // Header space

        auto simRow = bounds.removeFromTop(86);
        sourceModeBtn.setBounds(simRow);
        bounds.removeFromTop(8);

        // Tone Rig Selector Row: [ < ] [ ComboBox ] [ > ]
        auto selectorRow = bounds.removeFromTop(32);
        const int arrowW = 34;
        const int rowGap = 8;

        btnPrev.setBounds(selectorRow.removeFromLeft(arrowW));
        selectorRow.removeFromLeft(rowGap);
        btnNext.setBounds(selectorRow.removeFromRight(arrowW));
        selectorRow.removeFromRight(rowGap);
        presetBox.setBounds(selectorRow);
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

        presetBox.clear(juce::dontSendNotification);

        if (isEn)
        {
            presetBox.addItem("1. NASHVILLE TWANG (Fender Twin '65 / Deluxe)", 1);
            presetBox.addItem("2. TEXAS BLUES CRUNCH (Bassman + TS808)", 2);
            presetBox.addItem("3. BRITISH CHIME (Vox AC30 Top Boost)", 3);
            presetBox.addItem("4. FUNK COMPRESSED STRUM (Roland JC-120)", 4);
            presetBox.addItem("5. BOUTIQUE EDGE-BREAK (Matchless DC-30)", 5);
            presetBox.addItem("6. CALI JAZZ WARMTH (Polytone / Vibroverb)", 6);
        }
        else
        {
            presetBox.addItem(GUITARFIX_STR("1. НЭШВИЛЛ ТВЭНГ (Fender Twin '65 / Deluxe)"), 1);
            presetBox.addItem(GUITARFIX_STR("2. ТЕХАССКИЙ БЛЮЗ-КРАНЧ (Bassman + TS808)"), 2);
            presetBox.addItem(GUITARFIX_STR("3. БРИТАНСКИЙ ЗВОН (Vox AC30 Top Boost)"), 3);
            presetBox.addItem(GUITARFIX_STR("4. ФАНКОВЫЙ КОМПРЕССИРОВАННЫЙ ЧЕС (JC-120)"), 4);
            presetBox.addItem(GUITARFIX_STR("5. БУТИКОВЫЙ БРЕЙКАП (Matchless DC-30)"), 5);
            presetBox.addItem(GUITARFIX_STR("6. КАЛИФОРНИЙСКИЙ ТЕПЛЫЙ ДЖАЗ (Polytone)"), 6);
        }

        presetBox.setSelectedItemIndex(currentPreset, juce::dontSendNotification);
        updateRigDetails();
    }

    void updateRigDetails()
    {
        const std::array<juce::String, 6> rigL = {{
            "L (55% L): '65 Fender Twin (Bright On) | Shure SM57 (Cap Edge, Glass Chink)",
            "L (55% L): Fender Bassman / Super Reverb + TS808 | 4x10 Jensen + MD421",
            "L (55% L): Vox AC30 Top Boost (EL84) | Celestion Alnico Blue 2x12 + SM57",
            "L (55% L): Roland JC-120 + Dyna-Comp | 2x12 Silver Cone + Neumann KM184",
            "L (55% L): Matchless DC-30 / Dumble ODS | Custom 12\" + Shure KSM32",
            "L (55% L): Polytone Mini-Brute / Vibroverb | 1x15 Speaker + EV RE20"
        }};

        const std::array<juce::String, 6> rigR = {{
            "R (55% R): Fender Deluxe Reverb | Royer R-121 Ribbon (Cone, Wood Body)",
            "R (55% R): 4x10 Jensen P10R | Beyerdynamic M160 Ribbon (45° Off-Axis)",
            "R (55% R): Celestion G12M Greenback | AKG C414 Condenser (Air Chime)",
            "R (55% R): Avalon U5 Studio Tube DI | Crystal Air Shelf (+3.5 dB @ 11 kHz)",
            "R (55% R): Custom 12\" Speaker | Royer R-121 Ribbon (Warm Low 150 Hz)",
            "R (55% R): 1x15 Speaker | Neumann U87 Condenser (Silky Top 9 kHz LPF)"
        }};

        if (currentPreset >= 0 && currentPreset < 6)
        {
            currentRigL = rigL[(size_t)currentPreset];
            currentRigR = rigR[(size_t)currentPreset];
        }
        repaint();
    }

    UnifiedComboBoxLookAndFeel comboLaf;
    SourceModeSegmentedButton sourceModeBtn;
    juce::ComboBox presetBox;
    CleanStepButton btnPrev;
    CleanStepButton btnNext;

    juce::String currentRigL;
    juce::String currentRigR;

    int currentPreset = 0;
    int currentLang = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CleanCrunchToneRigCard)
};

// Compatibility alias
using CleanCrunchStyleCard = CleanCrunchTrackModeCard;

} // namespace GuitarFixUI
