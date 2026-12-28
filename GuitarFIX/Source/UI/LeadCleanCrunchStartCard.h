#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include "../Common/Localization.h"
#include <array>
#include <functional>

namespace GuitarFixUI
{

// ==============================================================================
// LeadRoleButton: Sleek Vector Radio Button for Solo Vocal Role & Panning
// ==============================================================================
class LeadRoleButton : public juce::Button
{
public:
    LeadRoleButton(const juce::String& name, juce::Colour accent)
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

        // Text area
        auto textBounds = bounds.withTrimmedLeft(28.0f).withTrimmedRight(10.0f);
        if (subText.isNotEmpty())
        {
            auto topRow = textBounds.removeFromTop(textBounds.getHeight() * 0.54f);
            g.setFont(getUnifiedFont(12.5f, true));
            g.setColour(active ? Colors::mintWhite : Colors::mintWhite.withAlpha(0.85f));
            g.drawFittedText(mainText, topRow.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);

            g.setFont(getUnifiedFont(10.0f, false));
            g.setColour(active ? accentColour.withAlpha(0.85f) : Colors::textMuted);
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
// LeadStepButton: Vector Arrow Button (< and >)
// ==============================================================================
class LeadStepButton : public juce::Button
{
public:
    LeadStepButton(const juce::String& name, bool isNext)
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
// LeadCleanVocalRoleCard: Vocal Intersect & Lead Duet Position Card
// ==============================================================================
class LeadCleanVocalRoleCard : public juce::Component
{
public:
    std::function<void(int modeIndex)> onVocalModeChanged;

    LeadCleanVocalRoleCard()
        : btnSoloOnly("btn_lead_solo_only", Colors::accentAmber),
          btnWideDuet("btn_lead_wide_duet", Colors::neonCyan)
    {
        btnSoloOnly.setRadioGroupId(4004);
        btnWideDuet.setRadioGroupId(4004);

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

    ~LeadCleanVocalRoleCard() override = default;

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
            isEn ? "SOLO CLEAR OF VOCALS\n(CENTER 0%)"
                 : GUITARFIX_STR("СОЛО НЕ ПЕРЕСЕКАЕТСЯ С ВОКАЛОМ\n(ЦЕНТР 0%)"),
            ""
        );

        btnWideDuet.setTexts(
            isEn ? "VOCAL & SOLO DUET\n(DOUBLE SOLO 45% L/R)"
                 : GUITARFIX_STR("ДУЭТ ВОКАЛА И СОЛО\n(ДАБЛ СОЛО 45% L/R)"),
            ""
        );
    }

    LeadRoleButton btnSoloOnly;
    LeadRoleButton btnWideDuet;

    int currentMode = 1;
    int currentLang = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadCleanVocalRoleCard)
};

// ==============================================================================
// LeadCleanToneRigCard: Dedicated Studio Preamp & Microphone Rig Card (13.5pt)
// ==============================================================================
class LeadCleanToneRigCard : public juce::Component
{
public:
    std::function<void(int presetIndex)> onPresetChanged;
    std::function<void(bool enabled)> onAmpSimToggled;
    std::function<void(int modeIndex)> onSourceModeChanged;

    LeadCleanToneRigCard()
        : btnPrev("btn_lead_prev", false),
          btnNext("btn_lead_next", true)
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

    ~LeadCleanToneRigCard() override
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

        g.setColour(juce::Colour(0xff0d1016));
        g.fillRoundedRectangle(rigWell, 6.0f);
        g.setColour(juce::Colour(0xff1e2634));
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

        int oldIdx = presetBox.getSelectedItemIndex();
        presetBox.clear(juce::dontSendNotification);

        if (isEn)
        {
            presetBox.addItemList({
                "1. NASHVILLE TWANG LEAD ('65 Twin Vibrato / SM57 + R-121)",
                "2. TEXAS BLUES SWELL (Bassman 4x10 + TS808 / MD421 + M160)",
                "3. BRITISH TOP-LEAD (Vox AC30 Top Boost / Alnico Blue + U87)",
                "4. COMPRESSED FUNK LEAD (JC-120 Clean + Avalon U5 / DPA + KSM32)",
                "5. BOUTIQUE DUMBLE EDGE (Dumble ODS 1x12 EVM / R-121 + SM7B)",
                "6. SWEET JAZZ-MELLOW (Polytone Mini-Brute / RE20 + KM184)"
            }, 1);
        }
        else
        {
            presetBox.addItemList({
                GUITARFIX_STR("1. НЭШВИЛЛ ТВЭНГ ЛИД ('65 Twin Vibrato / SM57 + R-121)"),
                GUITARFIX_STR("2. ТЕХАС БЛЮЗ СВЕЛЛ (Bassman 4x10 + TS808 / MD421 + M160)"),
                GUITARFIX_STR("3. БРИТИШ ТОП-ЛИД (Vox AC30 Top Boost / Alnico Blue + U87)"),
                GUITARFIX_STR("4. КОМПРЕССИРОВАННЫЙ ФАНК ЛИД (JC-120 + Avalon U5 / DPA + KSM32)"),
                GUITARFIX_STR("5. БУТИК ДАМБЛ ЭДЖ (Dumble ODS 1x12 EVM / R-121 + SM7B)"),
                GUITARFIX_STR("6. СВИТ ДЖАЗ-МЕЛЛОУ (Polytone Mini-Brute / RE20 + KM184)")
            }, 1);
        }

        presetBox.setSelectedItemIndex(oldIdx >= 0 ? oldIdx : 0, juce::dontSendNotification);
        updateRigDetails();
    }

    void updateRigDetails()
    {
        const std::array<juce::String, 6> rigL = {{
            "L: '65 Fender Twin (Vibrato Channel, Mild 12AX7) | Royer R-121 (Warm Body 25cm)",
            "L: Fender Bassman 4x10 + TS808 (Drive 35%, Level 70%) | Sennheiser MD421 (Cap Edge)",
            "L: Vox AC30 Top Boost (EL84 Singing Sustain) | Celestion Alnico Blue + Neumann U87",
            "L: Roland JC-120 Clean + Avalon U5 Studio DI | DPA 4011 (Crisp Transient)",
            "L: Dumble Overdrive Special (Clean-to-OD) 1x12 EVM-12L | Royer R-121 (Singing Mid)",
            "L: Polytone Mini-Brute / Fender Deluxe '57 | Electro-Voice RE20 (Warm Punch)"
        }};

        const std::array<juce::String, 6> rigR = {{
            "R: '65 Fender Twin Reverb | Shure SM57 (On-Axis 12cm, LPF 11 kHz Cut)",
            "R: Fender Bassman 4x10 + TS808 | Beyerdynamic M160 Ribbon " + juce::String::fromUTF8(u8"(Cone 45° Off-Axis)"),
            "R: Vox AC30 Top Boost | Shure KSM32 Condenser (Body Low-Mid 250 Hz)",
            "R: Roland JC-120 Clean | Custom 12\" Silver Speaker + Royer R-121",
            "R: Dumble Overdrive Special | Shure SM7B Dynamic (Throaty Bark 1.8 kHz)",
            "R: Polytone Mini-Brute | Neumann KM184 Small Condenser (Air Chime)"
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
    LeadStepButton btnPrev;
    LeadStepButton btnNext;

    juce::String currentRigL;
    juce::String currentRigR;

    int currentPreset = 0;
    int currentLang = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadCleanToneRigCard)
};

// Compatibility alias
using LeadCleanCrunchStartCard = LeadCleanVocalRoleCard;

} // namespace GuitarFixUI
