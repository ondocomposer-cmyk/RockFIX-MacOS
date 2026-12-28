#include "ModuleTabBar.h"
#include "../Common/VocalIconImages.h"
#include "../Common/Localization.h"

namespace VocalFixUI
{

ModuleTabBar::ModuleTabBar()
{
    const juce::StringArray tabNames = { "EQ", "SAT" };

    for (int i = 0; i < tabNames.size(); ++i)
    {
        auto* btn = tabButtons.add(new juce::TextButton(tabNames[i]));
        btn->setLookAndFeel(&tabLaf);
        btn->setClickingTogglesState(false);
        btn->onClick = [this, i]()
        {
            setActiveTab(i);
            if (onTabChanged)
                onTabChanged(i);
        };
        addAndMakeVisible(btn);
    }

    setActiveTab(0);
}

ModuleTabBar::~ModuleTabBar()
{
    for (auto* btn : tabButtons)
        btn->setLookAndFeel(nullptr);
}

void ModuleTabBar::setActiveTab(int tabIndex)
{
    activeTab = tabIndex;
    for (int i = 0; i < tabButtons.size(); ++i)
        tabButtons[i]->setToggleState(i == tabIndex, juce::dontSendNotification);
    repaint();
}

void ModuleTabBar::setVocalMode(int modeIndex)
{
    currentMode = modeIndex;
    repaint();
}

void ModuleTabBar::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    if (tabButtons.size() >= 2)
    {
        tabButtons[0]->setButtonText("EQ");
        tabButtons[1]->setButtonText("SAT");
    }
    repaint();
}

void ModuleTabBar::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark slate background matching DrumFIX
    g.setColour(juce::Colour(0xff181d24));
    g.fillRect(bounds);

    // Instrument Mode Title on left (22pt Segoe UI Bold)
    juce::String modeName;
    if (currentLanguage == 0)
    {
        if (currentMode == 0) modeName = VOCALFIX_STR("ЭКСТРИМ-ВОКАЛ");
        else if (currentMode == 1) modeName = VOCALFIX_STR("МЕЛОДИЧНЫЙ ВОКАЛ");
        else modeName = VOCALFIX_STR("БЭК-ВОКАЛ");
    }
    else
    {
        if (currentMode == 0) modeName = "LEAD AGGRESSIVE";
        else if (currentMode == 1) modeName = "LEAD MELODIC";
        else modeName = "BACKING VOCALS";
    }

    g.setFont(getUnifiedFont(22.0f, true));
    g.setColour(juce::Colour(0xffdbe2ea));
    float nameW = g.getCurrentFont().getStringWidthFloat(modeName);
    float nameX = 16.0f;
    g.drawText(modeName, (int)nameX, 0, (int)nameW + 6, getHeight(), juce::Justification::centredLeft);

    // Left Instrument Badge without circular outline, 34x34 px
    float badgeX = nameX + nameW + 12.0f;
    float badgeSize = 34.0f;
    float badgeY = (bounds.getHeight() - badgeSize) * 0.5f;

    auto icon = AsanovSound::getVocalIconForMode(currentMode);
    if (icon.isValid())
    {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(icon, juce::Rectangle<float>(badgeX, badgeY, badgeSize, badgeSize));
    }

    // Bottom accent line running across the tab bar
    g.setColour(juce::Colour(0xff22323e));
    g.drawLine(bounds.getX(), bounds.getBottom() - 1.0f, bounds.getRight(), bounds.getBottom() - 1.0f, 1.0f);
}

void ModuleTabBar::resized()
{
    int centerY = getHeight() / 2;
    int btnH = 32;
    int y = centerY - btnH / 2;

    int tabW = 86;
    int spacing = 8;
    int totalTabsW = tabButtons.size() * tabW + std::max(0, tabButtons.size() - 1) * spacing;
    int tabStartX = std::max(270, (getWidth() - totalTabsW) / 2);

    for (int i = 0; i < tabButtons.size(); ++i)
    {
        tabButtons[i]->setBounds(tabStartX + i * (tabW + spacing), y, tabW, btnH);
    }
}

} // namespace VocalFixUI
