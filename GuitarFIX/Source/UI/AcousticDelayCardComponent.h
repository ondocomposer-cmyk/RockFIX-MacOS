#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

// ==============================================================================
// DelayToggleButton: Sleek Vector Toggle Switch with Glowing LED Indicator
// ==============================================================================
class DelayToggleButton : public juce::Button
{
public:
    explicit DelayToggleButton(const juce::String& name = "delay_toggle")
        : juce::Button(name)
    {
        setClickingTogglesState(true);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void setLanguage(int langIndex)
    {
        currentLang = langIndex;
        repaint();
    }

    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        (void)shouldDrawButtonAsDown;
        auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        const bool isToggled = getToggleState();
        const float corner = 5.0f;
        const bool isEn = (currentLang == 1);

        if (isToggled)
        {
            // Active ON state
            juce::ColourGradient grad(juce::Colour(0xff182c38), bounds.getX(), bounds.getY(),
                                      juce::Colour(0xff0d1720), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(bounds, corner);

            g.setColour(Colors::neonCyan);
            g.drawRoundedRectangle(bounds, corner, 1.3f);

            g.setColour(Colors::neonCyan.withAlpha(0.20f));
            g.drawRoundedRectangle(bounds.expanded(1.0f), corner + 1.0f, 1.0f);
        }
        else
        {
            // Inactive OFF state
            juce::Colour bg = shouldDrawButtonAsHighlighted ? juce::Colour(0xff1a212c) : juce::Colour(0xff11151c);
            g.setColour(bg);
            g.fillRoundedRectangle(bounds, corner);

            g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0xff3a485c) : juce::Colour(0xff222a36));
            g.drawRoundedRectangle(bounds, corner, 1.0f);
        }

        // Status LED Dot
        const float dotSize = 7.5f;
        const float dotX = bounds.getX() + 10.0f;
        const float dotY = bounds.getCentreY() - dotSize * 0.5f;

        g.setColour(isToggled ? Colors::neonCyan : juce::Colour(0xff2e3a4b));
        g.fillEllipse(dotX, dotY, dotSize, dotSize);

        if (isToggled)
        {
            g.setColour(Colors::neonCyan.withAlpha(0.50f));
            g.drawEllipse(dotX - 2.0f, dotY - 2.0f, dotSize + 4.0f, dotSize + 4.0f, 1.2f);
        }

        // Status text: ON / OFF
        juce::String statusText = isToggled
            ? (isEn ? "DELAY: ON"  : GUITARFIX_STR("ДИЛЭЙ: ВКЛ"))
            : (isEn ? "DELAY: OFF" : GUITARFIX_STR("ДИЛЭЙ: ВЫКЛ"));

        auto textRect = bounds.withTrimmedLeft(24.0f).withTrimmedRight(6.0f);
        g.setFont(getUnifiedFont(11.0f, true));
        g.setColour(isToggled ? Colors::mintWhite : Colors::textMuted);
        g.drawFittedText(statusText, textRect.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }

private:
    int currentLang = 0;
};

