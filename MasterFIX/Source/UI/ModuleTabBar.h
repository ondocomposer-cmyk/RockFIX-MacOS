#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"
#include <functional>
#include <vector>

namespace MasterFixUI
{

class ModuleTabBar : public juce::Component
{
public:
    ModuleTabBar();
    ~ModuleTabBar() override;

    std::function<void(int tabIndex)> onTabChanged;

    void setActiveTab(int tabIndex);
    int getActiveTab() const noexcept { return currentTab; }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    UnifiedTabLookAndFeel tabLaf;
    std::vector<std::unique_ptr<juce::TextButton>> tabs;
    int currentTab = 0;
    juce::Image masterIcon;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModuleTabBar)
};

} // namespace MasterFixUI
