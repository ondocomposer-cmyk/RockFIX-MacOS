#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DesignSystem.h"

namespace MasterFixUI
{

class PlaceholderView : public juce::Component
{
public:
    PlaceholderView(const juce::String& moduleName);
    ~PlaceholderView() override = default;

    void setModuleName(const juce::String& name);
    void paint(juce::Graphics&) override;

private:
    juce::String moduleTitle;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PlaceholderView)
};

} // namespace MasterFixUI
