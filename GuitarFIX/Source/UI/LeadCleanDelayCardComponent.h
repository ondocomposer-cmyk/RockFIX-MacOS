#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

// ==============================================================================
// SpaceToggleButton: Sleek Vector Toggle Switch with Glowing LED Indicator
// ==============================================================================
class SpaceToggleButton : public juce::Button
{
public:
    explicit SpaceToggleButton(const juce::String& name = "space_toggle", juce::Colour ledCol = Colors::neonCyan)
        : juce::Button(name), ledColor(ledCol)
    {
        setClickingTogglesState(true);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void setLabels(const juce::String& onEn, const juce::String& offEn,
                   const juce::String& onRu, const juce::String& offRu,
                   const juce::String& badge = "")
    {
        labelOnEn = onEn;
        labelOffEn = offEn;
        labelOnRu = onRu;
        labelOffRu = offRu;
        badgeText = badge;
        repaint();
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

            g.setColour(ledColor);
            g.drawRoundedRectangle(bounds, corner, 1.3f);

            g.setColour(ledColor.withAlpha(0.20f));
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
        const float dotSize = 7.0f;
        const float dotX = bounds.getX() + 9.0f;
        const float dotY = bounds.getCentreY() - dotSize * 0.5f;

        g.setColour(isToggled ? ledColor : juce::Colour(0xff2e3a4b));
        g.fillEllipse(dotX, dotY, dotSize, dotSize);

        if (isToggled)
        {
            g.setColour(ledColor.withAlpha(0.50f));
            g.drawEllipse(dotX - 2.0f, dotY - 2.0f, dotSize + 4.0f, dotSize + 4.0f, 1.2f);
        }

        // Status text: ON / OFF
        juce::String statusText = isToggled
            ? (isEn ? labelOnEn  : labelOnRu)
            : (isEn ? labelOffEn : labelOffRu);

        auto textRect = bounds.withTrimmedLeft(20.0f).withTrimmedRight(badgeText.isNotEmpty() ? 52.0f : 4.0f);
        g.setFont(getUnifiedFont(10.5f, true));
        g.setColour(isToggled ? Colors::mintWhite : Colors::textMuted);
        g.drawFittedText(statusText, textRect.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);

        // Optional right-aligned badge (e.g. "1/8·1/4" or "-15 dB")
        if (badgeText.isNotEmpty())
        {
            auto badgeRect = bounds.removeFromRight(50.0f).reduced(2.0f, 3.0f);
            g.setColour(isToggled ? ledColor.withAlpha(0.18f) : juce::Colour(0x10ffffff));
            g.fillRoundedRectangle(badgeRect, 3.0f);
            g.setFont(getUnifiedFont(9.0f, true));
            g.setColour(isToggled ? ledColor : Colors::textMuted.withAlpha(0.7f));
            g.drawFittedText(badgeText, badgeRect.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
    }

private:
    juce::Colour ledColor;
    juce::String labelOnEn  { "ON" };
    juce::String labelOffEn { "OFF" };
    juce::String labelOnRu  { "ВКЛ" };
    juce::String labelOffRu { "ВЫКЛ" };
    juce::String badgeText;
    int currentLang = 0;
};

// ==============================================================================
// LeadCleanDelayCardComponent: Dedicated Macro Card for Solo Ping-Pong Delay & MasterFIX Reverb
// ==============================================================================
class LeadCleanDelayCardComponent : public juce::Component,
                                    public juce::Slider::Listener,
                                    public juce::Button::Listener
{
public:
    explicit LeadCleanDelayCardComponent(juce::Colour accentCol = Colors::neonCyan)
        : accentColor(accentCol)
        , delayToggleBtn("delay_toggle", Colors::neonCyan)
        , reverbToggleBtn("reverb_toggle", Colors::accentAmber)
        , duckToggleBtn("duck_toggle", Colors::accentGreen)
        , faderLaf(accentCol)
    {
        // 1. Ping-Pong Delay Toggle Button
        delayToggleBtn.addListener(this);
        delayToggleBtn.onClick = [this]() {
            updateFaderAppearance();
            repaint();
        };
        addAndMakeVisible(delayToggleBtn);

        // 2. MasterFIX Long Plate Reverb Send Toggle Button
        reverbToggleBtn.addListener(this);
        reverbToggleBtn.onClick = [this]() {
            repaint();
        };
        addAndMakeVisible(reverbToggleBtn);

        // 3. Auto-Duck FX Toggle Button (Hidden from UI, permanently enabled by default)
        duckToggleBtn.setClickingTogglesState(true);
        duckToggleBtn.setToggleState(true, juce::dontSendNotification);
        duckToggleBtn.addListener(this);
        duckToggleBtn.onClick = [this]() {
            repaint();
        };
        addChildComponent(duckToggleBtn);
        duckToggleBtn.setVisible(false);

        // 4. Mix Slider
        slider.setSliderStyle(juce::Slider::LinearVertical);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider.setLookAndFeel(&faderLaf);
        slider.addListener(this);
        slider.onValueChange = [this]() { repaint(); };
        addAndMakeVisible(slider);

        updateTexts();
    }

    ~LeadCleanDelayCardComponent() override
    {
        slider.removeListener(this);
        delayToggleBtn.removeListener(this);
        reverbToggleBtn.removeListener(this);
        duckToggleBtn.removeListener(this);
        delaySliderAttachment.reset();
        delayButtonAttachment.reset();
        reverbButtonAttachment.reset();
        duckButtonAttachment.reset();
        slider.setLookAndFeel(nullptr);
    }

    void setReverbBadge(const juce::String& badge)
    {
        reverbBadge = badge;
        updateTexts();
        repaint();
    }

    void attachToParameters(juce::AudioProcessorValueTreeState& apvts,
                            const juce::String& delayEnableParamID,
                            const juce::String& delayMixParamID,
                            const juce::String& reverbSendParamID,
                            const juce::String& duckParamID = "")
    {
        delayButtonAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            apvts, delayEnableParamID, delayToggleBtn);

        reverbButtonAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            apvts, reverbSendParamID, reverbToggleBtn);

        delaySliderAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            apvts, delayMixParamID, slider);

        if (duckParamID.isNotEmpty())
        {
            duckButtonAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                apvts, duckParamID, duckToggleBtn);

            // Auto-duck is permanently enabled by default
            if (auto* param = apvts.getParameter(duckParamID))
            {
                if (param->getValue() < 0.5f)
                    param->setValueNotifyingHost(1.0f);
            }
        }

