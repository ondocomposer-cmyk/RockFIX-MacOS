#include "LimitCardComponent.h"

namespace DrumFixUI
{

LimitCardComponent::LimitCardComponent(bool hasThreeModes)
    : threeModes(hasThreeModes)
{
    selectFileBtn.setButtonText(step1BtnText);
    selectFileBtn.onClick = [this]() { handleFileSelection(); };
    addAndMakeVisible(selectFileBtn);

    auto setupModeBtn = [this](juce::TextButton& btn, int index)
    {
        btn.setLookAndFeel(&radioLaf);
        btn.setClickingTogglesState(false);
        btn.onClick = [this, index]()
        {
            setSelectedMode(index);
            if (onModeChanged) onModeChanged(index);
        };
        addAndMakeVisible(btn);
    };

    if (threeModes)
    {
        modeBtn0.setButtonText(DRUMFIX_STR("МЯГКИЙ (SMOOTH)"));
        modeBtn1.setButtonText(DRUMFIX_STR("ЖЕСТКИЙ (HARD)"));
        modeBtn2.setButtonText(DRUMFIX_STR("ВЫКЛ (OFF)"));
        setupModeBtn(modeBtn0, 0);
        setupModeBtn(modeBtn1, 1);
        setupModeBtn(modeBtn2, 2);
    }
    else
    {
        modeBtn0.setButtonText(DRUMFIX_STR("ВКЛ (ON)"));
        modeBtn2.setButtonText(DRUMFIX_STR("ВЫКЛ (OFF)"));
        setupModeBtn(modeBtn0, 0);
        setupModeBtn(modeBtn2, 1);
    }

    // Default: OFF
    setSelectedMode(threeModes ? 2 : 1);
}

LimitCardComponent::~LimitCardComponent()
{
    modeBtn0.setLookAndFeel(nullptr);
    modeBtn1.setLookAndFeel(nullptr);
    modeBtn2.setLookAndFeel(nullptr);
}

void LimitCardComponent::setStep1Texts(const juce::String& title, const juce::String& subtitle, const juce::String& buttonText)
{
    step1Title = title;
    step1Sub = subtitle;
    step1BtnText = buttonText;
    selectFileBtn.setButtonText(buttonText);
    repaint();
}

void LimitCardComponent::setStep2Title(const juce::String& title)
{
    step2Title = title;
    repaint();
}

void LimitCardComponent::setLanguage(int lang)
{
    currentLanguage = lang;
    if (lang == 0) // Russian
    {
        if (threeModes)
        {
            modeBtn0.setButtonText(DRUMFIX_STR("МЯГКИЙ (SMOOTH)"));
            modeBtn1.setButtonText(DRUMFIX_STR("ЖЕСТКИЙ (HARD)"));
            modeBtn2.setButtonText(DRUMFIX_STR("ВЫКЛ (OFF)"));
        }
        else
        {
            modeBtn0.setButtonText(DRUMFIX_STR("ВКЛ (ON)"));
            modeBtn2.setButtonText(DRUMFIX_STR("ВЫКЛ (OFF)"));
        }

        if (userLoadedFilePath.isEmpty())
            droppedFileName = DRUMFIX_STR("Файл не выбран (или перетащите WAV сюда)");
    }
    else // English
    {
        if (threeModes)
        {
            modeBtn0.setButtonText("SMOOTH");
            modeBtn1.setButtonText("HARD");
            modeBtn2.setButtonText("OFF");
        }
        else
        {
            modeBtn0.setButtonText("ON");
            modeBtn2.setButtonText("OFF");
        }

        if (userLoadedFilePath.isEmpty())
            droppedFileName = "No file selected (or drag & drop WAV here)";
    }
    repaint();
}

void LimitCardComponent::setSelectedMode(int modeIndex)
{
    currentMode = modeIndex;
    if (threeModes)
    {
        modeBtn0.setToggleState(currentMode == 0, juce::dontSendNotification);
        modeBtn1.setToggleState(currentMode == 1, juce::dontSendNotification);
        modeBtn2.setToggleState(currentMode == 2, juce::dontSendNotification);
    }
    else
    {
        modeBtn0.setToggleState(currentMode == 0, juce::dontSendNotification);
        modeBtn2.setToggleState(currentMode == 1, juce::dontSendNotification);
    }
    repaint();
}

void LimitCardComponent::setLoadedFile(const juce::String& filePath)
{
    userLoadedFilePath = filePath;
    if (filePath.isNotEmpty())
    {
        juce::File f(filePath);
        droppedFileName = f.getFileName();
    }
    else
    {
        droppedFileName = currentLanguage == 0 ? DRUMFIX_STR("Файл не выбран (или перетащите WAV сюда)")
                                               : "No file selected (or drag & drop WAV here)";
    }
    repaint();
}

bool LimitCardComponent::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& f : files)
    {
        if (f.endsWithIgnoreCase(".wav") || f.endsWithIgnoreCase(".aif") ||
            f.endsWithIgnoreCase(".aiff") || f.endsWithIgnoreCase(".flac"))
            return true;
    }
    return false;
}

