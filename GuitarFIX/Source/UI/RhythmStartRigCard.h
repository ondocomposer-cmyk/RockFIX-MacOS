#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include "DesignSystem.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

// ==============================================================================
// Vector Mode Button for Input Routing
// ==============================================================================
class InputRoutingModeButton : public juce::Button
{
public:
    InputRoutingModeButton(const juce::String& name, juce::Colour accentCol)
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
        auto bounds = getLocalBounds().toFloat().reduced(1.5f);
        const bool isToggled = getToggleState();
        const float corner = 7.0f;

        if (isToggled)
        {
            // Active Glowing State
            juce::ColourGradient grad(accent.withAlpha(0.25f), bounds.getX(), bounds.getY(),
                                      juce::Colour(0xff0e131b), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(bounds, corner);

            g.setColour(accent);
            g.drawRoundedRectangle(bounds, corner, 1.6f);

            g.setColour(accent.withAlpha(0.25f));
            g.drawRoundedRectangle(bounds.expanded(1.2f), corner + 1.2f, 1.0f);
        }
        else
        {
            // Inactive State
            g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0xff1b222d) : juce::Colour(0xff131821));
            g.fillRoundedRectangle(bounds, corner);

            g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0xff334155) : juce::Colour(0xff222b38));
            g.drawRoundedRectangle(bounds, corner, 1.0f);
        }

        // Active Dot / LED
        const float dotSize = 7.0f;
        const float dotX = bounds.getX() + 14.0f;
        const float dotY = bounds.getCentreY() - dotSize * 0.5f;

        if (isToggled)
        {
            g.setColour(accent);
            g.fillEllipse(dotX, dotY, dotSize, dotSize);
            g.setColour(accent.withAlpha(0.4f));
            g.drawEllipse(dotX - 2.0f, dotY - 2.0f, dotSize + 4.0f, dotSize + 4.0f, 1.5f);
        }
        else
        {
            g.setColour(juce::Colour(0xff334155));
            g.fillEllipse(dotX, dotY, dotSize, dotSize);
        }

        // Text Drawing
        auto textRect = bounds.withTrimmedLeft(dotX + dotSize + 10.0f - bounds.getX()).reduced(4.0f, 2.0f);

        if (subText.isNotEmpty())
        {
            auto topRect = textRect.removeFromTop(textRect.getHeight() * 0.56f);
            g.setFont(getUnifiedFont(13.0f, true));
            g.setColour(isToggled ? juce::Colours::white : juce::Colour(0xffb5c4d5));
            g.drawFittedText(mainText, topRect.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);

            g.setFont(getUnifiedFont(10.5f, false));
            g.setColour(isToggled ? accent.withAlpha(0.95f) : juce::Colour(0xff6e7e92));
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
// Genre Preset Card Button (2x3 Matrix Card)
// ==============================================================================
class GenrePresetCardButton : public juce::Button
{
public:
    GenrePresetCardButton(int presetIndex, juce::Colour accentCol)
        : juce::Button("preset_" + juce::String(presetIndex)),
          accent(accentCol)
    {
        setClickingTogglesState(true);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void setSetupInfo(const juce::String& title,
                      const juce::String& genres,
                      const juce::String& rigL,
                      const juce::String& rigR)
    {
        titleText = title;
        genreText = genres;
        leftRigText = rigL;
        rightRigText = rigR;
        repaint();
    }

    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(2.0f);
        const bool isToggled = getToggleState();
        const float corner = 8.0f;

        if (isToggled)
        {
            // Active Preset Card Background with Neon Glow
            juce::ColourGradient grad(accent.withAlpha(0.22f), bounds.getX(), bounds.getY(),
                                      juce::Colour(0xff10151f), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(bounds, corner);

            // Glowing Neon Border
            g.setColour(accent);
            g.drawRoundedRectangle(bounds, corner, 1.8f);

            g.setColour(accent.withAlpha(0.25f));
            g.drawRoundedRectangle(bounds.expanded(1.2f), corner + 1.2f, 1.2f);
        }
        else
        {
            // Inactive Card
            g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0xff1d2430) : juce::Colour(0xff161a22));
            g.fillRoundedRectangle(bounds, corner);

            g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0xff38485e) : juce::Colour(0xff232d3b));
            g.drawRoundedRectangle(bounds, corner, 1.0f);
        }

        // Active Indicator Badge in Top Right
        const float indSize = 6.5f;
        const float indX = bounds.getRight() - 15.0f;
        const float indY = bounds.getY() + 11.0f;

        if (isToggled)
        {
            g.setColour(accent);
            g.fillEllipse(indX, indY, indSize, indSize);
            g.setColour(accent.withAlpha(0.45f));
            g.drawEllipse(indX - 2.5f, indY - 2.5f, indSize + 5.0f, indSize + 5.0f, 1.5f);
        }
        else
        {
            g.setColour(juce::Colour(0xff2d394a));
            g.fillEllipse(indX, indY, indSize, indSize);
        }

        // Texts
        auto contentRect = bounds.reduced(10.0f, 8.0f);

        // Line 1: Title (13.5pt Bold)
        auto titleRect = contentRect.removeFromTop(20.0f);
        titleRect.removeFromRight(18.0f); // room for indicator
        g.setFont(getUnifiedFont(13.5f, true));
        g.setColour(isToggled ? juce::Colours::white : juce::Colour(0xffd5e0ee));
        g.drawFittedText(titleText, titleRect.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);

        // Line 2: Genres / Sub-style (11.0pt)
        auto genreRect = contentRect.removeFromTop(16.0f);
        g.setFont(getUnifiedFont(11.0f, false));
        g.setColour(isToggled ? accent.withAlpha(0.95f) : juce::Colour(0xff748498));
        g.drawFittedText(genreText, genreRect.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);

        // Subtle separator line
        contentRect.removeFromTop(4.0f);
        auto sepY = contentRect.getY();
        g.setColour(isToggled ? accent.withAlpha(0.35f) : juce::Colour(0xff263140));
        g.drawHorizontalLine((int)sepY, bounds.getX() + 10.0f, bounds.getRight() - 10.0f);
        contentRect.removeFromTop(6.0f);

        // Line 3: Left Rig Setup
        auto leftRect = contentRect.removeFromTop(contentRect.getHeight() * 0.50f);
        g.setFont(getUnifiedFont(10.5f, isToggled));
        g.setColour(isToggled ? Colors::neonCyan : juce::Colour(0xff8c9ba5));
        g.drawFittedText(leftRigText, leftRect.toNearestInt(), juce::Justification::centredLeft, 2, 0.7f);

        // Line 4: Right Rig Setup
        g.setFont(getUnifiedFont(10.5f, isToggled));
        g.setColour(isToggled ? Colors::accentAmber : juce::Colour(0xff8c9ba5));
        g.drawFittedText(rightRigText, contentRect.toNearestInt(), juce::Justification::centredLeft, 2, 0.7f);
    }