        if (auto* param = apvts.getParameter(delayMixParamID))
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
        delayToggleBtn.setLanguage(langIndex);
        reverbToggleBtn.setLanguage(langIndex);
        duckToggleBtn.setLanguage(langIndex);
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
        if (b == &delayToggleBtn)
        {
            updateFaderAppearance();
            repaint();
        }
        else if (b == &reverbToggleBtn || b == &duckToggleBtn)
        {
            repaint();
        }
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat();
        const bool isDelayToggled = delayToggleBtn.getToggleState();
        const bool isReverbToggled = reverbToggleBtn.getToggleState();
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
        float topW = bounds.getWidth() * 0.50f;
        float topX = bounds.getX() + (bounds.getWidth() - topW) * 0.5f;
        auto topAccent = juce::Rectangle<float>(topX, bounds.getY(), topW, 3.5f);

        juce::Colour effectiveAccent = (isDelayToggled || isReverbToggled) ? accentColor : Colors::textMuted.withAlpha(0.5f);
        g.setColour(effectiveAccent.withAlpha(0.40f));
        g.fillRoundedRectangle(topAccent.expanded(1.0f, 1.0f), 2.0f);
        g.setColour(effectiveAccent);
        g.fillRoundedRectangle(topAccent, 1.75f);

        // Title (Segoe UI Bold, 13.0pt, parameter color)
        juce::Rectangle<int> titleArea(6, 6, getWidth() - 12, 24);
        g.setFont(getUnifiedFont(13.0f, true));
        g.setColour((isDelayToggled || isReverbToggled) ? accentColor : Colors::mintWhite.withAlpha(0.70f));
        g.drawFittedText(title, titleArea, juce::Justification::centred, 1, 0.7f);

        // Subtitle / Hint
        juce::Rectangle<int> subArea(6, 28, getWidth() - 12, 16);
        g.setFont(getUnifiedFont(10.5f, false));
        g.setColour(Colors::textMuted);
        g.drawFittedText(subtitle, subArea, juce::Justification::centred, 1, 0.7f);

        // Value Readout below slider in recessed dark pill
        juce::Rectangle<int> valueArea(6, getHeight() - 34, getWidth() - 12, 22);
        int pillW = std::min(getWidth() - 24, 88);
        float pillX = (float)(getWidth() - pillW) * 0.5f;
        auto valBox = juce::Rectangle<float>(pillX, (float)valueArea.getY(), (float)pillW, 20.0f);

