#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_graphics/juce_graphics.h>
#include <cmath>
#include "FaderKnobImageData.h"

#define VOCALFIX_STR(s) juce::String::fromUTF8(reinterpret_cast<const char*>(u8##s))

namespace VocalFixUI
{

namespace Colors
{
    // Backgrounds matching DrumFIX
    static const juce::Colour bgTop               { 0xff1c2128 };
    static const juce::Colour bgBottom            { 0xff13161c };
    static const juce::Colour cardBg              { 0xff161b22 };
    static const juce::Colour cardBorder          { 0xff242c37 };
    static const juce::Colour cardBorderGlow      { 0x3300e5ff };
    static const juce::Colour displayBg           { 0xff0b141b };
    static const juce::Colour displayGrid         { 0xff162835 };

    // Accents
    static const juce::Colour neonCyan            { 0xff00e5ff };
    static const juce::Colour cyanBright          { 0xff4efaf8 };
    static const juce::Colour mintWhite           { 0xffe8fff5 };
    static const juce::Colour textMuted           { 0xff8a94a6 };

    // Band / Parameter Specific Accents
    static const juce::Colour accentOrange        { 0xffe75a3c }; // HPF / Tape / Grit
    static const juce::Colour accentAmber         { 0xfff0a53b }; // Mud / Opto Comp / Delay
    static const juce::Colour accentGreen         { 0xff34d399 }; // Resonance / Gate / Feedback
    static const juce::Colour accentCyan          { 0xff00c8e6 }; // Presence / Clarity / De-Esser
    static const juce::Colour accentPurple        { 0xffa855f7 }; // Bite & Air / High Cut / Space
    static const juce::Colour accentRed           { 0xffff4d6d }; // Aggressive / VCA Punch / GR
    static const juce::Colour accentBlue          { 0xff3b82f6 }; // Sub / Badge
    static const juce::Colour accentYellow        { 0xffffcc00 }; // Info Accent / Bright
}

// Typography Helper
inline juce::Font getUnifiedFont(float sizePt = 14.5f, bool isBold = true)
{
#if JUCE_MAC
    return juce::Font("Helvetica Neue", sizePt, isBold ? juce::Font::bold : juce::Font::plain);
#else
    return juce::Font("Segoe UI", sizePt, isBold ? juce::Font::bold : juce::Font::plain);
#endif
}

inline juce::String toUpperUnicode(const juce::String& text)
{
    juce::String result;
    result.preallocateBytes(text.getNumBytesAsUTF8() + 4);
    for (auto c : text)
    {
        if (c >= 'a' && c <= 'z')
            result += (juce::juce_wchar)(c - 32);
        else if (c >= 0x0430 && c <= 0x044F) // а..я
            result += (juce::juce_wchar)(c - 0x20); // А..Я
        else if (c == 0x0451) // ё
            result += (juce::juce_wchar)0x0401; // Ё
        else
            result += c;
    }
    return result;
}

inline void drawSafeCenteredText(juce::Graphics& g,
                                const juce::String& text,
                                juce::Rectangle<int> bounds,
                                float sizePt = 14.5f,
                                juce::Colour color = Colors::mintWhite,
                                int maxLines = 2,
                                float minScale = 0.65f)
{
    g.setFont(getUnifiedFont(sizePt, true));
    g.setColour(color);
    g.drawFittedText(text, bounds, juce::Justification::centred, maxLines, minScale);
}

// Unified Fader & Slider LookAndFeel (100% DrumFIX Inheritance)
class UnifiedFaderLookAndFeel : public juce::LookAndFeel_V4
{
public:
    juce::Image knobImage;

    UnifiedFaderLookAndFeel(juce::Colour trackAccent = Colors::neonCyan)
        : accentColor(trackAccent)
    {
        knobImage = juce::ImageFileFormat::loadFrom(faderKnobPngData, faderKnobPngSize);
    }

    void setAccentColor(juce::Colour newColor) { accentColor = newColor; }

    const juce::Image& getKnobImage() const noexcept { return knobImage; }

