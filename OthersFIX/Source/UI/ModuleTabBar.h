#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"

namespace OthersFixUI
{

class ModuleTabBar : public juce::Component
{
public:
    ModuleTabBar();
    ~ModuleTabBar() override;

    void setActiveTab(int tabIndex);
    int getActiveTab() const noexcept { return activeTab; }

    void setStylePreset(int presetIndex);
    void setLanguage(int langIndex);

    std::function<void(int tabIndex)> onTabChanged;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    UnifiedTabLookAndFeel tabLaf;
    juce::OwnedArray<juce::TextButton> tabButtons;

    int activeTab { 0 };
    int currentPreset { 0 };
    int currentLanguage { 0 };

    void loadIcon();
    juce::Image currentIcon;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModuleTabBar)
};

} // namespace OthersFixUI
