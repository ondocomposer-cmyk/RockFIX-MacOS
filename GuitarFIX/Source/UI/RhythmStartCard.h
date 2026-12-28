#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include "DesignSystem.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

// ==============================================================================
// RhythmPanButton: Sleek Vector Radio Button for Guitar Panning & Stereo Modes
// ==============================================================================
class RhythmPanButton : public juce::Button
{
public:
    RhythmPanButton(const juce::String& name, juce::Colour accentCol)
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
        const float corner = 8.0f;

        if (isToggled)
        {
            // Active Toggled State
            juce::ColourGradient grad(accent.withAlpha(0.24f), bounds.getX(), bounds.getY(),
                                      juce::Colour(0xff0e131b), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(bounds, corner);

            // Glowing Accent Border
            g.setColour(accent);
            g.drawRoundedRectangle(bounds, corner, 1.6f);

            g.setColour(accent.withAlpha(0.25f));
            g.drawRoundedRectangle(bounds.expanded(1.5f), corner + 1.5f, 1.2f);

            // Bottom neon indicator line
            g.setColour(accent);
            g.fillRoundedRectangle(bounds.getX() + 14.0f, bounds.getBottom() - 3.2f, bounds.getWidth() - 28.0f, 2.4f, 1.0f);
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
        const float dotSize = 9.0f;
        const float dotX = bounds.getX() + 14.0f;
        const float dotY = bounds.getCentreY() - dotSize * 0.5f;

        g.setColour(isToggled ? accent : juce::Colour(0xff2f3a4d));
        g.fillEllipse(dotX, dotY, dotSize, dotSize);

        if (isToggled)
        {
            g.setColour(accent.withAlpha(0.45f));
            g.drawEllipse(dotX - 2.5f, dotY - 2.5f, dotSize + 5.0f, dotSize + 5.0f, 1.3f);
        }

        // Text labels (centered when subText is empty)
        auto textRect = bounds.withTrimmedLeft(34.0f).withTrimmedRight(12.0f);
        if (subText.isNotEmpty())
        {
            auto topRect = textRect.removeFromTop(textRect.getHeight() * 0.56f);
            g.setFont(getUnifiedFont(13.0f, isToggled));
            g.setColour(isToggled ? juce::Colours::white : juce::Colour(0xffa2b2c4));
            g.drawFittedText(mainText, topRect.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);

            g.setFont(getUnifiedFont(10.5f, false));
            g.setColour(isToggled ? accent.withAlpha(0.90f) : juce::Colour(0xff607084));
            g.drawFittedText(subText, textRect.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        }
        else
        {
            g.setFont(getUnifiedFont(13.0f, isToggled));
            g.setColour(isToggled ? juce::Colours::white : juce::Colour(0xffa2b2c4));
            g.drawFittedText(mainText, textRect.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        }
    }

private:
    juce::Colour accent;
    juce::String mainText;
    juce::String subText;
};

// ==============================================================================
// StepButton: Vector Arrow Button (< and >)
// ==============================================================================
class StepButton : public juce::Button
{
public:
    StepButton(const juce::String& name, bool isNext)
        : juce::Button(name), forward(isNext)
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        (void)shouldDrawButtonAsDown;
        auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        const float corner = 6.0f;

        g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0xff222b3a) : juce::Colour(0xff141822));
        g.fillRoundedRectangle(bounds, corner);

        g.setColour(shouldDrawButtonAsHighlighted ? Colors::neonCyan : juce::Colour(0xff2b3748));
        g.drawRoundedRectangle(bounds, corner, 1.2f);

        // Arrow
        const float cx = bounds.getCentreX();
        const float cy = bounds.getCentreY();
        juce::Path p;
        if (forward)
        {
            p.startNewSubPath(cx - 3.5f, cy - 6.0f);
            p.lineTo(cx + 3.5f, cy);
            p.lineTo(cx - 3.5f, cy + 6.0f);
        }
        else
        {
            p.startNewSubPath(cx + 3.5f, cy - 6.0f);
            p.lineTo(cx - 3.5f, cy);
            p.lineTo(cx + 3.5f, cy + 6.0f);
        }

        g.setColour(shouldDrawButtonAsHighlighted ? Colors::neonCyan : juce::Colour(0xff8c9ba5));
        g.strokePath(p, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    bool forward = true;
};

// ==============================================================================
// RhythmTrackModeCard: 3 Track Mode Selection Buttons (No Subtitles)
// ==============================================================================
class RhythmTrackModeCard : public juce::Component
{
public:
    std::function<void(int modeIndex)> onModeChanged;

    RhythmTrackModeCard()
        : btnLeft("btn_left", Colors::neonCyan),
          btnRight("btn_right", Colors::accentAmber),
          btnSingleTrack("btn_single", Colors::accentGreen)
    {
        btnLeft.setRadioGroupId(2001);
        btnRight.setRadioGroupId(2001);
        btnSingleTrack.setRadioGroupId(2001);

        btnLeft.onClick = [this] {
            if (btnLeft.getToggleState() && onModeChanged)
                onModeChanged(0);
        };
        btnRight.onClick = [this] {
            if (btnRight.getToggleState() && onModeChanged)
                onModeChanged(1);
        };
        btnSingleTrack.onClick = [this] {
            if (btnSingleTrack.getToggleState() && onModeChanged)
                onModeChanged(2);
        };

        addAndMakeVisible(btnLeft);
        addAndMakeVisible(btnRight);
        addAndMakeVisible(btnSingleTrack);

        setMode(0, false);
        updateTexts();
    }

    ~RhythmTrackModeCard() override = default;

    void setMode(int modeIndex, bool sendNotification = false)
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

    int getMode() const noexcept { return currentMode; }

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

        btnLeft.setDisplayText(
            isEn ? "Left Guitar (90% L)" : GUITARFIX_STR("Левая гитара (90% L)"),
            ""
        );

        btnRight.setDisplayText(
            isEn ? "Right Guitar (90% R)" : GUITARFIX_STR("Правая гитара (90% R)"),
            ""
        );

        btnSingleTrack.setDisplayText(
            isEn ? "Single Track (Auto-Doubler)" : GUITARFIX_STR("Одиночный трек (Авто-даблер)"),
            ""
        );
    }

    RhythmPanButton btnLeft;
    RhythmPanButton btnRight;
    RhythmPanButton btnSingleTrack;

    int currentMode = 0;
    int currentLang = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RhythmTrackModeCard)
};