// ==============================================================================
// AcousticDelayCardComponent: Dedicated Macro Card for 1/8 L / 1/4 R Ping-Pong Delay
// ==============================================================================
class AcousticDelayCardComponent : public juce::Component,
                                   public juce::Slider::Listener,
                                   public juce::Button::Listener
{
public:
    explicit AcousticDelayCardComponent(juce::Colour accentCol = Colors::neonCyan)
        : accentColor(accentCol)
        , faderLaf(accentCol)
    {
        // 1. Toggle Button
        toggleBtn.addListener(this);
        toggleBtn.onClick = [this]() {
            updateFaderAppearance();
            repaint();
        };
        addAndMakeVisible(toggleBtn);

        // 2. Mix Slider
        slider.setSliderStyle(juce::Slider::LinearVertical);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider.setLookAndFeel(&faderLaf);
        slider.addListener(this);
        slider.onValueChange = [this]() { repaint(); };
        addAndMakeVisible(slider);

        updateTexts();
    }

    ~AcousticDelayCardComponent() override
    {
        slider.removeListener(this);
        toggleBtn.removeListener(this);
        sliderAttachment.reset();
        buttonAttachment.reset();
        slider.setLookAndFeel(nullptr);
    }

    void attachToParameters(juce::AudioProcessorValueTreeState& apvts,
                            const juce::String& enableParamID,
                            const juce::String& mixParamID)
    {
        buttonAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            apvts, enableParamID, toggleBtn);

        sliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            apvts, mixParamID, slider);

        if (auto* param = apvts.getParameter(mixParamID))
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

        updateFaderAppearance();
    }

    void setLanguage(int langIndex)
    {
        currentLang = langIndex;
        toggleBtn.setLanguage(langIndex);
        updateTexts();
        repaint();
    }

    void sliderValueChanged(juce::Slider* s) override
    {
        if (s == &slider)
            repaint();
    }

    void buttonClicked(juce::Button* b) override
    {
        if (b == &toggleBtn)
        {
            updateFaderAppearance();
            repaint();
        }
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        const bool isToggled = toggleBtn.getToggleState();
        const bool isEn = (currentLang == 1);

        // Card Background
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

        juce::Colour effectiveAccent = isToggled ? accentColor : Colors::textMuted.withAlpha(0.5f);
        g.setColour(effectiveAccent.withAlpha(0.40f));
        g.fillRoundedRectangle(topAccent.expanded(1.0f, 1.0f), 2.0f);
        g.setColour(effectiveAccent);
        g.fillRoundedRectangle(topAccent, 1.75f);

        // Title (Segoe UI Bold, 13.0pt, parameter color)
        juce::Rectangle<int> titleArea(6, 6, getWidth() - 12, 28);
        g.setFont(getUnifiedFont(13.0f, true));
        g.setColour(isToggled ? accentColor : Colors::mintWhite.withAlpha(0.70f));
        g.drawFittedText(title, titleArea, juce::Justification::centred, 1, 0.7f);

        // Subtitle / Hint
        juce::Rectangle<int> subArea(6, 32, getWidth() - 12, 16);
        g.setFont(getUnifiedFont(11.0f, false));
        g.setColour(Colors::textMuted);
        g.drawFittedText(subtitle, subArea, juce::Justification::centred, 1, 0.7f);

        // Value Readout below slider in recessed dark pill
        juce::Rectangle<int> valueArea(6, getHeight() - 28, getWidth() - 12, 22);
        int pillW = std::min(getWidth() - 16, 76);
        float pillX = (float)(getWidth() - pillW) * 0.5f;
        auto valBox = juce::Rectangle<float>(pillX, (float)valueArea.getY(), (float)pillW, 20.0f);

        g.setColour(juce::Colour(0xff0b0e12));
        g.fillRoundedRectangle(valBox, 4.0f);
        g.setColour(juce::Colour(0xff1f2732));
        g.drawRoundedRectangle(valBox, 4.0f, 1.0f);

        juce::String valStr;
        if (!isToggled)
        {
            valStr = isEn ? "OFF" : GUITARFIX_STR("ВЫКЛ");
            g.setColour(Colors::textMuted);
        }
        else
        {
            valStr = slider.getTextFromValue(slider.getValue()).trim();
            if (valStr.isEmpty() || valStr.length() > 12)
                valStr = juce::String((int)std::round(slider.getValue())) + " %";
            else if (!valStr.contains("%"))
                valStr += " %";

            g.setColour(Colors::mintWhite);
        }

        g.setFont(getUnifiedFont(13.0f, true));
        g.drawFittedText(valStr, valBox.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }

    void resized() override
    {
        const int cardW = getWidth();

        // Toggle Button directly below header
        const int btnW = std::clamp(cardW - 24, 90, 136);
        const int btnX = (cardW - btnW) / 2;
        toggleBtn.setBounds(btnX, 52, btnW, 24);

        // Vertical Fader below toggle button
        const int topOffset = 82;
        const int bottomOffset = 30;
        const int sliderH = getHeight() - topOffset - bottomOffset;
        const int sliderW = cardW - 16;
        slider.setBounds(8, topOffset, sliderW, sliderH);
    }

    juce::Slider& getSlider() noexcept { return slider; }
    juce::Button& getToggleButton() noexcept { return toggleBtn; }

private:
    void updateFaderAppearance()
    {
        const bool isToggled = toggleBtn.getToggleState();
        slider.setEnabled(isToggled);
        faderLaf.setAccentColor(isToggled ? accentColor : Colors::textMuted.withAlpha(0.4f));
    }

    void updateTexts()
    {
        const bool isEn = (currentLang == 1);
        title    = isEn ? "PING-PONG DELAY" : GUITARFIX_STR("ПИНГ-ПОНГ ДИЛЭЙ");
        subtitle = isEn ? "1/8 L / 1/4 R Space" : GUITARFIX_STR("1/8 L / 1/4 R Стерео-пространство");
    }

    juce::String title;
    juce::String subtitle;
    juce::Colour accentColor;
    juce::String unitSuffix = "%";
    int currentLang = 0;

    DelayToggleButton toggleBtn;
    UnifiedFaderLookAndFeel faderLaf;
    juce::Slider slider;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AcousticDelayCardComponent)
};

} // namespace GuitarFixUI
