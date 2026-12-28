#include "ModuleTabBar.h"
#include "../Common/DrumIconImages.h"

namespace DrumFixUI
{

ModuleTabBar::ModuleTabBar()
{
    loadIconForSlot(0);

    const juce::String tomLabels[4] = {
        DRUMFIX_STR("Малый том / High Tom"),
        DRUMFIX_STR("Средний том / Mid Tom"),
        DRUMFIX_STR("Напольный том 1 / Floor Tom 1"),
        DRUMFIX_STR("Напольный том 2 / Floor Tom 2")
    };

    for (int i = 0; i < 4; ++i)
    {
        tomButtons[(size_t)i] = std::make_unique<juce::TextButton>(tomLabels[i]);
        tomButtons[(size_t)i]->setLookAndFeel(&tabLaf);
        tomButtons[(size_t)i]->setClickingTogglesState(false);
        tomButtons[(size_t)i]->onClick = [this, i]()
        {
            setActiveTom(i);
            if (onTomChanged) onTomChanged(i);
        };
        addChildComponent(*tomButtons[(size_t)i]);
    }
}

ModuleTabBar::~ModuleTabBar()
{
    for (auto& btn : tabButtons)
        btn->setLookAndFeel(nullptr);

    for (auto& btn : tomButtons)
        btn->setLookAndFeel(nullptr);
}

void ModuleTabBar::loadIconForSlot(int slotIndex)
{
    juce::File iconDir("F:\\RockFIX\\DrumFIX\\Source\\Resources\\Icons");
    if (!iconDir.exists())
        iconDir = juce::File("D:\\impact\\DrumFIX\\Source\\Resources\\Icons");

    const juce::String iconFiles[7] = {
        "kick.png", "snare.png", "toms.png", "hihat.png", "overheads.png", "room.png", "drumbus.png"
    };

    if (slotIndex >= 0 && slotIndex < 7)
    {
        juce::File f = iconDir.getChildFile(iconFiles[slotIndex]);
        if (f.existsAsFile())
        {
            instrumentIcon = juce::ImageFileFormat::loadFrom(f);
            if (instrumentIcon.isValid())
                return;
        }

        switch (slotIndex)
        {
            case 0: instrumentIcon = DrumIconImages::get_kick(); break;
            case 1: instrumentIcon = DrumIconImages::get_snare(); break;
            case 2: instrumentIcon = DrumIconImages::get_toms(); break;
            case 3: instrumentIcon = DrumIconImages::get_hihat(); break;
            case 4: instrumentIcon = DrumIconImages::get_overheads(); break;
            case 5: instrumentIcon = DrumIconImages::get_room(); break;
            case 6: instrumentIcon = DrumIconImages::get_drumbus(); break;
            default: break;
        }
    }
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

void ModuleTabBar::setShowTomSelector(bool show)
{
    showToms = show;
    for (auto& btn : tomButtons)
        btn->setVisible(show);
    resized();
}

void ModuleTabBar::setActiveTom(int tomIndex)
{
    currentTom = tomIndex;
    updateTomToggles();
    repaint();
}

void ModuleTabBar::updateTomToggles()
{
    for (int i = 0; i < 4; ++i)
        tomButtons[(size_t)i]->setToggleState(i == currentTom, juce::dontSendNotification);
}

void ModuleTabBar::setLanguage(int langIndex)
{
    const juce::String tomLabelsRu[4] = {
        DRUMFIX_STR("Малый том"),
        DRUMFIX_STR("Средний том"),
        DRUMFIX_STR("Напольный том 1"),
        DRUMFIX_STR("Напольный том 2")
    };
    const juce::String tomLabelsEn[4] = {
        "High Tom",
        "Mid Tom",
        "Floor Tom 1",
        "Floor Tom 2"
    };

    for (int i = 0; i < 4; ++i)
    {
        if (tomButtons[(size_t)i])
            tomButtons[(size_t)i]->setButtonText(langIndex == 0 ? tomLabelsRu[i] : tomLabelsEn[i]);
    }
    repaint();
}

void ModuleTabBar::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark slate background
    g.setColour(juce::Colour(0xff181d24));
    g.fillRect(bounds);

    // Instrument Name on left enlarged by 20% (from 18pt to 22pt)
    g.setFont(getUnifiedFont(22.0f, true));
    g.setColour(juce::Colour(0xffdbe2ea));
    float nameW = g.getCurrentFont().getStringWidthFloat(instrumentName);
    float nameX = 16.0f;
    g.drawText(instrumentName, (int)nameX, 0, (int)nameW + 6, getHeight(), juce::Justification::centredLeft);

    // Left Instrument Badge without circular outline, enlarged by 20% (from 28px to 34px)
    float badgeX = nameX + nameW + 12.0f;
    float badgeSize = 34.0f;
    float badgeY = (bounds.getHeight() - badgeSize) * 0.5f;

    if (instrumentIcon.isValid())
    {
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

    int leftOffset = 200;

    if (showToms)
    {
        // Draw Tom selector buttons
        int tomW = 124;
        int spacing = 6;
        for (int i = 0; i < 4; ++i)
        {
            tomButtons[(size_t)i]->setBounds(leftOffset + i * (tomW + spacing), y, tomW, btnH);
        }
        leftOffset += 4 * (tomW + spacing) + 16;
    }

    // Tab buttons centered horizontally across the tab bar
    int tabW = 84;
    int spacing = 10;
    int totalTabsW = (int)tabButtons.size() * tabW + (int)std::max(0, (int)tabButtons.size() - 1) * spacing;
    int tabStartX = std::max(leftOffset, (getWidth() - totalTabsW) / 2);

    for (int i = 0; i < (int)tabButtons.size(); ++i)
    {
        tabButtons[(size_t)i]->setBounds(tabStartX + i * (tabW + spacing), y, tabW, btnH);
    }
}

} // namespace DrumFixUI
