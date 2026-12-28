#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "InterPluginLearnHub.h"
#include "Localization.h"

namespace AsanovSound
{

/**
 * GlobalLearnButton: Process-wide inter-plugin calibration trigger button
 * Replaces the lower BYPASS button across all sub-plugin headers in DrumFIX.
 */
class GlobalLearnButton : public juce::Component,
                          public juce::Timer
{
public:
    GlobalLearnButton()
    {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        startTimerHz(30); // 30 FPS smooth pulse and state polling
    }

    ~GlobalLearnButton() override
    {
        stopTimer();
    }

    void mouseEnter(const juce::MouseEvent&) override
    {
        isHovered = true;
        repaint();
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        isHovered = false;
        repaint();
    }

    void mouseDown(const juce::MouseEvent&) override
    {
        InterPluginLearnHub::getInstance().startLearnTrigger();
        repaint();
    }

    void timerCallback() override
    {
        auto& hub = InterPluginLearnHub::getInstance();
        hub.checkCalibratedTimeout();

        auto state = hub.getState();
        if (state != LearnState::Idle)
        {
            pulsePhase += 0.16f;
            if (pulsePhase > juce::MathConstants<float>::twoPi)
                pulsePhase -= juce::MathConstants<float>::twoPi;
            repaint();
        }
        else if (lastState != state)
        {
            repaint();
        }
        lastState = state;
    }

    void paint(juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced(1.0f);
        const float corner = 6.0f;

        auto& hub = InterPluginLearnHub::getInstance();
        const auto state = hub.getState();
        const float secRem = hub.getSecondsRemaining();

        juce::Colour bgStart;
        juce::Colour bgEnd;
        juce::Colour borderCol;
        juce::Colour ledCol;
        juce::Colour textCol;
        juce::String stateText;
        float borderWidth = 1.2f;

        switch (state)
        {
            case LearnState::WaitingForPlayback:
            {
                const float pulse = 0.55f + 0.45f * std::sin(pulsePhase);
                const auto neonCyan = juce::Colour(0xff00d2ff);

                bgStart = juce::Colour(0xff0d2b38);
                bgEnd   = juce::Colour(0xff071822);
                borderCol = neonCyan.withAlpha(pulse);
                ledCol    = neonCyan.withAlpha(pulse);
                textCol   = neonCyan;
                borderWidth = 1.6f;
                stateText = Localization::tr(u8"ВКЛЮЧИТЕ PLAY...", "PLAY AUDIO...");
                break;
            }

            case LearnState::Listening:
            {
                const float pulse = 0.65f + 0.35f * std::sin(pulsePhase * 1.5f);
                const auto neonCyan = juce::Colour(0xff00d2ff);

                bgStart = juce::Colour(0xff093142);
                bgEnd   = juce::Colour(0xff051a24);
                borderCol = neonCyan.withAlpha(pulse);
                ledCol    = neonCyan.withAlpha(pulse);
                textCol   = neonCyan;
                borderWidth = 1.8f;

                int s = juce::jlimit(1, 5, (int)std::ceil(secRem));
                stateText = Localization::tr(u8"АНАЛИЗ... ", "LISTENING... ") + juce::String(s) + Localization::tr(u8"с", "s");
                break;
            }

            case LearnState::Calibrated:
            {
                const auto neonGreen = juce::Colour(0xff00f5a0);

                bgStart = juce::Colour(0xff093a26);
                bgEnd   = juce::Colour(0xff041c13);
                borderCol = neonGreen;
                ledCol    = neonGreen;
                textCol   = neonGreen;
                borderWidth = 1.8f;
                stateText = Localization::tr(u8"ОБУЧЕНО", "CALIBRATED");
                break;
            }

            case LearnState::Idle:
            default:
            {
                bgStart = isHovered ? juce::Colour(0xff182e42) : juce::Colour(0xff122434);
                bgEnd   = isHovered ? juce::Colour(0xff101c2a) : juce::Colour(0xff0d1722);
                borderCol = isHovered ? juce::Colour(0xff00d4ff) : juce::Colour(0xff1f3b54);
                ledCol    = isHovered ? juce::Colour(0xff00d4ff) : juce::Colour(0xff00d4ff).withAlpha(0.6f);
                textCol   = isHovered ? juce::Colours::white : juce::Colour(0xffd0e0ee);
                borderWidth = 1.2f;
                stateText = Localization::tr(u8"ОБУЧИТЬ ПЛАГИН", "GLOBAL LEARN");
                break;
            }
        }

        // 1. Draw glowing background
        juce::ColourGradient bgGrad(bgStart, bounds.getX(), bounds.getY(),
                                   bgEnd, bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill(bgGrad);
        g.fillRoundedRectangle(bounds, corner);

        // 2. Outer pulse glow for active states
        if (state == LearnState::WaitingForPlayback || state == LearnState::Listening)
        {
            g.setColour(borderCol.withAlpha(0.25f));
            g.drawRoundedRectangle(bounds.expanded(1.5f), corner + 1.0f, 1.0f);
        }

        // 3. Border
        g.setColour(borderCol);
        g.drawRoundedRectangle(bounds, corner, borderWidth);

        // 4. Status LED
        const float ledSize = 6.5f;
        auto ledRect = juce::Rectangle<float>(bounds.getX() + 11.0f, bounds.getCentreY() - (ledSize * 0.5f), ledSize, ledSize);
        g.setColour(ledCol);
        g.fillEllipse(ledRect);
        g.setColour(borderCol.withAlpha(0.8f));
        g.drawEllipse(ledRect.expanded(1.5f), 1.0f);

        // 5. Button Text (10 pt, Bold, Uppercase)
        g.setColour(textCol);
#if JUCE_MAC
        g.setFont(juce::FontOptions("Helvetica Neue", 10.0f, juce::Font::bold));
#else
        g.setFont(juce::FontOptions("Segoe UI", 10.0f, juce::Font::bold));
#endif
        auto textBounds = bounds.withTrimmedLeft(22.0f).withTrimmedRight(6.0f);
        g.drawFittedText(stateText, textBounds.toNearestInt(), juce::Justification::centred, 1);
    }

private:
    bool isHovered = false;
    float pulsePhase = 0.0f;
    LearnState lastState = LearnState::Idle;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GlobalLearnButton)
};

} // namespace AsanovSound
