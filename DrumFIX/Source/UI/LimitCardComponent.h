#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "DesignSystem.h"

namespace DrumFixUI
{

class LimitRadioLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& /*backgroundColour*/,
                              bool isMouseOverButton, bool isButtonDown) override
    {
        auto bounds = button.getLocalBounds().toFloat();
        bool isSelected = button.getToggleState();

        // Dark slate pill
        juce::Colour fillTop = isSelected ? juce::Colour(0xff182430) : (isMouseOverButton ? juce::Colour(0xff1e2632) : juce::Colour(0xff131820));
        juce::Colour fillBot = isSelected ? juce::Colour(0xff121b24) : (isMouseOverButton ? juce::Colour(0xff161c24) : juce::Colour(0xff0e1218));
        if (isButtonDown) { fillTop = juce::Colour(0xff0f151c); fillBot = juce::Colour(0xff0a0d12); }

        juce::ColourGradient grad(fillTop, bounds.getCentreX(), bounds.getY(),
                                  fillBot, bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 6.0f);

        // Border
        g.setColour(isSelected ? Colors::neonCyan : (isMouseOverButton ? juce::Colour(0xff3b4b5e) : juce::Colour(0xff25303e)));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 6.0f, isSelected ? 1.5f : 1.0f);

        // Circular Radio LED
        float ledX = bounds.getX() + 16.0f;
        float ledY = bounds.getCentreY();
        g.setColour(juce::Colour(0xff0c1015));
        g.fillEllipse(ledX - 6.5f, ledY - 6.5f, 13.0f, 13.0f);
        g.setColour(isSelected ? Colors::neonCyan : juce::Colour(0xff3a4858));
        g.drawEllipse(ledX - 6.5f, ledY - 6.5f, 13.0f, 13.0f, 1.2f);

        if (isSelected)
        {
            // Glowing cyan dot inside radio
            g.setColour(Colors::neonCyan.withAlpha(0.40f));
            g.fillEllipse(ledX - 5.5f, ledY - 5.5f, 11.0f, 11.0f);
            g.setColour(Colors::cyanBright);
            g.fillEllipse(ledX - 3.5f, ledY - 3.5f, 7.0f, 7.0f);
        }
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool isMouseOverButton, bool isButtonDown) override
    {
        auto bounds = button.getLocalBounds();
        bool isSelected = button.getToggleState();

        float ledOffset = 34.0f;
        auto textRect = bounds.withTrimmedLeft((int)ledOffset);

        g.setFont(getUnifiedFont(13.5f, true));
        g.setColour(isSelected ? Colors::mintWhite : (isMouseOverButton ? Colors::mintWhite : Colors::textMuted));
        g.drawFittedText(button.getButtonText(), textRect, juce::Justification::centredLeft, 1);
    }
};

class LimitCardComponent : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit LimitCardComponent(bool hasThreeModes = true);
    ~LimitCardComponent() override;

    void setStep1Texts(const juce::String& title, const juce::String& subtitle, const juce::String& buttonText);
    void setStep2Title(const juce::String& title);
    void setLanguage(int lang);
    void setLoadedFile(const juce::String& filePath);
    juce::String getLoadedFilePath() const noexcept { return userLoadedFilePath; }

    std::function<void(const juce::File& file)> onFileSelected;
    std::function<void(int modeIndex)> onModeChanged;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;

    void setSelectedMode(int modeIndex);
    int getSelectedMode() const noexcept { return currentMode; }

    void setLevel(float levelDb) { currentLevel = levelDb; repaint(); }

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    bool threeModes = true;
    int currentMode = 2; // Default: OFF (2 for 3-modes, 1 for 2-modes)
    int currentLanguage = 0; // 0 = RUS, 1 = ENG
    float currentLevel = 0.0f;

    juce::String step1Title = DRUMFIX_STR("ШАГ 1: ВЫБОР WAV-ФАЙЛА");
    juce::String step1Sub = DRUMFIX_STR("Выберите аудио файл для анализа уровня громкости или перетащите с аудио дорожки");
    juce::String step1BtnText = DRUMFIX_STR("ВЫБРАТЬ WAV-ФАЙЛ");
    juce::String step2Title = DRUMFIX_STR("ШАГ 2: РЕЖИМ ЛИМИТЕРА");
    juce::String droppedFileName = DRUMFIX_STR("Файл не выбран (или перетащите WAV сюда)");
    juce::String userLoadedFilePath;
    bool isDraggingOver = false;

    LimitRadioLookAndFeel radioLaf;

    juce::TextButton selectFileBtn;
    juce::TextButton modeBtn0;
    juce::TextButton modeBtn1;
    juce::TextButton modeBtn2;

    void handleFileSelection();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LimitCardComponent)
};

} // namespace DrumFixUI
