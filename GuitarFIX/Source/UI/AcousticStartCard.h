#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include "DesignSystem.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

// ==============================================================================
// AcousticPanButton: Sleek Vector Radio Button for Guitar Panning & Stereo Modes
// ==============================================================================
class AcousticPanButton : public juce::Button
{
public:
    AcousticPanButton(const juce::String& name, juce::Colour accentCol)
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
            // Active Toggled State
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
            // Inactive State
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

        // Text labels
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
// AcousticStepButton: Vector Arrow Button (< and >)
// ==============================================================================
class AcousticStepButton : public juce::Button
{
public:
    AcousticStepButton(const juce::String& name, bool isNext)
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

        // Arrow vector path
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
// AcousticTrackModeCard: 3 Track Mode Selection Buttons (No Subtitles)
// ==============================================================================
class AcousticTrackModeCard : public juce::Component
{
public:
    std::function<void(int modeIndex)> onTrackModeChanged;

    AcousticTrackModeCard()
        : btnLeft("btn_left", Colors::neonCyan),
          btnRight("btn_right", Colors::accentAmber),
          btnSingleTrack("btn_single", Colors::accentGreen)
    {
        btnLeft.setRadioGroupId(2002);
        btnRight.setRadioGroupId(2002);
        btnSingleTrack.setRadioGroupId(2002);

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

    ~AcousticTrackModeCard() override = default;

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
            isEn ? "Left Guitar (75% L)" : GUITARFIX_STR("Левая гитара (75% L)"),
            ""
        );

        btnRight.setDisplayText(
            isEn ? "Right Guitar (75% R)" : GUITARFIX_STR("Правая гитара (75% R)"),
            ""
        );

        btnSingleTrack.setDisplayText(
            isEn ? "Single Track (Auto-Doubler)" : GUITARFIX_STR("Одиночный трек (Авто-даблер)"),
            ""
        );
    }

    AcousticPanButton btnLeft;
    AcousticPanButton btnRight;
    AcousticPanButton btnSingleTrack;

    int currentMode = 2; // 0 = Left, 1 = Right, 2 = SingleTrack (Auto-Doubler)
    int currentLang = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AcousticTrackModeCard)
};

// ==============================================================================
// AcousticToneRigCard: Dedicated Studio Acoustic Tone Rig Card with Larger Font
// ==============================================================================
class AcousticToneRigCard : public juce::Component
{
public:
    std::function<void(int presetIndex)> onPresetChanged;
    std::function<void(bool enabled)> onAmpSimToggled;

    AcousticToneRigCard()
        : btnPrev("btn_prev", false),
          btnNext("btn_next", true)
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

        ampSimBtn.onClick = [this] {
            bool nextState = !ampSimBtn.isSimEnabled();
            setAmpSimEnabled(nextState);
            if (onAmpSimToggled)
                onAmpSimToggled(nextState);
        };

        addAndMakeVisible(ampSimBtn);
        addAndMakeVisible(presetBox);
        addAndMakeVisible(btnPrev);
        addAndMakeVisible(btnNext);

        setPreset(0, false);
        updateTexts();
    }

    ~AcousticToneRigCard() override
    {
        presetBox.setLookAndFeel(nullptr);
    }

    void setAmpSimEnabled(bool enabled)
    {
        ampSimBtn.setSimEnabled(enabled);
        presetBox.setEnabled(enabled);
        btnPrev.setEnabled(enabled);
        btnNext.setEnabled(enabled);
        repaint();
    }

    bool isAmpSimEnabled() const noexcept { return ampSimBtn.isSimEnabled(); }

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
        ampSimBtn.setLanguage(langIndex);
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

        // Card Header Title (ТЕМБР АКУСТИКИ (СЕТАП ПРЕАМПА И МИКРОФОНОВ))
        g.setColour(Colors::neonCyan);
        g.setFont(getUnifiedFont(14.0f, true));
        juce::String toneHeader = isEn ? "ACOUSTIC TONE PRESET (PREAMP & MIC RIG)"
                                       : GUITARFIX_STR("ТЕМБР АКУСТИКИ (СЕТАП ПРЕАМПА И МИКРОФОНОВ)");
        g.drawText(toneHeader, (int)bounds.getX(), (int)bounds.getY() + 8, (int)bounds.getWidth(), 20, juce::Justification::centred);

        // Rig Details Display Box
        const float detailY = (float)presetBox.getBottom() + 10.0f;
        const float detailH = std::max(70.0f, bounds.getBottom() - detailY - 12.0f);
        auto detailRect = juce::Rectangle<float>(bounds.getX() + 16.0f, detailY, bounds.getWidth() - 32.0f, detailH);

        g.setColour(juce::Colour(0xff111620));
        g.fillRoundedRectangle(detailRect, 6.0f);

        g.setColour(juce::Colour(0xff222d3d));
        g.drawRoundedRectangle(detailRect, 6.0f, 1.0f);

        // Setup texts: Left Rig (Cyan) & Right Rig (Amber) with LARGER font (13.5pt Bold Segoe UI)
        auto textRect = detailRect.reduced(14.0f, 6.0f);
        auto topRow = textRect.removeFromTop(textRect.getHeight() * 0.50f);

        g.setFont(getUnifiedFont(13.0f, true));
        g.setColour(ampSimBtn.isSimEnabled() ? Colors::neonCyan : Colors::neonCyan.withAlpha(0.35f));
        g.drawFittedText(currentRigL, topRow.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);

        g.setFont(getUnifiedFont(13.0f, true));
        g.setColour(ampSimBtn.isSimEnabled() ? Colors::accentAmber : Colors::accentAmber.withAlpha(0.35f));
        g.drawFittedText(currentRigR, textRect.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
    }

    void resized() override
    {
        auto bounds = getLocalBounds().reduced(16, 10);
        bounds.removeFromTop(26); // Header space

        auto simRow = bounds.removeFromTop(28);
        ampSimBtn.setBounds(simRow);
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
        if (!ampSimBtn.isSimEnabled())
        {
            auto bounds = getLocalBounds().toFloat().reduced(16.0f, 10.0f);
            bounds.removeFromTop(26.0f + 28.0f + 6.0f); // Cover below toggle button

            g.setColour(juce::Colour(0xeb101318));
            g.fillRoundedRectangle(bounds, 8.0f);
            g.setColour(juce::Colour(0xff2d3746));
            g.drawRoundedRectangle(bounds, 8.0f, 1.2f);

            auto textRect = bounds.reduced(14.0f).toNearestInt();
            const bool isEn = (currentLang == 1);
            g.setFont(getUnifiedFont(12.5f, false));
            g.setColour(Colors::textWhite);
            juce::String msg = isEn ? "Amp & Mic simulation bypassed.\nStudio EQ, compression, saturation, space, and sidechain ducking remain active."
                                    : GUITARFIX_STR("Эмуляция датчиков и микрофонов отключена.\nАктивны студийный EQ, компрессия, сатурация, пространство и сайдчейн-дакинг под микс.");
            g.drawFittedText(msg, textRect, juce::Justification::centred, 3, 0.85f);
        }
    }

