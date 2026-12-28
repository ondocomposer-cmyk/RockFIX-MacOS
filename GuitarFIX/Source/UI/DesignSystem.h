#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_graphics/juce_graphics.h>
#include <cmath>
#include "FaderKnobImageData.h"

#define GUITARFIX_STR(s) juce::String::fromUTF8(reinterpret_cast<const char*>(u8##s))

namespace GuitarFixUI
{

namespace Colors
{
    // Backgrounds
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
    static const juce::Colour textWhite           { 0xffdbe2ea };
    static const juce::Colour textMuted           { 0xff8a94a6 };

    // Band / Parameter Specific Accents
    static const juce::Colour accentOrange        { 0xffe75a3c }; // Body / Weight
    static const juce::Colour accentAmber         { 0xfff0a53b }; // De-box / Recovery
    static const juce::Colour accentGreen         { 0xff34d399 }; // Growl / Status
    static const juce::Colour accentCyan          { 0xff00c8e6 }; // Bite / Clank
    static const juce::Colour accentPurple        { 0xffa855f7 }; // High Cut / Air
    static const juce::Colour accentRed           { 0xffff4d6d }; // Grit / GR
    static const juce::Colour accentBlue          { 0xff3b82f6 }; // Sub / Bass Badge
    static const juce::Colour accentYellow        { 0xffffcc00 }; // Info Card Top Accent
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

// Unified Fader & Slider LookAndFeel
class UnifiedFaderLookAndFeel : public juce::LookAndFeel_V4
{
public:
    UnifiedFaderLookAndFeel(juce::Colour trackAccent = Colors::neonCyan)
        : accentColor(trackAccent)
    {
        knobImage = juce::ImageFileFormat::loadFrom(faderKnobPngData, faderKnobPngSize);
    }

    void setAccentColor(juce::Colour newColor) { accentColor = newColor; }

    const juce::Image& getKnobImage() const noexcept { return knobImage; }
    juce::Image knobImage;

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

        // Tick marks on sides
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
            // Fallback rendering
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

// Unified Tab Button LookAndFeel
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

            // Glowing Bottom Accent Line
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

// Unified Dropdown / ComboBox LookAndFeel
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

// ==============================================================================
// Unified Amp & Mic Sim Toggle Button (Bilingual, Sleek, Neon-illuminated)
// ==============================================================================
class AmpSimToggleButton : public juce::Button
{
public:
    AmpSimToggleButton() : juce::Button("amp_sim_toggle")
    {
        setClickingTogglesState(false);
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void setSimEnabled(bool enabled)
    {
        simEnabled = enabled;
        repaint();
    }
    bool isSimEnabled() const noexcept { return simEnabled; }

    void setLanguage(int lang)
    {
        currentLang = lang;
        repaint();
    }

    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool /*shouldDrawButtonAsDown*/) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        const float corner = 6.0f;
        const bool isEn = (currentLang == 1);

