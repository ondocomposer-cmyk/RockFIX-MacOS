#include "HeaderComponent.h"
#include "LogoImageData.h"

namespace GuitarFixUI
{

HeaderComponent::HeaderComponent()
{
    logoImage = juce::ImageFileFormat::loadFrom(guitarFixLogoPngData, guitarFixLogoPngSize);

    // Branding button link to ASANOV-SOUND.RU
    brandingBtn.onClick = []()
    {
        juce::URL("https://ASANOV-SOUND.RU").launchInDefaultBrowser();
    };
    addAndMakeVisible(brandingBtn);

    // Module Selector Combo
    moduleCombo.setLookAndFeel(&comboLaf);
    moduleCombo.addItem(GUITARFIX_STR("БАС-ГИТАРА"), 1);
    moduleCombo.addItem(GUITARFIX_STR("АКУСТИЧЕСКАЯ ГИТАРА"), 2);
    moduleCombo.addItem(GUITARFIX_STR("ДИСТОРШН РИТМ"), 3);
    moduleCombo.addItem(GUITARFIX_STR("ДИСТОРШН ЛИД"), 6);
    moduleCombo.addItem(GUITARFIX_STR("ЧИСТЫЙ / КРАНЧ РИТМ"), 4);
    moduleCombo.addItem(GUITARFIX_STR("ЧИСТЫЙ / КРАНЧ ЛИД"), 5);
    moduleCombo.setSelectedId(1, juce::dontSendNotification);
    moduleCombo.onChange = [this]()
    {
        if (onModuleChanged)
            onModuleChanged(moduleCombo.getSelectedId() - 1);
    };
    addAndMakeVisible(moduleCombo);

    // Preset Selector Combo
    presetCombo.setLookAndFeel(&comboLaf);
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

    // Setup Wizard Button
    wizardBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff182029));
    wizardBtn.setColour(juce::TextButton::textColourOffId, Colors::neonCyan);
    wizardBtn.onClick = [this]()
    {
        if (onWizardClicked)
            onWizardClicked();
    };
    addAndMakeVisible(wizardBtn);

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
    setLanguage(0);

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
    wizardBtn.onClick = nullptr;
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

    int currentMod = moduleCombo.getSelectedId();
    moduleCombo.clear(juce::dontSendNotification);
    if (langIndex == 0)
    {
        moduleCombo.addItem(GUITARFIX_STR("БАС-ГИТАРА"), 1);
        moduleCombo.addItem(GUITARFIX_STR("АКУСТИЧЕСКАЯ ГИТАРА"), 2);
        moduleCombo.addItem(GUITARFIX_STR("ДИСТОРШН РИТМ"), 3);
        moduleCombo.addItem(GUITARFIX_STR("ДИСТОРШН ЛИД"), 6);
        moduleCombo.addItem(GUITARFIX_STR("ЧИСТЫЙ / КРАНЧ РИТМ"), 4);
        moduleCombo.addItem(GUITARFIX_STR("ЧИСТЫЙ / КРАНЧ ЛИД"), 5);
        saveBtn.setButtonText(GUITARFIX_STR("СОХРАНИТЬ"));
        wizardBtn.setButtonText(GUITARFIX_STR("МАСТЕР"));
        undoBtn.setTooltip(GUITARFIX_STR("Отменить последнее изменение (до 3 шагов)"));
        redoBtn.setTooltip(GUITARFIX_STR("Повторить отменённое изменение"));
    }
    else
    {
        moduleCombo.addItem("BASS GUITAR", 1);
        moduleCombo.addItem("ACOUSTIC GUITAR", 2);
        moduleCombo.addItem("DISTORTION RHYTHM", 3);
        moduleCombo.addItem("DISTORTION LEAD", 6);
        moduleCombo.addItem("CLEAN / CRUNCH RHYTHM", 4);
        moduleCombo.addItem("CLEAN / CRUNCH LEAD", 5);
        saveBtn.setButtonText("SAVE");
        wizardBtn.setButtonText("WIZARD");
        undoBtn.setTooltip("Undo last change (up to 3 steps)");
        redoBtn.setTooltip("Redo undone change");
    }
    moduleCombo.setSelectedId(currentMod > 0 ? currentMod : 1, juce::dontSendNotification);
    repaint();
}

void HeaderComponent::setBypassState(bool bypassed)
{
    bypassBtn.setToggleState(bypassed, juce::dontSendNotification);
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

    // Dark slate header bar gradient
    juce::ColourGradient headBg(juce::Colour(0xff232831), bounds.getCentreX(), bounds.getY(),
                                juce::Colour(0xff2a313b), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(headBg);
    g.fillRect(bounds);

    // Bottom divider line
    g.setColour(juce::Colour(0xff191e25));
    g.drawLine(bounds.getX(), bounds.getBottom() - 1.0f, bounds.getRight(), bounds.getBottom() - 1.0f, 1.0f);

    // Draw GuitarFIX Logo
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
    g.drawText(currentLanguage == 0 ? GUITARFIX_STR("МОДУЛЬ:") : "MODULE:",
               moduleCombo.getX() - 74, moduleCombo.getY(), 68, moduleCombo.getHeight(), juce::Justification::right);
    g.drawText(currentLanguage == 0 ? GUITARFIX_STR("ПРЕСЕТ:") : "PRESET:",
               presetCombo.getX() - 72, presetCombo.getY(), 66, presetCombo.getHeight(), juce::Justification::right);
}

void HeaderComponent::resized()
{
    int centerY = getHeight() / 2;
    int h = 30;
    int y = centerY - h / 2;

    // PINNED TO RIGHT EDGE: Bypass, ENG, RUS, Wizard
    int rightX = getWidth() - 14;

    int bypassW = 86;
    bypassBtn.setBounds(rightX - bypassW, y, bypassW, h);
    rightX -= (bypassW + 14);

    int langW = 44;
    langEngBtn.setBounds(rightX - langW, y, langW, h);
    rightX -= (langW + 4);
    langRusBtn.setBounds(rightX - langW, y, langW, h);
    rightX -= (langW + 10);

    int wizardW = 76;
    wizardBtn.setBounds(rightX - wizardW, y, wizardW, h);
    rightX -= (wizardW + 10);

    // Logo area
    int logoW = 160;
    brandingBtn.setBounds(10, y - 6, logoW, h + 12);

    // Fit Module, Preset, Save, Undo, Redo cleanly without overlapping Wizard
    int modX = 238;
    int labelGap = 72;
    int saveW = 84;
    int arrowW = 30;
    int historyBlockW = arrowW * 2 + 4 + 8;
    int fixedOverhead = labelGap + 8 + saveW + historyBlockW;
    int availComboW = juce::jmax(180, rightX - modX - fixedOverhead);
    int modW = juce::jmin(156, availComboW / 2);
    int presW = juce::jmin(156, availComboW - modW);

    moduleCombo.setBounds(modX, y, modW, h);

    int presX = modX + modW + labelGap;
    presetCombo.setBounds(presX, y, presW, h);

    int saveX = presX + presW + 8;
    saveBtn.setBounds(saveX, y, saveW, h);

    int undoX = saveX + saveW + 8;
    undoBtn.setBounds(undoX, y, arrowW, h);
    redoBtn.setBounds(undoX + arrowW + 4, y, arrowW, h);
}

} // namespace GuitarFixUI
