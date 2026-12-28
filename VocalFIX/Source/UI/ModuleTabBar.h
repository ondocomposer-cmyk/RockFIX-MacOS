#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"

namespace VocalFixUI
{

class ModuleTabBar : public juce::Component
{
public:
    ModuleTabBar();
    ~ModuleTabBar() override;

    void setActiveTab(int tabIndex);
    int getActiveTab() const noexcept { return activeTab; }

    void setVocalMode(int modeIndex);
    void setLanguage(int langIndex);

    std::function<void(int tabIndex)> onTabChanged;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    UnifiedTabLookAndFeel tabLaf;
    juce::OwnedArray<juce::TextButton> tabButtons;

    int activeTab { 0 };
    int currentMode { 0 };
    int currentLanguage { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ModuleTabBar)
};

} // namespace VocalFixUI
