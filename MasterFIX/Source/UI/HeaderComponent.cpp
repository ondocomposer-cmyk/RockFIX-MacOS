#include "HeaderComponent.h"
#include "LogoImageData.h"
#include "../Common/Localization.h"

namespace MasterFixUI
{

HeaderComponent::HeaderComponent()
{
    logoImage = juce::ImageFileFormat::loadFrom(masterFixLogoPngData, masterFixLogoPngSize);

    // Branding button link to ASANOV-SOUND.RU (invisible clickable overlay without borders)
    brandingBtn.onClick = []()
    {
        juce::URL("https://ASANOV-SOUND.RU").launchInDefaultBrowser();
    };
    addAndMakeVisible(brandingBtn);

    // Module Selector Combo (Fixed to Master Bus)
    moduleCombo.setLookAndFeel(&comboLaf);
    moduleCombo.addItemList({
        MASTERFIX_STR("МАСТЕР ШИНА")
    }, 1);
    moduleCombo.setSelectedId(1, juce::dontSendNotification);
    moduleCombo.onChange = [this]()
    {
        if (onModuleChanged)
            onModuleChanged(moduleCombo.getSelectedId() - 1);
    };
    addAndMakeVisible(moduleCombo);

    // Preset Selector Combo
    presetCombo.setLookAndFeel(&comboLaf);
    presetCombo.addItemList({
        "STUDIO TIGHT",
        "MODERN ROCK",
        "PUNCHY METAL",
        "POP-PUNK",
        "VINTAGE WARM",
        "ACOUSTIC BALLAD",
        MASTERFIX_STR("ПОЛЬЗОВАТЕЛЬСКИЙ")
    }, 1);
    presetCombo.setSelectedId(1, juce::dontSendNotification);
    presetCombo.onChange = [this]()
    {
        if (onPresetChanged)
            onPresetChanged(presetCombo.getSelectedId() - 1);
    };
    addAndMakeVisible(presetCombo);

    // Save Preset Button
    saveBtn.onClick = [this]()
    {
        if (onSavePresetClicked)
            onSavePresetClicked();
    };
    addAndMakeVisible(saveBtn);

    // Undo / Redo Arrow Buttons
    undoBtn.onClick = [this]()
    {
        if (onUndoClicked)
            onUndoClicked();
    };
    redoBtn.onClick = [this]()
    {
        if (onRedoClicked)
            onRedoClicked();
    };
    undoBtn.setEnabled(false);
    redoBtn.setEnabled(false);
    addAndMakeVisible(undoBtn);
    addAndMakeVisible(redoBtn);

    // Language Buttons
    auto setupLangBtn = [](juce::TextButton& btn)
    {
        btn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff151a22));
        btn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff1d2530));
        btn.setColour(juce::TextButton::textColourOffId, Colors::textMuted);
        btn.setColour(juce::TextButton::textColourOnId, Colors::neonCyan);
    };
    setupLangBtn(langRusBtn);
    setupLangBtn(langEngBtn);

    langRusBtn.onClick = [this]()
    {
        setLanguage(0);
        if (onLanguageChanged) onLanguageChanged(0);
    };
    langEngBtn.onClick = [this]()
    {
        setLanguage(1);
        if (onLanguageChanged) onLanguageChanged(1);
    };
    addAndMakeVisible(langRusBtn);
    addAndMakeVisible(langEngBtn);
    setLanguage(AsanovSound::Localization::isEnglish() ? 1 : 0);

    // Bypass Toggle Button
    bypassBtn.setColour(juce::ToggleButton::textColourId, Colors::mintWhite);
    bypassBtn.setColour(juce::ToggleButton::tickColourId, Colors::neonCyan);
    bypassBtn.onClick = [this]()
    {
        if (onBypassToggled)
            onBypassToggled(bypassBtn.getToggleState());
    };
    addAndMakeVisible(bypassBtn);
}

HeaderComponent::~HeaderComponent()
{
    undoBtn.onClick = nullptr;
    redoBtn.onClick = nullptr;
    moduleCombo.setLookAndFeel(nullptr);
    presetCombo.setLookAndFeel(nullptr);
}

void HeaderComponent::setModuleIndex(int slotIndex)
{
    moduleCombo.setSelectedId(slotIndex + 1, juce::dontSendNotification);
}

void HeaderComponent::setPresetList(const juce::StringArray& presetNames, int activeIndex)
{
    presetCombo.clear(juce::dontSendNotification);
    presetCombo.addItemList(presetNames, 1);
    presetCombo.setSelectedId(activeIndex + 1, juce::dontSendNotification);
}

void HeaderComponent::setPresetIndex(int activeIndex)
{
    presetCombo.setSelectedId(activeIndex + 1, juce::dontSendNotification);
}