// ==============================================================================
// RhythmToneRigCard: Dedicated Tone Rig Card with Larger Font (13.5pt)
// ==============================================================================
class RhythmToneRigCard : public juce::Component
{
public:
    std::function<void(int presetIndex)> onPresetChanged;
    std::function<void(bool enabled)> onAmpSimToggled;
    std::function<void(int modeIndex)> onSourceModeChanged;

    RhythmToneRigCard()
        : btnPrev("btn_rhy_prev", false),
          btnNext("btn_rhy_next", true)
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

    ~RhythmToneRigCard() override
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

        // Card Header Title (ТЕМБР ГИТАРЫ (СЕТАП УСИЛИТЕЛЯ И КАБИНЕТА) / GUITAR TONE (AMP & CAB RIG))
        g.setColour(Colors::neonCyan);
        g.setFont(getUnifiedFont(14.0f, true));
        juce::String toneHeader = isEn ? "GUITAR TONE (AMP & CAB RIG)"
                                       : GUITARFIX_STR("ТЕМБР ГИТАРЫ (СЕТАП УСИЛИТЕЛЯ И КАБИНЕТА)");
        g.drawText(toneHeader, (int)bounds.getX(), (int)bounds.getY() + 8, (int)bounds.getWidth(), 20, juce::Justification::centred);

