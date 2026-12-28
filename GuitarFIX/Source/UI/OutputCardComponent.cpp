#include "OutputCardComponent.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

OutputCardComponent::OutputCardComponent()
{
    slider.setSliderStyle(juce::Slider::LinearVertical);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.setLookAndFeel(&faderLaf);
    slider.onValueChange = [this]() { repaint(); };
    addAndMakeVisible(slider);

    startTimerHz(30);
}

OutputCardComponent::~OutputCardComponent()
{
    stopTimer();
    attachment.reset();
    slider.setLookAndFeel(nullptr);
}

void OutputCardComponent::setLevels(float leftPeak, float rightPeak)
{
    currentPeakL = leftPeak;
    currentPeakR = rightPeak;
    if (leftPeak > peakHoldL) peakHoldL = leftPeak;
    if (rightPeak > peakHoldR) peakHoldR = rightPeak;
}

void OutputCardComponent::timerCallback()
{
    peakHoldL = std::max(0.0f, peakHoldL - 0.03f);
    peakHoldR = std::max(0.0f, peakHoldR - 0.03f);
    currentPeakL = std::max(0.0f, currentPeakL - 0.05f);
    currentPeakR = std::max(0.0f, currentPeakR - 0.05f);
    repaint();
}

void OutputCardComponent::attachToParameter(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramID)
{
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramID, slider);
}

void OutputCardComponent::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark Slate Card Gradient
    juce::ColourGradient cardGrad(juce::Colour(0xff181d25), bounds.getCentreX(), bounds.getY(),
                                 juce::Colour(0xff12161c), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(cardGrad);
    g.fillRoundedRectangle(bounds, 10.0f);

    // Subtle Outer Border
    g.setColour(Colors::cardBorder);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.0f);

    // Top Glowing Accent Line
    float topW = bounds.getWidth() * 0.45f;
    float topX = bounds.getX() + (bounds.getWidth() - topW) * 0.5f;
    auto topAccent = juce::Rectangle<float>(topX, bounds.getY(), topW, 3.5f);

    g.setColour(Colors::neonCyan.withAlpha(0.40f));
    g.fillRoundedRectangle(topAccent.expanded(1.0f, 1.0f), 2.0f);
    g.setColour(Colors::neonCyan);
    g.fillRoundedRectangle(topAccent, 1.75f);

    const bool isEn = AsanovSound::Localization::isEnglish();

    // Top Category Header (Cyan, Segoe UI Bold, 13.5pt)
    g.setFont(getUnifiedFont(13.5f, true));
    g.setColour(Colors::neonCyan);
    g.drawFittedText(isEn ? "MASTER" : GUITARFIX_STR("МАСТЕР"), juce::Rectangle<int>(4, 9, getWidth() - 8, 20), juce::Justification::centred, 1);

    // Subtitle: ВЫХОД / OUTPUT (White, Segoe UI Bold, 15pt)
    g.setFont(getUnifiedFont(15.0f, true));
    g.setColour(juce::Colours::white);
    g.drawFittedText(isEn ? "OUTPUT" : GUITARFIX_STR("ВЫХОД"), juce::Rectangle<int>(4, 29, getWidth() - 8, 22), juce::Justification::centred, 1);

    // Reference Scale Marks: +12, 0, -inf
    float scaleX = (float)slider.getX() - 24.0f;
    g.setFont(getUnifiedFont(9.5f, true));
    g.setColour(Colors::accentGreen);
    g.drawText("+12", (int)scaleX, slider.getY() + 4, 22, 12, juce::Justification::right);
    g.setColour(Colors::textMuted);
    g.drawText("0", (int)scaleX, slider.getY() + (int)(slider.getHeight() * 0.17f), 22, 12, juce::Justification::right);
    g.drawText("-inf", (int)scaleX, slider.getBottom() - 14, 22, 12, juce::Justification::right);

    // Stereo Peak Meter Bars
    float meterX = (float)slider.getRight() + 6.0f;
    float meterY = (float)slider.getY() + 10.0f;
    float meterW = 4.0f;
    float meterH = (float)slider.getHeight() - 20.0f;

    // Left & Right meter grooves
    g.setColour(juce::Colour(0xff090c0f));
    g.fillRoundedRectangle(meterX, meterY, meterW, meterH, 2.0f);
    g.fillRoundedRectangle(meterX + meterW + 3.0f, meterY, meterW, meterH, 2.0f);

    // Active Peak Fills
    auto drawBar = [&](float x, float peakVal, float holdVal)
    {
        float norm = juce::jlimit(0.0f, 1.0f, peakVal);
        if (norm > 0.005f)
        {
            float barHeight = norm * meterH;
            float barY = (meterY + meterH) - barHeight;
            juce::Colour barCol = norm > 0.85f ? Colors::accentRed : (norm > 0.70f ? Colors::accentAmber : Colors::accentGreen);
            g.setColour(barCol);
            g.fillRoundedRectangle(x, barY, meterW, barHeight, 2.0f);
        }

        float holdNorm = juce::jlimit(0.0f, 1.0f, holdVal);
        if (holdNorm > 0.01f)
        {
            float dotY = (meterY + meterH) - holdNorm * meterH;
            g.setColour(juce::Colours::white);
            g.fillRect(x, dotY, meterW, 1.5f);
        }
    };

    drawBar(meterX, currentPeakL, peakHoldL);
    drawBar(meterX + meterW + 3.0f, currentPeakR, peakHoldR);

    // Value Readout below slider
    juce::Rectangle<int> valueArea(4, getHeight() - 28, getWidth() - 8, 22);
    g.setFont(getUnifiedFont(14.5f, true));
    g.setColour(juce::Colour(0xffcbd5e1));

    float val = (float)slider.getValue();
    juce::String valStr = (val <= -59.5f) ? "-inf dB" : (juce::String(val, 1) + " dB");
    g.drawFittedText(valStr, valueArea, juce::Justification::centred, 1, 0.7f);
}

void OutputCardComponent::resized()
{
    int topOffset = 58;
    int bottomOffset = 30;
    int sliderH = getHeight() - topOffset - bottomOffset;
    int sliderW = getWidth() - 50;
    slider.setBounds(26, topOffset, sliderW, sliderH);
}

} // namespace GuitarFixUI