private:
    juce::Colour accent;
    juce::String titleText;
    juce::String genreText;
    juce::String leftRigText;
    juce::String rightRigText;
};

// ==============================================================================
// RhythmStartRigCard: Complete Module Component for START Tab
// (Input Routing Bar + 2x3 Genre Presets Matrix)
// ==============================================================================
class RhythmStartRigCard : public juce::Component
{
public:
    std::function<void(int modeIndex)> onInputModeChanged;
    std::function<void(int presetIndex)> onPresetChanged;

    RhythmStartRigCard()
        : btnStereo("btn_stereo", Colors::neonCyan),
          btnDoubler("btn_doubler", Colors::accentAmber)
    {
        // 1. Input Routing Buttons setup
        btnStereo.setRadioGroupId(3001);
        btnDoubler.setRadioGroupId(3001);

        btnStereo.onClick = [this] {
            if (btnStereo.getToggleState())
            {
                currentInputMode = 0;
                if (onInputModeChanged) onInputModeChanged(0);
            }
        };

        btnDoubler.onClick = [this] {
            if (btnDoubler.getToggleState())
            {
                currentInputMode = 1;
                if (onInputModeChanged) onInputModeChanged(1);
            }
        };

        addAndMakeVisible(btnStereo);
        addAndMakeVisible(btnDoubler);

        // 2. 6 Genre Preset Buttons setup
        const std::array<juce::Colour, 6> accents = {
            Colors::neonCyan,    // 0: Modern Metal
            Colors::accentRed,     // 1: Heavy / Thrash
            Colors::accentAmber,   // 2: Classic Rock
            Colors::accentGreen,   // 3: Punk / Alt Rock
            Colors::accentPurple,  // 4: Indie / Garage
            Colors::accentOrange   // 5: Doom / Stoner
        };

        for (size_t i = 0; i < 6; ++i)
        {
            presetButtons[i] = std::make_unique<GenrePresetCardButton>((int)i, accents[i]);
            presetButtons[i]->setRadioGroupId(3002);
            int idx = (int)i;
            presetButtons[i]->onClick = [this, idx] {
                if (presetButtons[(size_t)idx]->getToggleState())
                {
                    currentPreset = idx;
                    if (onPresetChanged) onPresetChanged(idx);
                }
            };
            addAndMakeVisible(*presetButtons[i]);
        }

        setInputMode(0, false);
        setPreset(0, false);
        updateTexts();
    }