    void drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float /*minSliderPos*/, float /*maxSliderPos*/,
                          const juce::Slider::SliderStyle style, juce::Slider& slider) override
    {
        if (style != juce::Slider::LinearVertical && style != juce::Slider::LinearBarVertical)
        {
            juce::LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, 0, 0, style, slider);
            return;
        }

        const float trackW = 8.0f;
        const float trackX = (float)x + ((float)width - trackW) * 0.5f;
        const float trackY = (float)y + 8.0f;
        const float trackH = (float)height - 16.0f;

        // Background groove
        g.setColour(juce::Colour(0xff090c0f));
        g.fillRoundedRectangle(trackX, trackY, trackW, trackH, 4.0f);

        // Groove border
        g.setColour(juce::Colour(0xff1d2530));
        g.drawRoundedRectangle(trackX, trackY, trackW, trackH, 4.0f, 1.0f);

        // Tick marks on sides (9 ticks)
        const int numTicks = 9;
        for (int i = 0; i < numTicks; ++i)
        {
            float ty = trackY + (trackH / (float)(numTicks - 1)) * (float)i;
            bool isCenter = (i == numTicks / 2);
            bool isBottom = (i == numTicks - 1);
            float tickLen = (isCenter || isBottom) ? 7.0f : 4.0f;
            juce::Colour tickCol = (isCenter || isBottom) ? juce::Colour(0x80cbd5e1) : juce::Colour(0x358a94a6);

            g.setColour(tickCol);
            g.fillRect(trackX - tickLen - 3.0f, ty, tickLen, 1.2f);
            g.fillRect(trackX + trackW + 3.0f, ty, tickLen, 1.2f);
        }

        // Active glowing track fill from bottom to sliderPos
        float clampedSliderPos = juce::jlimit(trackY, trackY + trackH, sliderPos);
        float fillHeight = (trackY + trackH) - clampedSliderPos;
        if (fillHeight > 0.5f)
        {
            juce::ColourGradient fillGrad(accentColor.withAlpha(0.95f), trackX + trackW * 0.5f, clampedSliderPos,
                                         accentColor.darker(0.35f).withAlpha(0.6f), trackX + trackW * 0.5f, trackY + trackH, false);
            g.setGradientFill(fillGrad);
            g.fillRoundedRectangle(trackX, clampedSliderPos, trackW, fillHeight, 4.0f);

            // Subtle glow bloom
            g.setColour(accentColor.withAlpha(0.28f));
            g.drawRoundedRectangle(trackX - 1.0f, clampedSliderPos - 1.0f, trackW + 2.0f, fillHeight + 2.0f, 4.5f, 1.8f);
        }

        // Metallic Handle Knob (Aspect ratio 132:80 ~ 1.65:1)
        const float knobW = juce::jmin(62.0f, (float)width - 2.0f);
        const float knobH = knobW / 1.65f;
        const float knobX = (float)x + ((float)width - knobW) * 0.5f;
        const float knobY = clampedSliderPos - knobH * 0.5f;

        // Drop shadow
        g.setColour(juce::Colour(0x70000000));
        g.fillRoundedRectangle(knobX + 1.0f, knobY + 3.0f, knobW - 2.0f, knobH - 2.0f, 6.0f);

        auto knobImg = getKnobImage();
        if (knobImg.isValid())
        {
            g.drawImage(knobImg, juce::Rectangle<float>(knobX, knobY, knobW, knobH));
        }
        else
        {
            juce::ColourGradient knobGrad(juce::Colour(0xff3a4654), knobX, knobY,
                                         juce::Colour(0xff1d232a), knobX, knobY + knobH, false);
            g.setGradientFill(knobGrad);
            g.fillRoundedRectangle(knobX, knobY, knobW, knobH, 5.0f);
            g.setColour(Colors::cyanBright);
            g.fillRoundedRectangle(knobX + 10.0f, knobY + knobH * 0.5f - 1.5f, knobW - 20.0f, 3.0f, 1.5f);
        }
    }

private:
    juce::Colour accentColor;
};