void LimitCardComponent::fileDragEnter(const juce::StringArray&, int, int)
{
    isDraggingOver = true;
    repaint();
}

void LimitCardComponent::fileDragExit(const juce::StringArray&)
{
    isDraggingOver = false;
    repaint();
}

void LimitCardComponent::filesDropped(const juce::StringArray& files, int /*x*/, int /*y*/)
{
    isDraggingOver = false;
    for (const auto& f : files)
    {
        if (f.endsWithIgnoreCase(".wav") || f.endsWithIgnoreCase(".aif") ||
            f.endsWithIgnoreCase(".aiff") || f.endsWithIgnoreCase(".flac"))
        {
            juce::File wavFile(f);
            setLoadedFile(wavFile.getFullPathName());
            if (onFileSelected) onFileSelected(wavFile);
            break;
        }
    }
}

void LimitCardComponent::handleFileSelection()
{
    auto chooser = std::make_shared<juce::FileChooser>(
        "Select Audio File (WAV)",
        juce::File::getSpecialLocation(juce::File::userHomeDirectory),
        "*.wav;*.aif;*.aiff;*.flac"
    );

    auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    chooser->launchAsync(flags, [this, chooser](const juce::FileChooser& fc)
    {
        auto result = fc.getResult();
        if (result.existsAsFile())
        {
            setLoadedFile(result.getFullPathName());
            if (onFileSelected) onFileSelected(result);
        }
    });
}