        if (simEnabled)
        {
            // Active ON: Neon Cyan Glow & subtle gradient
            juce::Colour bg = shouldDrawButtonAsHighlighted ? juce::Colour(0xff182b3a) : juce::Colour(0xff12202c);
            g.setColour(bg);
            g.fillRoundedRectangle(bounds, corner);

            g.setColour(Colors::neonCyan.withAlpha(shouldDrawButtonAsHighlighted ? 1.0f : 0.85f));
            g.drawRoundedRectangle(bounds, corner, 1.4f);

            // LED dot
            const float dotSize = 8.0f;
            const float dotX = bounds.getX() + 12.0f;
            const float dotY = bounds.getCentreY() - dotSize * 0.5f;
            g.setColour(Colors::neonCyan);
            g.fillEllipse(dotX, dotY, dotSize, dotSize);
            g.setColour(Colors::neonCyan.withAlpha(0.4f));
            g.drawEllipse(dotX - 2.0f, dotY - 2.0f, dotSize + 4.0f, dotSize + 4.0f, 1.2f);

            g.setFont(getUnifiedFont(12.5f, true));
            g.setColour(Colors::mintWhite);
            juce::String text = isEn ? "AMP & MIC SIM: ON" : GUITARFIX_STR("ЭМУЛЯЦИЯ УСИЛИТЕЛЯ И КАБИНЕТА: ВКЛ");
            auto textBounds = bounds.withTrimmedLeft(26.0f).toNearestInt();
            g.drawFittedText(text, textBounds, juce::Justification::centred, 1, 0.75f);
        }
        else
        {
            // Disabled OFF (Real Amp): Discreet dark slate
            juce::Colour bg = shouldDrawButtonAsHighlighted ? juce::Colour(0xff22262d) : juce::Colour(0xff191d22);
            g.setColour(bg);
            g.fillRoundedRectangle(bounds, corner);

            g.setColour(shouldDrawButtonAsHighlighted ? juce::Colour(0xff4a525d) : juce::Colour(0xff333a44));
            g.drawRoundedRectangle(bounds, corner, 1.0f);

            // Inactive LED dot
            const float dotSize = 8.0f;
            const float dotX = bounds.getX() + 12.0f;
            const float dotY = bounds.getCentreY() - dotSize * 0.5f;
            g.setColour(juce::Colour(0xff55606e));
            g.fillEllipse(dotX, dotY, dotSize, dotSize);

            g.setFont(getUnifiedFont(12.5f, true));
            g.setColour(juce::Colour(0xff9aa4b2));
            juce::String text = isEn ? "AMP & MIC SIM: OFF (REAL AMP / PROCESSOR)" 
                                     : GUITARFIX_STR("ЭМУЛЯЦИЯ УСИЛИТЕЛЯ: ВЫКЛ (СВОЙ КОМБИК / ПРОЦЕССОР)");
            auto textBounds = bounds.withTrimmedLeft(26.0f).toNearestInt();
            g.drawFittedText(text, textBounds, juce::Justification::centred, 1, 0.75f);
        }
    }

private:
    bool simEnabled = true;
    int currentLang = 0;
};

// ==============================================================================
// 3-Way Segmented Button: Stacked Vertically
// [ ЭМУЛЯТОР ПЕДАЛИ + КАБИНЕТА + МИКРОФОНОВ ]
// [ ЭМУЛЯТОР КАБИНЕТА + МИКРОФОНОВ ]
// [ НИЧЕГО НЕ ЭМУЛИРОВАТЬ ]
// ==============================================================================
class SourceModeSegmentedButton : public juce::Component
{
public:
    std::function<void(int modeIndex)> onModeChanged;

    SourceModeSegmentedButton()
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    ~SourceModeSegmentedButton() override = default;

    void setMode(int modeIndex, bool sendNotification = false)
    {
        int clamped = std::clamp(modeIndex, 0, 2);
        if (clamped != currentMode)
        {
            currentMode = clamped;
            repaint();
            if (sendNotification && onModeChanged)
                onModeChanged(currentMode);
        }
    }

    int getMode() const noexcept { return currentMode; }

    void setLanguage(int lang)
    {
        currentLang = lang;
        repaint();
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        int hovered = getSegmentAt(e.y);
        if (hovered != hoveredSegment)
        {
            hoveredSegment = hovered;
            repaint();
        }
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (hoveredSegment != -1)
        {
            hoveredSegment = -1;
            repaint();
        }
    }