// Unified Tab Button LookAndFeel (100% DrumFIX Inheritance)
class UnifiedTabLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& /*backgroundColour*/,
                              bool isMouseOverButton, bool isButtonDown) override
    {
        auto bounds = button.getLocalBounds().toFloat();
        bool isToggled = button.getToggleState();

        if (isToggled)
        {
            // Active Tab: dark pressed slate bevel
            juce::ColourGradient grad(juce::Colour(0xff161c24), bounds.getCentreX(), bounds.getY(),
                                     juce::Colour(0xff0f141a), bounds.getCentreX(), bounds.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(bounds, 6.0f);

            // Inset border
            g.setColour(juce::Colour(0xff1f2a36));
            g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, 1.0f);

            // Glowing Bottom Accent Line (matching DrumFIX mockup: width ~65%, height 3.0px)
            float lineWidth = bounds.getWidth() * 0.65f;
            float lineX = bounds.getX() + (bounds.getWidth() - lineWidth) * 0.5f;
            auto bottomLine = juce::Rectangle<float>(lineX, bounds.getBottom() - 3.5f, lineWidth, 3.0f);

            g.setColour(Colors::neonCyan.withAlpha(0.45f));
            g.fillRoundedRectangle(bottomLine.expanded(1.0f, 1.0f), 2.0f);
            g.setColour(Colors::cyanBright);
            g.fillRoundedRectangle(bottomLine, 1.5f);
        }
        else
        {
            // Inactive Tab: dark raised slate pill
            juce::Colour fillTop = isMouseOverButton ? juce::Colour(0xff2d3644) : juce::Colour(0xff222934);
            juce::Colour fillBot = isMouseOverButton ? juce::Colour(0xff1e2530) : juce::Colour(0xff181f28);
            if (isButtonDown) { fillTop = juce::Colour(0xff151a22); fillBot = juce::Colour(0xff10151c); }

            juce::ColourGradient grad(fillTop, bounds.getCentreX(), bounds.getY(),
                                     fillBot, bounds.getCentreX(), bounds.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(bounds, 6.0f);

            // Border & top highlight
            g.setColour(juce::Colour(0x35ffffff));
            g.drawLine(bounds.getX() + 3.0f, bounds.getY() + 1.0f, bounds.getRight() - 3.0f, bounds.getY() + 1.0f, 1.0f);
            g.setColour(isMouseOverButton ? juce::Colour(0xff3b4857) : juce::Colour(0xff27323e));
            g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, 1.0f);
        }
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool isMouseOverButton, bool /*isButtonDown*/) override
    {
        auto bounds = button.getLocalBounds();
        bool isToggled = button.getToggleState();

        juce::Colour textCol = isToggled ? juce::Colours::white : (isMouseOverButton ? Colors::mintWhite : juce::Colour(0xff8a94a6));
        g.setFont(getUnifiedFont(14.0f, true));
        g.setColour(textCol);
        g.drawFittedText(button.getButtonText(), bounds, juce::Justification::centred, 1, 0.7f);
    }
};

// Unified Dropdown / ComboBox LookAndFeel (100% DrumFIX Inheritance)
class UnifiedComboBoxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawComboBox(juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                      int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                      juce::ComboBox& box) override
    {
        auto bounds = juce::Rectangle<int>(0, 0, width, height).toFloat();

        // Dark matte rounded box
        g.setColour(juce::Colour(0xff141920));
        g.fillRoundedRectangle(bounds, 5.0f);

        // Border
        g.setColour(box.hasKeyboardFocus(true) ? Colors::neonCyan : juce::Colour(0xff2a3440));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 5.0f, 1.0f);

        // Cyan Down Arrow
        const float arrowX = (float)width - 18.0f;
        const float arrowY = (float)height * 0.5f - 2.0f;
        juce::Path arrow;
        arrow.startNewSubPath(arrowX, arrowY);
        arrow.lineTo(arrowX + 4.5f, arrowY + 5.0f);
        arrow.lineTo(arrowX + 9.0f, arrowY);

        g.setColour(Colors::neonCyan);
        g.strokePath(arrow, juce::PathStrokeType(1.8f));
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override
    {
        return getUnifiedFont(14.0f, true);
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds(6, 1, box.getWidth() - 26, box.getHeight() - 2);
        label.setFont(getComboBoxFont(box));
        label.setColour(juce::Label::textColourId, Colors::mintWhite);
    }
};

} // namespace VocalFixUI