void LimitCardComponent::paint(juce::Graphics& g)
{
    int card1W = (getWidth() * 52) / 100;
    int card2W = getWidth() - card1W - 12;
    int card2X = card1W + 12;

    // --- CARD 1 (STEP 1) ---
    auto bounds1 = juce::Rectangle<float>(0, 0, (float)card1W, (float)getHeight());
    g.setColour(Colors::cardBg);
    g.fillRoundedRectangle(bounds1, 8.0f);
    g.setColour(Colors::cardBorder);
    g.drawRoundedRectangle(bounds1.reduced(0.5f), 8.0f, 1.0f);

    // Glowing top green line
    auto topAccent1 = bounds1.removeFromTop(3.0f).reduced(12.0f, 0.0f);
    g.setColour(Colors::accentGreen.withAlpha(0.35f));
    g.fillRoundedRectangle(topAccent1.expanded(0.0f, 1.0f), 2.0f);
    g.setColour(Colors::accentGreen);
    g.fillRoundedRectangle(topAccent1, 1.5f);

    // Header 1
    g.setFont(getUnifiedFont(14.0f, true));
    g.setColour(Colors::accentGreen);
    g.drawFittedText(step1Title, juce::Rectangle<int>(12, 10, card1W - 24, 20), juce::Justification::centred, 1);

    // Subtitle 1
    g.setFont(getUnifiedFont(12.0f, false));
    g.setColour(Colors::textMuted);
    g.drawFittedText(step1Sub, juce::Rectangle<int>(12, 34, card1W - 24, 34), juce::Justification::centred, 2, 0.65f);

    // Dropzone Box
    int dropY = 120;
    int dropH = getHeight() - dropY - 14;
    juce::Rectangle<float> dropBox(14.0f, (float)dropY, (float)card1W - 28.0f, (float)dropH);
    g.setColour(isDraggingOver ? juce::Colour(0xff182e26) : juce::Colour(0xff12171e));
    g.fillRoundedRectangle(dropBox, 6.0f);
    g.setColour(isDraggingOver ? Colors::accentGreen : juce::Colour(0xff25303d));
    g.drawRoundedRectangle(dropBox, 6.0f, isDraggingOver ? 2.0f : 1.0f);

    g.setFont(getUnifiedFont(14.0f, false));
    g.setColour(Colors::mintWhite);
    g.drawFittedText(droppedFileName, dropBox.toNearestInt().reduced(8, 4), juce::Justification::centred, 2, 0.7f);

    // --- CARD 2 (STEP 2) ---
    auto bounds2 = juce::Rectangle<float>((float)card2X, 0, (float)card2W, (float)getHeight());
    g.setColour(Colors::cardBg);
    g.fillRoundedRectangle(bounds2, 8.0f);
    g.setColour(Colors::cardBorder);
    g.drawRoundedRectangle(bounds2.reduced(0.5f), 8.0f, 1.0f);

    // Glowing top green/cyan line
    auto topAccent2 = bounds2.removeFromTop(3.0f).reduced(12.0f, 0.0f);
    g.setColour(Colors::neonCyan.withAlpha(0.35f));
    g.fillRoundedRectangle(topAccent2.expanded(0.0f, 1.0f), 2.0f);
    g.setColour(Colors::neonCyan);
    g.fillRoundedRectangle(topAccent2, 1.5f);

    // Header 2
    g.setFont(getUnifiedFont(14.0f, true));
    g.setColour(Colors::neonCyan);
    g.drawFittedText(step2Title, juce::Rectangle<int>(card2X + 12, 10, card2W - 24, 20), juce::Justification::centred, 1);

    // GR / Level Meter on the right of Step 2
    float meterX = bounds2.getRight() - 28.0f;
    float meterY = 56.0f;
    float meterW = 6.0f;
    float meterH = (float)getHeight() - 80.0f;

    g.setColour(juce::Colour(0xff0c1015));
    g.fillRoundedRectangle(meterX, meterY, meterW, meterH, 2.0f);

    // Meter active level
    float normGr = juce::jlimit(0.0f, 1.0f, currentLevel / 18.0f);
    if (normGr > 0.01f)
    {
        float actH = meterH * normGr;
        auto actR = juce::Rectangle<float>(meterX, meterY, meterW, actH);
        g.setColour(Colors::neonCyan);
        g.fillRoundedRectangle(actR, 2.0f);
    }

    // dB marks
    g.setFont(getUnifiedFont(9.0f, false));
    g.setColour(Colors::textMuted);
    g.drawText("0", (int)meterX + 10, (int)meterY - 4, 14, 10, juce::Justification::left);
    g.drawText("-6", (int)meterX + 10, (int)(meterY + meterH * 0.33f) - 4, 14, 10, juce::Justification::left);
    g.drawText("-18", (int)meterX + 10, (int)(meterY + meterH) - 8, 18, 10, juce::Justification::left);
}

void LimitCardComponent::resized()
{
    int card1W = (getWidth() * 52) / 100;
    int card2W = getWidth() - card1W - 12;
    int card2X = card1W + 12;

    // Button 1
    selectFileBtn.setBounds(16, 74, card1W - 32, 38);

    // Mode Buttons in Card 2
    int btnW = card2W - 54;
    int btnH = 34;
    int startY = 56;
    int spacing = 10;

    if (threeModes)
    {
        modeBtn0.setBounds(card2X + 14, startY, btnW, btnH);
        modeBtn1.setBounds(card2X + 14, startY + btnH + spacing, btnW, btnH);
        modeBtn2.setBounds(card2X + 14, startY + (btnH + spacing) * 2, btnW, btnH);
    }
    else
    {
        modeBtn0.setBounds(card2X + 14, startY + 12, btnW, btnH);
        modeBtn2.setBounds(card2X + 14, startY + 12 + btnH + spacing, btnW, btnH);
    }
}

} // namespace DrumFixUI
