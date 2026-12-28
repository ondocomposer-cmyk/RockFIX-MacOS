#include "ModuleTabBar.h"
#include "MasterIconImages.h"
#include "../Common/Localization.h"

namespace MasterFixUI
{

ModuleTabBar::ModuleTabBar()
{
    masterIcon = juce::ImageFileFormat::loadFrom(masterIconPngData, masterIconPngSize);

    const juce::StringArray tabNames = {
        "START", "MIX"
    };

    for (int i = 0; i < tabNames.size(); ++i)
    {
        auto btn = std::make_unique<juce::TextButton>(tabNames[i]);
        btn->setLookAndFeel(&tabLaf);
        btn->setClickingTogglesState(false);
        btn->onClick = [this, i]()
        {
            setActiveTab(i);
            if (onTabChanged)
                onTabChanged(i);
        };
        addAndMakeVisible(*btn);
        tabs.push_back(std::move(btn));
    }

    setActiveTab(0);
}

ModuleTabBar::~ModuleTabBar()
{
    for (auto& tab : tabs)
        tab->setLookAndFeel(nullptr);
}

void ModuleTabBar::setActiveTab(int tabIndex)
{
    currentTab = tabIndex;
    for (int i = 0; i < (int)tabs.size(); ++i)
        tabs[(size_t)i]->setToggleState(i == currentTab, juce::dontSendNotification);
    repaint();
}

void ModuleTabBar::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark slate background matching DrumFIX
    g.setColour(juce::Colour(0xff181d24));
    g.fillRect(bounds);

    // Instrument Name on left at 22pt Segoe UI Bold
    g.setFont(getUnifiedFont(22.0f, true));
    g.setColour(juce::Colour(0xffdbe2ea));
    const bool isEn = AsanovSound::Localization::isEnglish();
    juce::String instrumentName = isEn ? "MASTER" : MASTERFIX_STR("МАСТЕР");
    float nameW = g.getCurrentFont().getStringWidthFloat(instrumentName);
    float nameX = 16.0f;
    g.drawText(instrumentName, (int)nameX, 0, (int)nameW + 6, getHeight(), juce::Justification::centredLeft);

    // 34x34 px 3D Master Studio Icon right next to name
    float badgeX = nameX + nameW + 12.0f;
    float badgeSize = 34.0f;
    float badgeY = (bounds.getHeight() - badgeSize) * 0.5f;

    auto& icon = masterIcon;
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

    int tabW = 84;
    int spacing = 10;
    int totalTabsW = (int)tabs.size() * tabW + (int)std::max(0, (int)tabs.size() - 1) * spacing;

    // Approximate name + icon width ~ 180px
    int leftOffset = 200;
    int tabStartX = std::max(leftOffset, (getWidth() - totalTabsW) / 2);

    for (int i = 0; i < (int)tabs.size(); ++i)
    {
        tabs[(size_t)i]->setBounds(tabStartX + i * (tabW + spacing), y, tabW, btnH);
    }
}

} // namespace MasterFixUI
