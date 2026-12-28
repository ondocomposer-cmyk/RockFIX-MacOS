#include "PlaceholderView.h"
#include "../Common/Localization.h"

namespace MasterFixUI
{

PlaceholderView::PlaceholderView(const juce::String& moduleName)
    : moduleTitle(moduleName)
{
}

void PlaceholderView::setModuleName(const juce::String& name)
{
    moduleTitle = name;
    repaint();
}

void PlaceholderView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced(8.0f);
    const bool isEn = AsanovSound::Localization::isEnglish();

    // Dark Panel
    juce::ColourGradient grad(juce::Colour(0xff212429), bounds.getCentreX(), bounds.getY(),
                             juce::Colour(0xff181a1e), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(bounds, 10.0f);

    g.setColour(juce::Colour(0xff30333a));
    g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.0f);

    // Title & Info
    g.setFont(getUnifiedFont(16.0f, true));
    g.setColour(Colors::neonCyan);
    g.drawFittedText(moduleTitle + (isEn ? " MODULE" : MASTERFIX_STR(" МОДУЛЬ")),
                     juce::Rectangle<int>(bounds.getX(), bounds.getCentreY() - 30, bounds.getWidth(), 24),
                     juce::Justification::centred, 1);

    g.setFont(getUnifiedFont(12.0f, false));
    g.setColour(Colors::textMuted);
    juce::String desc = isEn ? "Mastering DSP processing engine is reserved and active in master chain."
                             : MASTERFIX_STR("Алгоритмы мастеринга активны в мастер-цепи плагина.");
    g.drawFittedText(desc, juce::Rectangle<int>(bounds.getX(), bounds.getCentreY(), bounds.getWidth(), 20),
                     juce::Justification::centred, 1);
}

} // namespace MasterFixUI
