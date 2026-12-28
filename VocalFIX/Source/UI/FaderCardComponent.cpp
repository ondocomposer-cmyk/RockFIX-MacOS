#include "FaderCardComponent.h"

namespace VocalFixUI
{

FaderCardComponent::FaderCardComponent(const juce::String& titleText,
                                       const juce::String& subtitleText,
                                       juce::Colour accentCol,
                                       bool showGR)
    : title(titleText)
    , subtitle(subtitleText)
    , accentColor(accentCol)
    , showGRMeter(showGR)
    , faderLaf(accentCol)
{
    slider.setSliderStyle(juce::Slider::LinearVertical);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setLookAndFeel(&faderLaf);
    slider.addListener(this);
    slider.onValueChange = [this]() { repaint(); };
    addAndMakeVisible(slider);
    addMouseListener(this, true);
}

FaderCardComponent::~FaderCardComponent()
{
    removeMouseListener(this);
    onHoverChanged = nullptr;
    onValueChanged = nullptr;
    slider.removeListener(this);
    attachment.reset();
    slider.setLookAndFeel(nullptr);
}

void FaderCardComponent::setTitle(const juce::String& newTitle)
{
    title = newTitle;
    repaint();
}

void FaderCardComponent::setSubtitle(const juce::String& newSubtitle)
{
    subtitle = newSubtitle;
    repaint();
}

void FaderCardComponent::setAccentColor(juce::Colour newColor)
{
    accentColor = newColor;
    faderLaf.setAccentColor(newColor);
    repaint();
}

void FaderCardComponent::setGainReduction(float grDb)
{
    currentGR = grDb;
    if (showGRMeter)
        repaint();
}

void FaderCardComponent::attachToParameter(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID)
{
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramID, slider);
    if (auto* param = apvts.getParameter(paramID))
    {
        unitSuffix = param->label.trim();
        slider.textFromValueFunction = [param, u = unitSuffix](double value)
        {
            float norm = param->convertTo0to1((float)value);
            juce::String str = param->getText(norm, 16).trim();
            if (u.isNotEmpty() && !str.contains(u))
                str += " " + u;
            return str;
        };
    }
}

void FaderCardComponent::sliderValueChanged(juce::Slider* s)
{
    if (s == &slider)
    {
        if (onValueChanged)
            onValueChanged((float)slider.getValue());
        repaint();
    }
}

void FaderCardComponent::mouseEnter(const juce::MouseEvent&)
{
    if (!isCardHovered)
    {
        isCardHovered = true;
        if (onHoverChanged)
            onHoverChanged(true);
    }
}

void FaderCardComponent::mouseExit(const juce::MouseEvent&)
{
    if (isCardHovered && !isMouseOver(true))
    {
        isCardHovered = false;
        if (onHoverChanged)
            onHoverChanged(false);
    }
}

void FaderCardComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark Slate Card Gradient (100% DrumFIX Inheritance)
    juce::ColourGradient cardGrad(juce::Colour(0xff181d25), bounds.getCentreX(), bounds.getY(),
                                 juce::Colour(0xff12161c), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(cardGrad);
    g.fillRoundedRectangle(bounds, 10.0f);

    // Subtle Outer Border
    g.setColour(Colors::cardBorder);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.0f);

    // Top Glowing Accent Line (Centered, ~45% width, height 3.5px)
    float topW = bounds.getWidth() * 0.45f;
    float topX = bounds.getX() + (bounds.getWidth() - topW) * 0.5f;
    auto topAccent = juce::Rectangle<float>(topX, bounds.getY(), topW, 3.5f);

    g.setColour(accentColor.withAlpha(0.40f));
    g.fillRoundedRectangle(topAccent.expanded(1.0f, 1.0f), 2.0f);
    g.setColour(accentColor);
    g.fillRoundedRectangle(topAccent, 1.75f);

    // Title (Segoe UI Bold, 13.5pt, parameter color, max 2 lines wrapped, NO ellipses)
    juce::Rectangle<int> titleArea(6, 6, getWidth() - 12, 30);
    g.setFont(getUnifiedFont(13.5f, true));
    g.setColour(accentColor);
    g.drawFittedText(title, titleArea, juce::Justification::centred, 2, 0.7f);

    // Subtitle / Hint (multi-line fitted text, 2 lines max, clean text wrap)
    if (subtitle.isNotEmpty())
    {
        juce::Rectangle<int> subArea(6, 36, getWidth() - 12, 28);
        g.setFont(getUnifiedFont(11.5f, false));
        g.setColour(Colors::textMuted);
        g.drawFittedText(subtitle, subArea, juce::Justification::centred, 2, 0.7f);
    }

    // Value Readout below slider in recessed dark pill matching DrumFIX
    juce::Rectangle<int> valueArea(6, getHeight() - 28, getWidth() - 12, 22);
    int pillW = std::min(getWidth() - 16, 80);
    float pillX = (float)(getWidth() - pillW) * 0.5f;
    auto valBox = juce::Rectangle<float>(pillX, (float)valueArea.getY(), (float)pillW, 20.0f);

    g.setColour(juce::Colour(0xff0b0e12));
    g.fillRoundedRectangle(valBox, 4.0f);
    g.setColour(juce::Colour(0xff1f2732));
    g.drawRoundedRectangle(valBox, 4.0f, 1.0f);

    juce::String valStr = slider.getTextFromValue(slider.getValue()).trim();
    if (valStr.isEmpty() || valStr.length() > 14)
    {
        valStr = juce::String(slider.getValue(), 1);
        if (unitSuffix.isNotEmpty())
            valStr += " " + unitSuffix;
        else if (slider.getMaximum() <= 24.0 && slider.getMinimum() <= 0.0)
            valStr += " dB";
        else if (slider.getMaximum() <= 100.0)
            valStr += " %";
    }
    else if (unitSuffix.isNotEmpty() && !valStr.contains(unitSuffix))
    {
        valStr += " " + unitSuffix;
    }

    g.setFont(getUnifiedFont(13.5f, true));
    g.setColour(juce::Colour(0xffcbd5e1));
    g.drawFittedText(valStr, valBox.toNearestInt(), juce::Justification::centred, 1, 0.7f);

    // Gain Reduction Meter
    if (showGRMeter)
    {
        float grX = (float)slider.getRight() + 4.0f;
        float grY = (float)slider.getY() + 10.0f;
        float grW = 8.0f;
        float grH = (float)slider.getHeight() - 20.0f;

        g.setColour(juce::Colour(0xff0c0f13));
        g.fillRoundedRectangle(grX, grY, grW, grH, 2.0f);

        // Draw meter scale ticks (0 to -6dB)
        g.setColour(Colors::textMuted);
        g.setFont(getUnifiedFont(9.0f, false));
        const int grSteps[] = { 0, -1, -2, -3, -4, -5, -6 };
        for (int step : grSteps)
        {
            float norm = (float)(-step) / 6.0f;
            float tickY = grY + norm * grH;
            g.drawText(juce::String(step), (int)grX + 11, (int)tickY - 5, 14, 10, juce::Justification::left);
        }

        // Draw active reduction bar
        float normGR = juce::jlimit(0.0f, 1.0f, currentGR / 6.0f);
        if (normGR > 0.01f)
        {
            float barH = normGR * grH;
            g.setColour(Colors::accentRed);
            g.fillRoundedRectangle(grX, grY, grW, barH, 2.0f);
        }
    }
}

void FaderCardComponent::resized()
{
    int topOffset = subtitle.isNotEmpty() ? 66 : 38;
    int bottomOffset = 30;
    int sliderH = getHeight() - topOffset - bottomOffset;

    if (showGRMeter)
    {
        int sliderW = getWidth() - 36;
        slider.setBounds(10, topOffset, sliderW, sliderH);
    }
    else
    {
        int sliderW = getWidth() - 16;
        slider.setBounds(8, topOffset, sliderW, sliderH);
    }
}

} // namespace VocalFixUI