private:
    void updateTexts()
    {
        const bool isEn = (currentLang == 1);

        // Populate ComboBox items
        presetBox.clear(juce::dontSendNotification);

        if (isEn)
        {
            presetBox.addItem("1. STUDIO RECORDING (KM184 / R-121)", 1);
            presetBox.addItem("2. ROCK / POP WALL (SM57 / C451 B)", 2);
            presetBox.addItem("3. FINGERSTYLE / 3D (U87 Ai / Colette)", 3);
            presetBox.addItem("4. VINTAGE WOOD & AIR (C12 / M160 Ribbon)", 4);
            presetBox.addItem("5. MODERN PERCUSSIVE (DPA 4011 / MD441)", 5);
            presetBox.addItem("6. PIEZO + MIC HYBRID (Fishman / NT1-A)", 6);
        }
        else
        {
            presetBox.addItem(GUITARFIX_STR("1. СТУДИЙНАЯ ЗАПИСЬ (KM184 / R-121)"), 1);
            presetBox.addItem(GUITARFIX_STR("2. РОК / ПОП СТЕНА (SM57 / C451 B)"), 2);
            presetBox.addItem(GUITARFIX_STR("3. ФИНГЕРСТАЙЛ / 3D (U87 Ai / Colette)"), 3);
            presetBox.addItem(GUITARFIX_STR("4. ВИНТАЖ И ВОЗДУХ (C12 / M160 Ribbon)"), 4);
            presetBox.addItem(GUITARFIX_STR("5. ПЕРКУССИВ / ЧЕС (DPA 4011 / MD441)"), 5);
            presetBox.addItem(GUITARFIX_STR("6. ПЬЕЗО + МИКРОФОН (Fishman / NT1-A)"), 6);
        }

        presetBox.setSelectedItemIndex(currentPreset, juce::dontSendNotification);
        updateRigDetails();
    }

    void updateRigDetails()
    {
        const std::array<juce::String, 6> rigL = {{
            "L: AER Compact 60 + Neumann KM184 (12th Fret, 15 cm)",
            "L: Avalon VT-737sp + Shure SM57 (14th Fret On-Axis, +0.4dB)",
            "L: Grace Design Felix 2 + Neumann U87 Ai (12th Fret, 25 cm)",
            "L: Fender Acoustasonic Pro + AKG C12 (12th Fret, 20 cm)",
            "L: Acus One Forstrings 8 + DPA 4011 (14th Fret, 12 cm)",
            "L: L.R. Baggs Venue D.I. + Fishman Matrix Piezo (-1.1dB)"
        }};

        const std::array<juce::String, 6> rigR = {{
            "R: Fishman Loudbox + Royer R-121 (Bridge/Body, -0.6dB)",
            "R: SSL 4000 E Series + AKG C451 B (Air Strum, 20 cm)",
            "R: Schoeps V4 U + Schoeps Colette MK4 (Lower Bout, -0.3dB)",
            "R: Neve 1073 + Beyerdynamic M160 Ribbon (Bridge 45°, -0.8dB)",
            "R: Mesa Boogie Rosette 300 + Sennheiser MD441-U (Body Rim)",
            "R: Focusrite ISA One + Rode NT1-A (Air Room, 30 cm)"
        }};

        if (currentPreset >= 0 && currentPreset < 6)
        {
            currentRigL = rigL[(size_t)currentPreset];
            currentRigR = rigR[(size_t)currentPreset];
        }
        repaint();
    }

    UnifiedComboBoxLookAndFeel comboLaf;
    AmpSimToggleButton ampSimBtn;
    juce::ComboBox presetBox;
    AcousticStepButton btnPrev;
    AcousticStepButton btnNext;

    juce::String currentRigL;
    juce::String currentRigR;

    int currentPreset = 0;
    int currentLang = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AcousticToneRigCard)
};

// Compatibility alias
using AcousticStartCard = AcousticTrackModeCard;

} // namespace GuitarFixUI