        // Rig Details Display Well (Spacious container with 13.5pt bold text)
        const float wellY = (float)presetBox.getBottom() + 10.0f;
        const float wellH = std::max(70.0f, bounds.getBottom() - wellY - 12.0f);
        juce::Rectangle<float> rigWell(bounds.getX() + 16.0f, wellY, bounds.getWidth() - 32.0f, wellH);

        g.setColour(juce::Colour(0xff111620));
        g.fillRoundedRectangle(rigWell, 6.0f);
        g.setColour(juce::Colour(0xff222d3d));
        g.drawRoundedRectangle(rigWell, 6.0f, 1.0f);

        // Setup texts: Left Rig (Cyan) & Right Rig (Amber) with 13.5pt Bold Segoe UI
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

        int savedIdx = presetBox.getSelectedItemIndex();
        presetBox.clear(juce::dontSendNotification);

        if (isEn)
        {
            presetBox.addItem("1. MODERN METAL (5150 + V30)", 1);
            presetBox.addItem("2. HEAVY / THRASH (Dual Recto)", 2);
            presetBox.addItem("3. CLASSIC ROCK (JCM800 / Plexi)", 3);
            presetBox.addItem("4. PUNK / ALT ROCK (JCM900 / Orange)", 4);
            presetBox.addItem("5. INDIE / GARAGE (AC30 / RAT)", 5);
            presetBox.addItem("6. DOOM / STONER (OR120 / Fuzz)", 6);
        }
        else
        {
            presetBox.addItem(GUITARFIX_STR("1. МОДЕРН МЕТАЛ (5150 + V30)"), 1);
            presetBox.addItem(GUITARFIX_STR("2. ХЭВИ / ТРЭШ (Dual Recto)"), 2);
            presetBox.addItem(GUITARFIX_STR("3. КЛАССИК РОК (JCM800 / Plexi)"), 3);
            presetBox.addItem(GUITARFIX_STR("4. ПАНК / АЛЬТ-РОК (JCM900 / Orange)"), 4);
            presetBox.addItem(GUITARFIX_STR("5. ИНДИ / ГАРАЖ (AC30 / RAT)"), 5);
            presetBox.addItem(GUITARFIX_STR("6. ДУМ / СТОУНЕР (OR120 / Fuzz)"), 6);
        }

        presetBox.setSelectedItemIndex(savedIdx >= 0 ? savedIdx : currentPreset, juce::dontSendNotification);
        updateRigDetails();
    }

    void updateRigDetails()
    {
        const std::array<juce::String, 6> rigL = {{
            "L: 5150 + Mesa V30 (Shure SM57 Cap Edge)",
            "L: Mesa Dual Rectifier + V30 (SM57 Cap Edge)",
            "L: Marshall 1960A Greenback G12M (SM57 Cap)",
            "L: Marshall 4x12 V30 (SM57 Cap Edge)",
            "L: Vox 2x12 Celestion Alnico Blue (SM57)",
            "L: Orange 4x12 Celestion G12K-100 (MD421 Edge)"
        }};

        const std::array<juce::String, 6> rigR = {{
            "R: 5150 + Mesa V30 (Royer R-121 Cone, -0.8dB)",
            "R: Celestion G12T-75 + Sennheiser MD421 Off-Axis",
            "R: Marshall 1960B G12H-30 (Neumann U87 Cone)",
            "R: Orange 4x12 V30 (Sennheiser e906 45° Off-Axis)",
            "R: Semi-Open Greenback (Beyerdynamic M160 Ribbon)",
            "R: Swamp Thang + Royer R-121 (Deep Cone, -1.2dB)"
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
    StepButton btnPrev;
    StepButton btnNext;

    juce::String currentRigL;
    juce::String currentRigR;

    int currentPreset = 0;
    int currentLang = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RhythmToneRigCard)
};

// Compatibility aliases
using RhythmStartCard = RhythmTrackModeCard;

} // namespace GuitarFixUI