void HeaderComponent::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    langRusBtn.setToggleState(langIndex == 0, juce::dontSendNotification);
    langEngBtn.setToggleState(langIndex == 1, juce::dontSendNotification);
    langRusBtn.setColour(juce::TextButton::textColourOffId, langIndex == 0 ? Colors::neonCyan : Colors::textMuted);
    langEngBtn.setColour(juce::TextButton::textColourOffId, langIndex == 1 ? Colors::neonCyan : Colors::textMuted);

    moduleCombo.clear(juce::dontSendNotification);
    int curPreset = presetCombo.getSelectedId();
    presetCombo.clear(juce::dontSendNotification);
    if (langIndex == 0)
    {
        moduleCombo.addItemList({
            MASTERFIX_STR("МАСТЕР ШИНА")
        }, 1);
        presetCombo.addItemList({
            "STUDIO TIGHT",
            "MODERN ROCK",
            "PUNCHY METAL",
            "POP-PUNK",
            "VINTAGE WARM",
            "ACOUSTIC BALLAD",
            MASTERFIX_STR("ПОЛЬЗОВАТЕЛЬСКИЙ")
        }, 1);
        saveBtn.setButtonText(MASTERFIX_STR("СОХРАНИТЬ"));
        undoBtn.setTooltip(MASTERFIX_STR("Отменить последнее изменение (до 3 шагов)"));
        redoBtn.setTooltip(MASTERFIX_STR("Повторить отменённое изменение"));
    }
    else
    {
        moduleCombo.addItemList({
            "MASTER BUS"
        }, 1);
        presetCombo.addItemList({
            "STUDIO TIGHT",
            "MODERN ROCK",
            "PUNCHY METAL",
            "POP-PUNK",
            "VINTAGE WARM",
            "ACOUSTIC BALLAD",
            "CUSTOM"
        }, 1);
        saveBtn.setButtonText("SAVE");
        undoBtn.setTooltip("Undo last change (up to 3 steps)");
        redoBtn.setTooltip("Redo undone change");
    }
    moduleCombo.setSelectedId(1, juce::dontSendNotification);
    presetCombo.setSelectedId(curPreset > 0 ? curPreset : 1, juce::dontSendNotification);
    repaint();
}

void HeaderComponent::setBypassState(bool bypassed)
{
    bypassBtn.setToggleState(bypassed, juce::dontSendNotification);
    repaint();
}

void HeaderComponent::setUndoRedoState(bool canUndo, int undoCount, bool canRedo, int redoCount)
{
    undoBtn.setEnabled(canUndo);
    undoBtn.setStepCount(undoCount);
    redoBtn.setEnabled(canRedo);
    redoBtn.setStepCount(redoCount);
}

void HeaderComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark slate header bar gradient matching DrumFIX mockup
    juce::ColourGradient headBg(juce::Colour(0xff232831), bounds.getCentreX(), bounds.getY(),
                                juce::Colour(0xff2a313b), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(headBg);
    g.fillRect(bounds);

    // Subtle bottom divider line
    g.setColour(juce::Colour(0xff191e25));
    g.drawLine(bounds.getX(), bounds.getBottom() - 1.0f, bounds.getRight(), bounds.getBottom() - 1.0f, 1.0f);

    // Draw Mockup Logo (Frameless: Master in silver 3D, FIX in cyan, ASANOV-SOUND.RU in tracked silver)
    auto& logo = logoImage;
    if (logo.isValid())
    {
        float logoH = 38.0f;
        float logoW = (logoH / (float)logo.getHeight()) * (float)logo.getWidth();
        float logoY = (bounds.getHeight() - logoH) * 0.5f;
        g.drawImage(logo, juce::Rectangle<float>(14.0f, logoY, logoW, logoH));
    }

    // Header Labels: МОДУЛЬ: and ПРЕСЕТ:
    g.setFont(getUnifiedFont(13.0f, true));
    g.setColour(Colors::textMuted);
    g.drawText(currentLanguage == 0 ? MASTERFIX_STR("МОДУЛЬ:") : "MODULE:",
               moduleCombo.getX() - 74, moduleCombo.getY(), 68, moduleCombo.getHeight(), juce::Justification::right);
    g.drawText(currentLanguage == 0 ? MASTERFIX_STR("ПРЕСЕТ:") : "PRESET:",
               presetCombo.getX() - 72, presetCombo.getY(), 66, presetCombo.getHeight(), juce::Justification::right);
}

void HeaderComponent::resized()
{
    int centerY = getHeight() / 2;
    int h = 30;
    int y = centerY - h / 2;

    // Right edge: Bypass, ENG, RUS
    int rightX = getWidth() - 14;

    // Bypass Toggle Button
    int bypassW = 86;
    bypassBtn.setBounds(rightX - bypassW, y, bypassW, h);
    rightX -= (bypassW + 14);

    // Language Toggle Switch (RUS / ENG)
    int langW = 44;
    langEngBtn.setBounds(rightX - langW, y, langW, h);
    rightX -= (langW + 4);
    langRusBtn.setBounds(rightX - langW, y, langW, h);
    rightX -= (langW + 10);

    // Logo area
    auto& logo = logoImage;
    float logoH = 38.0f;
    float logoW = logo.isValid() ? (logoH / (float)logo.getHeight()) * (float)logo.getWidth() : 155.0f;
    brandingBtn.setBounds(10, y - 6, (int)logoW + 8, h + 12);

    // Fit Module, Preset, Save, Undo, Redo cleanly
    int modX = (int)logoW + 86;
    int labelGap = 72;
    int saveW = 84;
    int arrowW = 30;
    int historyBlockW = arrowW * 2 + 4 + 8;
    int fixedOverhead = labelGap + 8 + saveW + historyBlockW;
    int availComboW = juce::jmax(180, rightX - modX - fixedOverhead);
    int modW = juce::jmin(148, availComboW / 2);
    int presW = juce::jmin(165, availComboW - modW);

    moduleCombo.setBounds(modX, y, modW, h);

    int presX = modX + modW + labelGap;
    presetCombo.setBounds(presX, y, presW, h);

    int saveX = presX + presW + 8;
    saveBtn.setBounds(saveX, y, saveW, h);

    int undoX = saveX + saveW + 8;
    undoBtn.setBounds(undoX, y, arrowW, h);
    redoBtn.setBounds(undoX + arrowW + 4, y, arrowW, h);
}

} // namespace MasterFixUI
