#include "ModuleTabBar.h"
#include "../Common/OthersIconImages.h"
#include "../Common/Localization.h"

namespace OthersFixUI
{

ModuleTabBar::ModuleTabBar()
{
    const juce::StringArray tabNames = { "EQ" };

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

    loadIcon();
    setActiveTab(0);
}

ModuleTabBar::~ModuleTabBar()
{
    for (auto* btn : tabButtons)
        btn->setLookAndFeel(nullptr);
}

void ModuleTabBar::loadIcon()
{
    juce::File iconDir("F:\\RockFIX\\OthersFIX\\Source\\Resources\\Icons");
    if (!iconDir.exists())
        iconDir = juce::File("D:\\impact\\OthersFIX\\Source\\Resources\\Icons");

    const juce::String iconFiles[5] = {
        "piano.png", "organ.png", "strings.png", "synth_pad.png", "synth_lead.png"
    };

    if (currentPreset >= 0 && currentPreset < 5)
    {
        juce::File f = iconDir.getChildFile(iconFiles[currentPreset]);
        if (f.existsAsFile())
        {
            currentIcon = juce::ImageFileFormat::loadFrom(f);
            if (currentIcon.isValid())
                return;
        }

        switch (currentPreset)
        {
            case 0: currentIcon = OthersIconImages::get_piano(); break;
            case 1: currentIcon = OthersIconImages::get_organ(); break;
            case 2: currentIcon = OthersIconImages::get_strings(); break;
            case 3: currentIcon = OthersIconImages::get_synth_pad(); break;
            case 4: currentIcon = OthersIconImages::get_synth_lead(); break;
            default: break;
        }
    }
}

void ModuleTabBar::setActiveTab(int tabIndex)
{
    activeTab = tabIndex;
    for (int i = 0; i < tabButtons.size(); ++i)
        tabButtons[i]->setToggleState(i == tabIndex, juce::dontSendNotification);
    repaint();
}

void ModuleTabBar::setStylePreset(int presetIndex)
{
    currentPreset = presetIndex;
    loadIcon();
    repaint();
}

void ModuleTabBar::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    if (tabButtons.size() >= 1)
    {
        if (langIndex == 0)
        {
            tabButtons[0]->setButtonText(OTHERSFIX_STR("EQ МАТРИЦА"));
        }
        else
        {
            tabButtons[0]->setButtonText("EQ MATRIX");
        }
    }
    repaint();
}

void ModuleTabBar::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark slate background matching DrumFIX
    g.setColour(juce::Colour(0xff181d24));
    g.fillRect(bounds);

    // Instrument Title on left (22pt Segoe UI Bold)
    juce::String presetName;
    if (currentLanguage == 0)
    {
        if (currentPreset == 0) presetName = OTHERSFIX_STR("ФОРТЕПИАНО");
        else if (currentPreset == 1) presetName = OTHERSFIX_STR("ОРГАН");
        else if (currentPreset == 2) presetName = OTHERSFIX_STR("СТРУННЫЕ");
        else if (currentPreset == 3) presetName = OTHERSFIX_STR("СИНТЕЗАТОР ПЭД");
        else presetName = OTHERSFIX_STR("СИНТЕЗАТОР ЛИД");
    }
    else
    {
        if (currentPreset == 0) presetName = "PIANO";
        else if (currentPreset == 1) presetName = "ORGAN";
        else if (currentPreset == 2) presetName = "STRINGS";
        else if (currentPreset == 3) presetName = "SYNTH PAD";
        else presetName = "SYNTH LEAD";
    }

    g.setFont(getUnifiedFont(22.0f, true));
    g.setColour(juce::Colour(0xffdbe2ea));
    float nameW = g.getCurrentFont().getStringWidthFloat(presetName);
    float nameX = 16.0f;
    g.drawText(presetName, (int)nameX, 0, (int)nameW + 6, getHeight(), juce::Justification::centredLeft);

    // Left Instrument Badge, 34x34 px
    float badgeX = nameX + nameW + 12.0f;
    float badgeSize = 34.0f;
    float badgeY = (bounds.getHeight() - badgeSize) * 0.5f;

    if (currentIcon.isValid())
    {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(currentIcon, juce::Rectangle<float>(badgeX, badgeY, badgeSize, badgeSize));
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

    int tabW = 120;
    int spacing = 10;
    int totalTabsW = tabButtons.size() * tabW + std::max(0, tabButtons.size() - 1) * spacing;
    int tabStartX = std::max(300, (getWidth() - totalTabsW) / 2);

    for (int i = 0; i < tabButtons.size(); ++i)
    {
        tabButtons[i]->setBounds(tabStartX + i * (tabW + spacing), y, tabW, btnH);
    }
}

} // namespace OthersFixUI
