#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include <vector>
#include <functional>

namespace DrumFixUI
{

class ModuleTabBar : public juce::Component
{
public:
    ModuleTabBar();
    ~ModuleTabBar() override;

    void setInstrument(int slotIndex, const juce::String& name);
    void setTabs(const juce::StringArray& tabNames, int activeTab = 0);
    void setActiveTab(int tabIndex);
    int getActiveTab() const noexcept { return currentTab; }

    void setShowTomSelector(bool show);
    void setActiveTom(int tomIndex);
    int getActiveTom() const noexcept { return currentTom; }
    void setLanguage(int langIndex);

    std::function<void(int tabIndex)> onTabChanged;
    std::function<void(int tomIndex)> onTomChanged;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    int currentSlot = 0;
    int currentTab = 0;
    int currentTom = 0;
    bool showToms = false;

    juce::String instrumentName = "KICK";
    juce::Image instrumentIcon;

    UnifiedTabLookAndFeel tabLaf;
    std::vector<std::unique_ptr<juce::TextButton>> tabButtons;

    // Sub-tom selection buttons (High, Mid, Floor 1, Floor 2)
    std::array<std::unique_ptr<juce::TextButton>, 4> tomButtons;

    void updateTabToggles();
    void updateTomToggles();
    void loadIconForSlot(int slotIndex);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModuleTabBar)
};

} // namespace DrumFixUI
