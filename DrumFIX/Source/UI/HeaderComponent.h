#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"
#include <functional>

namespace DrumFixUI
{

class HeaderComponent : public juce::Component
{
public:
    HeaderComponent();
    ~HeaderComponent() override;

    std::function<void(int slotIndex)> onModuleChanged;
    std::function<void(int presetIndex)> onPresetChanged;
    std::function<void()> onSavePresetClicked;
    std::function<void(int langIndex)> onLanguageChanged;
    std::function<void(bool bypassed)> onBypassToggled;
    std::function<void()> onLearnClicked;
    std::function<void(float scale)> onScaleChanged;
    std::function<void()> onUndoClicked;
    std::function<void()> onRedoClicked;

    void setModuleIndex(int slotIndex);
    void setPresetList(const juce::StringArray& presetNames, int activeIndex = 0);
    void setPresetIndex(int activeIndex);
    void setLanguage(int langIndex);
    void setBypassState(bool bypassed);
    void setScale(float scale);
    void setUndoRedoState(bool canUndo, int undoCount, bool canRedo, int redoCount);

    void setLearnButtonVisible(bool visible);

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    juce::Image logoImg;
    struct ClickableLogo : public juce::Component
    {
        std::function<void()> onClick;
        ClickableLogo() { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
        void mouseUp(const juce::MouseEvent& e) override
        {
            if (e.mods.isLeftButtonDown() == false && onClick)
                onClick();
        }
        void paint(juce::Graphics&) override {}
    };

    ClickableLogo brandingBtn;

    UnifiedComboBoxLookAndFeel comboLaf;
    juce::ComboBox moduleCombo;
    juce::ComboBox presetCombo;

    struct HistoryArrowButton : public juce::Button
    {
        bool isRedo = false;
        int stepCount = 0;

        explicit HistoryArrowButton(bool redo)
            : juce::Button(redo ? "Redo" : "Undo"), isRedo(redo)
        {
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
        }

        void setStepCount(int count)
        {
            if (stepCount != count)
            {
                stepCount = count;
                repaint();
            }
        }

        void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
        {
            auto b = getLocalBounds().toFloat().reduced(0.5f);
            const bool active = isEnabled();

            juce::Colour bg = juce::Colour(0xff13171d);
            if (active)
                bg = shouldDrawButtonAsDown ? juce::Colour(0xff10141a)
                   : (shouldDrawButtonAsHighlighted ? juce::Colour(0xff1e2632) : juce::Colour(0xff151a22));

            g.setColour(bg);
            g.fillRoundedRectangle(b, 5.0f);

            g.setColour(active
                ? (shouldDrawButtonAsHighlighted ? Colors::neonCyan.withAlpha(0.75f) : Colors::cardBorder)
                : juce::Colour(0xff202630));
            g.drawRoundedRectangle(b, 5.0f, 1.0f);

            const float cx = b.getCentreX();
            const float cy = b.getCentreY() - 1.5f;
            const juce::Colour arrowCol = active
                ? (shouldDrawButtonAsHighlighted ? Colors::neonCyan : Colors::mintWhite)
                : Colors::textMuted.withAlpha(0.32f);

            g.setColour(arrowCol);
            juce::Path arc;
            const float r = 5.4f;
            if (!isRedo)
            {
                const float ax = cx + 0.5f;
                const float ay = cy + 0.8f;
                arc.addCentredArc(ax, ay, r, r, 0.0f, 2.25f, -0.95f, true);
                g.strokePath(arc, juce::PathStrokeType(1.75f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

                juce::Path head;
                head.addTriangle(cx - 5.2f, cy - 0.6f, cx - 1.2f, cy - 1.4f, cx - 5.6f, cy - 4.6f);
                g.fillPath(head);
            }
            else
            {
                const float ax = cx - 0.5f;
                const float ay = cy + 0.8f;
                arc.addCentredArc(ax, ay, r, r, 0.0f, -2.25f, 0.95f, true);
                g.strokePath(arc, juce::PathStrokeType(1.75f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

                juce::Path head;
                head.addTriangle(cx + 5.2f, cy - 0.6f, cx + 1.2f, cy - 1.4f, cx + 5.6f, cy - 4.6f);
                g.fillPath(head);
            }

            // 3-step indicator dots along bottom
            const float dotY = b.getBottom() - 4.0f;
            const float dotR = 1.2f;
            for (int i = 0; i < 3; ++i)
            {
                const float dx = cx + (float)(i - 1) * 4.5f;
                g.setColour(i < stepCount && active ? Colors::neonCyan : juce::Colour(0xff252e3a));
                g.fillEllipse(dx - dotR, dotY - dotR, dotR * 2.0f, dotR * 2.0f);
            }
        }
    };

    juce::TextButton saveBtn { "SAVE" };
    HistoryArrowButton undoBtn { false };
    HistoryArrowButton redoBtn { true };
    juce::TextButton langRusBtn { "RUS" };
    juce::TextButton langEngBtn { "ENG" };
    juce::ToggleButton bypassBtn { "BYPASS" };
    juce::TextButton learnBtn { "LEARN" };

    int currentLanguage = 0; // 0 = RU, 1 = EN
    float currentScale = 1.0f;
    juce::Image logoMockupImage;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HeaderComponent)
};

} // namespace DrumFixUI