    void setInputMode(int modeIndex, bool notify = false)
    {
        currentInputMode = std::clamp(modeIndex, 0, 1);
        if (currentInputMode == 0)
            btnStereo.setToggleState(true, notify ? juce::sendNotification : juce::dontSendNotification);
        else
            btnDoubler.setToggleState(true, notify ? juce::sendNotification : juce::dontSendNotification);
        repaint();
    }

    int getInputMode() const noexcept { return currentInputMode; }

    void setPreset(int presetIndex, bool notify = false)
    {
        currentPreset = std::clamp(presetIndex, 0, 5);
        for (size_t i = 0; i < 6; ++i)
        {
            if ((int)i == currentPreset)
                presetButtons[i]->setToggleState(true, notify ? juce::sendNotification : juce::dontSendNotification);
            else
                presetButtons[i]->setToggleState(false, juce::dontSendNotification);
        }
        repaint();
    }

    int getPreset() const noexcept { return currentPreset; }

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

        // Card Container Background
        juce::ColourGradient grad(juce::Colour(0xff171c26), bounds.getX(), bounds.getY(),
                                  juce::Colour(0xff0e1118), bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, corner);

        // Container Border
        g.setColour(juce::Colour(0xff222a38));
        g.drawRoundedRectangle(bounds, corner, 1.0f);

        // Top Neon Stripe
        g.setColour(Colors::neonCyan);
        g.fillRect(bounds.getX() + 20.0f, bounds.getY() + 1.0f, bounds.getWidth() - 40.0f, 2.5f);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced(10, 10);
        area.removeFromTop(4); // top stripe spacing

        // Block 1: Input Routing Mode (2 buttons side by side)
        auto topBar = area.removeFromTop(44);
        const int gap = 10;
        const int btnW = (topBar.getWidth() - gap) / 2;
        btnStereo.setBounds(topBar.removeFromLeft(btnW));
        topBar.removeFromLeft(gap);
        btnDoubler.setBounds(topBar);

        area.removeFromTop(10); // spacing between routing and presets

        // Block 2: 2x3 Presets Matrix
        const int rowGap = 8;
        const int colGap = 8;
        const int rowH = (area.getHeight() - rowGap) / 2;
        const int colW = (area.getWidth() - 2 * colGap) / 3;

        auto row1 = area.removeFromTop(rowH);
        area.removeFromTop(rowGap);
        auto row2 = area;

        // Row 1 (Presets 0, 1, 2)
        presetButtons[0]->setBounds(row1.removeFromLeft(colW));
        row1.removeFromLeft(colGap);
        presetButtons[1]->setBounds(row1.removeFromLeft(colW));
        row1.removeFromLeft(colGap);
        presetButtons[2]->setBounds(row1);

        // Row 2 (Presets 3, 4, 5)
        presetButtons[3]->setBounds(row2.removeFromLeft(colW));
        row2.removeFromLeft(colGap);
        presetButtons[4]->setBounds(row2.removeFromLeft(colW));
        row2.removeFromLeft(colGap);
        presetButtons[5]->setBounds(row2);
    }