        g.setColour(juce::Colour(0xff0b0e12));
        g.fillRoundedRectangle(valBox, 4.0f);
        g.setColour(juce::Colour(0xff1f2732));
        g.drawRoundedRectangle(valBox, 4.0f, 1.0f);

        juce::String valStr;
        if (!isDelayToggled)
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

        g.setFont(getUnifiedFont(12.0f, true));
        g.drawFittedText(valStr, valBox.toNearestInt(), juce::Justification::centred, 1, 0.7f);
    }

    void resized() override
    {
        const int cardW = getWidth();
        const int btnW = cardW - 20;
        const int btnX = 10;
        const int btnH = 26;
        const int btnGap = 6;

        // Button 1: Delay
        delayToggleBtn.setBounds(btnX, 48, btnW, btnH);

        // Button 2: Reverb
        reverbToggleBtn.setBounds(btnX, 48 + (btnH + btnGap), btnW, btnH);

        // Button 3: Auto-Duck (Hidden from UI, permanently enabled)
        duckToggleBtn.setVisible(false);

        // Vertical Fader between toggle buttons and bottom readout (spacious travel)
        const int topOffset = 48 + (btnH + btnGap) * 2 + 10;
        const int bottomOffset = 38;
        const int sliderH = getHeight() - topOffset - bottomOffset;
        const int sliderW = cardW - 16;
        slider.setBounds(8, topOffset, sliderW, sliderH);
    }

    juce::Slider& getSlider() noexcept { return slider; }
    juce::Button& getDelayToggleButton() noexcept { return delayToggleBtn; }
    juce::Button& getReverbToggleButton() noexcept { return reverbToggleBtn; }
    juce::Button& getDuckToggleButton() noexcept { return duckToggleBtn; }

private:
    void updateFaderAppearance()
    {
        const bool isToggled = delayToggleBtn.getToggleState();
        slider.setEnabled(isToggled);
        faderLaf.setAccentColor(isToggled ? accentColor : Colors::textMuted.withAlpha(0.4f));
    }

    void updateTexts()
    {
        const bool isEn = (currentLang == 1);
        title    = isEn ? "SPACE & DELAY" : GUITARFIX_STR("ПРОСТРАНСТВО И ДИЛЭЙ");
        subtitle = isEn ? "1/8 L / 1/4 R | MasterFIX" : GUITARFIX_STR("1/8 L / 1/4 R | MasterFIX");

        delayToggleBtn.setLabels(
            "DELAY: ON", "DELAY: OFF",
            GUITARFIX_STR("ДИЛЭЙ: ВКЛ"), GUITARFIX_STR("ДИЛЭЙ: ВЫКЛ"),
            "1/8 - 1/4"
        );

        reverbToggleBtn.setLabels(
            "REVERB: ON", "REVERB: OFF",
            GUITARFIX_STR("РЕВЕР: ВКЛ"), GUITARFIX_STR("РЕВЕР: ВЫКЛ"),
            reverbBadge.isNotEmpty() ? reverbBadge : "-15 dB"
        );

        duckToggleBtn.setLabels(
            "DUCK: ON", "DUCK: OFF",
            GUITARFIX_STR("ДАКИНГ: ВКЛ"), GUITARFIX_STR("ДАКИНГ: ВЫКЛ"),
            "-4 dB"
        );

        infoNote = isEn
            ? "1/8 L / 1/4 R tempo delay + send to MasterFIX Long Plate with intelligent -4 dB auto-ducking."
            : GUITARFIX_STR("1/8 L / 1/4 R темповый дилэй + посыл в Long Plate MasterFIX с умным авто-дакингом -4 дБ.");
    }

    juce::String title;
    juce::String subtitle;
    juce::String infoNote;
    juce::String reverbBadge;
    juce::Colour accentColor;
    juce::String unitSuffix = "%";
    int currentLang = 0;

    SpaceToggleButton delayToggleBtn;
    SpaceToggleButton reverbToggleBtn;
    SpaceToggleButton duckToggleBtn;
    UnifiedFaderLookAndFeel faderLaf;
    juce::Slider slider;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> delayButtonAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> reverbButtonAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> duckButtonAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> delaySliderAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LeadCleanDelayCardComponent)
};

} // namespace GuitarFixUI
