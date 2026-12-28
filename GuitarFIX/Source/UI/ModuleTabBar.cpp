#include "ModuleTabBar.h"
#include "../Common/GuitarIconImages.h"

namespace GuitarFixUI
{

ModuleTabBar::ModuleTabBar()
{
    loadIconForSlot(0);
}

ModuleTabBar::~ModuleTabBar()
{
    for (auto& btn : tabButtons)
        btn->setLookAndFeel(nullptr);
}

void ModuleTabBar::loadIconForSlot(int slotIndex)
{
    juce::File iconDir("F:\\RockFIX\\GuitarFIX\\Source\\Resources\\Icons");
    if (!iconDir.exists())
        iconDir = juce::File("D:\\impact\\GuitarFIX\\Source\\Resources\\Icons");

    const juce::String iconFiles[8] = {
        "bass.png", "acoustic.png", "rhythm.png", "clean.png", "clean_lead.png", "lead.png", "ac_bus.png", "dist_bus.png"
    };

    if (slotIndex >= 0 && slotIndex < 8)
    {
        juce::File f = iconDir.getChildFile(iconFiles[slotIndex]);
        if (f.existsAsFile())
        {
            instrumentIcon = juce::ImageFileFormat::loadFrom(f);
            return;
        }
    }

    instrumentIcon = GuitarIconImages::getIconForSlot(slotIndex);
}

void ModuleTabBar::setInstrument(int slotIndex, const juce::String& name)
{
    currentSlot = slotIndex;
    instrumentName = name;
    loadIconForSlot(slotIndex);
    repaint();
}

void ModuleTabBar::setTabs(const juce::StringArray& tabNames, int activeTab)
{
    for (auto& btn : tabButtons)
        btn->setLookAndFeel(nullptr);

    tabButtons.clear();

    for (int i = 0; i < tabNames.size(); ++i)
    {
        auto btn = std::make_unique<juce::TextButton>(tabNames[i]);
        btn->setLookAndFeel(&tabLaf);
        btn->setClickingTogglesState(false);
        btn->onClick = [this, i]()
        {
            setActiveTab(i);
            if (onTabChanged) onTabChanged(i);
        };
        addAndMakeVisible(*btn);
        tabButtons.push_back(std::move(btn));
    }

    currentTab = activeTab;
    updateTabToggles();
    resized();
}

void ModuleTabBar::setActiveTab(int tabIndex)
{
    currentTab = tabIndex;
    updateTabToggles();
    repaint();
}

void ModuleTabBar::updateTabToggles()
{
    for (int i = 0; i < (int)tabButtons.size(); ++i)
        tabButtons[(size_t)i]->setToggleState(i == currentTab, juce::dontSendNotification);
}

void ModuleTabBar::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark slate background
    g.setColour(juce::Colour(0xff181d24));
    g.fillRect(bounds);

    // Instrument Name on left
    g.setFont(getUnifiedFont(22.0f, true));
    g.setColour(juce::Colour(0xffdbe2ea));
    float nameW = g.getCurrentFont().getStringWidthFloat(instrumentName);
    float nameX = 16.0f;
    g.drawText(instrumentName, (int)nameX, 0, (int)nameW + 6, getHeight(), juce::Justification::centredLeft);

    // Left Instrument Badge
    float badgeX = nameX + nameW + 12.0f;
    float badgeSize = 34.0f;
    float badgeY = (bounds.getHeight() - badgeSize) * 0.5f;

    if (instrumentIcon.isValid())
    {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImage(instrumentIcon, juce::Rectangle<float>(badgeX, badgeY, badgeSize, badgeSize));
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

    int leftOffset = 220;

    int tabW = 90;
    int spacing = 10;
    int totalTabsW = (int)tabButtons.size() * tabW + (int)std::max(0, (int)tabButtons.size() - 1) * spacing;
    int tabStartX = std::max(leftOffset, (getWidth() - totalTabsW) / 2);

    for (int i = 0; i < (int)tabButtons.size(); ++i)
    {
        tabButtons[(size_t)i]->setBounds(tabStartX + i * (tabW + spacing), y, tabW, btnH);
    }
}

} // namespace GuitarFixUI