private:
    void updateTexts()
    {
        const bool isEn = (currentLang == 1);

        // Input Routing Texts
        if (isEn)
        {
            btnStereo.setDisplayText("STEREO DOUBLE (L/R)", "Independent takes panned L and R");
            btnDoubler.setDisplayText("MONO -> AUTO DOUBLER", "Haas + All-Pass + Pitch decorrelator");
        }
        else
        {
            btnStereo.setDisplayText(GUITARFIX_STR("ГОТОВЫЙ ДАБЛ (L / R)"),
                                     GUITARFIX_STR("Раздельные сыгранные дубли в L и R"));
            btnDoubler.setDisplayText(GUITARFIX_STR("МОНО -> АВТО-ДАБЛЕР"),
                                      GUITARFIX_STR("Моно-совместимое стерео-расщепление"));
        }

        // 6 Preset Texts
        struct PresetDesc
        {
            juce::String titleEn, titleRu;
            juce::String genreEn, genreRu;
            juce::String rigL;
            juce::String rigR;
        };

        const std::array<PresetDesc, 6> descs = {{
            {
                "1. MODERN METAL", GUITARFIX_STR("1. МОДЕРН МЕТАЛ"),
                "Djent / Metalcore / Prog", GUITARFIX_STR("Джент / Металкор / Прог"),
                "L: 5150 + V30 (SM57 Edge)",
                "R: 5150 + V30 (R-121 Cone)"
            },
            {
                "2. HEAVY / THRASH", GUITARFIX_STR("2. ХЭВИ / ТРЭШ"),
                "Thrash / Heavy / Nu-Metal", GUITARFIX_STR("Трэш / Хэви / Ню-Метал"),
                "L: Recto + V30 (SM57 Edge)",
                "R: Recto + T75 (MD421 Off)"
            },
            {
                "3. CLASSIC ROCK", GUITARFIX_STR("3. КЛАССИК РОК"),
                "70-80s / Arena / Hard Rock", GUITARFIX_STR("70-80е / Арена / Хард-Рок"),
                "L: JCM800 + G12M (SM57 Cap)",
                "R: Plexi + G12H (U87 Cone)"
            },
            {
                "4. PUNK / ALT ROCK", GUITARFIX_STR("4. ПАНК / АЛЬТ-РОК"),
                "Pop-Punk / Grunge / Alt", GUITARFIX_STR("Поп-Панк / Гранж / Альт"),
                "L: JCM900 + V30 (SM57 Edge)",
                "R: Rockerverb + V30 (e906 Off)"
            },
            {
                "5. INDIE / GARAGE", GUITARFIX_STR("5. ИНДИ / ГАРАЖ"),
                "Britpop / Post-Punk / Shoes", GUITARFIX_STR("Брит-Поп / Пост-Панк / Шугейз"),
                "L: AC30 + Alnico Blue (SM57)",
                "R: RAT + Greenback (M160 Cone)"
            },
            {
                "6. DOOM / STONER", GUITARFIX_STR("6. ДУМ / СТОУНЕР"),
                "Sludge / Stoner / Post-Metal", GUITARFIX_STR("Сладж / Стоунер / Пост-Метал"),
                "L: OR120 + K100 (MD421 Edge)",
                "R: Matamp + Swamp (R121+SM7B)"
            }
        }};

        for (size_t i = 0; i < 6; ++i)
        {
            if (presetButtons[i])
            {
                presetButtons[i]->setSetupInfo(
                    isEn ? descs[i].titleEn : descs[i].titleRu,
                    isEn ? descs[i].genreEn : descs[i].genreRu,
                    descs[i].rigL,
                    descs[i].rigR
                );
            }
        }
    }

    int currentInputMode = 0;
    int currentPreset = 0;
    int currentLang = 0;

    InputRoutingModeButton btnStereo;
    InputRoutingModeButton btnDoubler;
    std::array<std::unique_ptr<GenrePresetCardButton>, 6> presetButtons;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RhythmStartRigCard)
};

} // namespace GuitarFixUI