    void mouseDown(const juce::MouseEvent& e) override
    {
        int clicked = getSegmentAt(e.y);
        if (clicked >= 0 && clicked <= 2)
        {
            setMode(clicked, true);
        }
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(0.5f);
        const float corner = 5.0f;
        const bool isEn = (currentLang == 1);

        const float gap = 4.0f;
        const float segH = (bounds.getHeight() - gap * 2.0f) / 3.0f;

        const juce::String labelsRu[3] = {
            GUITARFIX_STR("ЭМУЛЯТОР ПЕДАЛИ + КАБИНЕТА + МИКРОФОНОВ"),
            GUITARFIX_STR("ЭМУЛЯТОР КАБИНЕТА + МИКРОФОНОВ"),
            GUITARFIX_STR("НИЧЕГО НЕ ЭМУЛИРОВАТЬ")
        };

        const juce::String labelsEn[3] = {
            "PEDAL + CAB + MIC EMULATOR",
            "CAB + MIC EMULATOR",
            "NO EMULATION (BYPASS)"
        };

        for (int i = 0; i < 3; ++i)
        {
            const float segY = bounds.getY() + (float)i * (segH + gap);
            juce::Rectangle<float> segRect(bounds.getX(), segY, bounds.getWidth(), segH);
            const bool isSelected = (i == currentMode);
            const bool isHovered = (i == hoveredSegment);

            juce::Colour accent = (i == 2) ? Colors::accentAmber : Colors::neonCyan;

            if (isSelected)
            {
                // Active glowing button
                juce::ColourGradient grad(accent.withAlpha(0.24f), segRect.getX(), segRect.getY(),
                                          juce::Colour(0xff121822), segRect.getX(), segRect.getBottom(), false);
                g.setGradientFill(grad);
                g.fillRoundedRectangle(segRect, corner);

                g.setColour(accent);
                g.drawRoundedRectangle(segRect, corner, 1.3f);

                // Glowing LED dot on left
                const float dotSize = 6.0f;
                const float dotX = segRect.getX() + 12.0f;
                const float dotY = segRect.getCentreY() - dotSize * 0.5f;

                g.setColour(accent.withAlpha(0.35f));
                g.fillEllipse(dotX - 2.0f, dotY - 2.0f, dotSize + 4.0f, dotSize + 4.0f);
                g.setColour(accent);
                g.fillEllipse(dotX, dotY, dotSize, dotSize);

                g.setFont(getUnifiedFont(11.5f, true));
                g.setColour(Colors::mintWhite);
                auto textRect = segRect.withTrimmedLeft(26.0f).withTrimmedRight(26.0f).toNearestInt();
                g.drawFittedText(isEn ? labelsEn[i] : labelsRu[i], textRect, juce::Justification::centred, 1, 0.85f);
            }
            else
            {
                // Inactive button background
                g.setColour(isHovered ? juce::Colour(0xff192230) : juce::Colour(0xff10141b));
                g.fillRoundedRectangle(segRect, corner);

                g.setColour(isHovered ? juce::Colour(0xff334155) : juce::Colour(0xff222a36));
                g.drawRoundedRectangle(segRect, corner, 1.0f);

                // Dim inactive dot
                const float dotSize = 5.0f;
                const float dotX = segRect.getX() + 12.5f;
                const float dotY = segRect.getCentreY() - dotSize * 0.5f;
                g.setColour(juce::Colour(0xff26303e));
                g.fillEllipse(dotX, dotY, dotSize, dotSize);

                g.setFont(getUnifiedFont(11.0f, true));
                g.setColour(isHovered ? Colors::mintWhite : Colors::textMuted);
                auto textRect = segRect.withTrimmedLeft(26.0f).withTrimmedRight(26.0f).toNearestInt();
                g.drawFittedText(isEn ? labelsEn[i] : labelsRu[i], textRect, juce::Justification::centred, 1, 0.85f);
            }
        }
    }

private:
    int getSegmentAt(int mouseY) const noexcept
    {
        float h = (float)getHeight();
        if (h <= 0.0f) return 0;
        const float gap = 4.0f;
        const float segH = (h - gap * 2.0f) / 3.0f;
        float y = (float)mouseY;
        if (y < segH + gap * 0.5f) return 0;
        if (y < (segH + gap) * 2.0f - gap * 0.5f) return 1;
        return 2;
    }

    int currentMode = 0;
    int hoveredSegment = -1;
    int currentLang = 0;
};

} // namespace GuitarFixUI
