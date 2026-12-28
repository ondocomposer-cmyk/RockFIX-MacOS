#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include <vector>
#include <functional>

namespace GuitarFixUI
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

    std::function<void(int tabIndex)> onTabChanged;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    int currentSlot = 0;
    int currentTab = 0;

    juce::String instrumentName = "BASS";
    juce::Image instrumentIcon;

    UnifiedTabLookAndFeel tabLaf;
    std::vector<std::unique_ptr<juce::TextButton>> tabButtons;

    void updateTabToggles();
    void loadIconForSlot(int slotIndex);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModuleTabBar)
};

} // namespace GuitarFixUI
