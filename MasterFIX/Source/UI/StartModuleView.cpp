#include "StartModuleView.h"
#include "../PluginProcessor.h"
#include "../Common/Localization.h"
#include <cmath>

namespace MasterFixUI
{

// =============================================================================
// AutoChorusLiftCard Implementation
// =============================================================================
StartModuleView::AutoChorusLiftCard::AutoChorusLiftCard()
    : juce::Button("AutoChorusLiftCard")
{
    setClickingTogglesState(false);
}

void StartModuleView::AutoChorusLiftCard::setChorusStatus(bool enabled, bool chorusActive)
{
    if (isEnabled != enabled || isChorusActive != chorusActive)
    {
        isEnabled = enabled;
        isChorusActive = chorusActive;
        repaint();
    }
}

void StartModuleView::AutoChorusLiftCard::mouseEnter(const juce::MouseEvent& e)
{
    juce::Button::mouseEnter(e);
    if (onHoverChanged)
        onHoverChanged(true);
}

void StartModuleView::AutoChorusLiftCard::mouseExit(const juce::MouseEvent& e)
{
    juce::Button::mouseExit(e);
    if (onHoverChanged)
        onHoverChanged(false);
}

void StartModuleView::AutoChorusLiftCard::paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    auto bounds = getLocalBounds().toFloat().reduced(1.0f);
    const bool isEn = AsanovSound::Localization::isEnglish();

    // Background Gradient & Outline
    if (!isEnabled)
    {
        juce::Colour fillTop = isMouseOver ? juce::Colour(0xff222830) : juce::Colour(0xff181c22);
        juce::Colour fillBot = isMouseOver ? juce::Colour(0xff181c22) : juce::Colour(0xff12151a);
        juce::ColourGradient grad(fillTop, bounds.getCentreX(), bounds.getY(),
                                  fillBot, bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 12.0f);
        g.setColour(juce::Colour(0xff252c36));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 12.0f, 1.0f);
    }
    else if (isChorusActive)
    {
        // Glowing Chorus Active Gradient
        juce::ColourGradient grad(juce::Colour(0xff12353a), bounds.getCentreX(), bounds.getY(),
                                  juce::Colour(0xff0b2024), bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 12.0f);

        // Neon Cyan Glowing Outline
        g.setColour(Colors::neonCyan);
        g.drawRoundedRectangle(bounds.reduced(0.5f), 12.0f, 2.0f);

        // Top Cyan Accent Bevel
        g.setColour(Colors::accentCyan.withAlpha(0.6f));
        g.drawLine(bounds.getX() + 8.0f, bounds.getY() + 1.0f, bounds.getRight() - 8.0f, bounds.getY() + 1.0f, 1.0f);
    }
    else // Enabled, Verse / Normal
    {
        juce::Colour fillTop = isMouseOver ? juce::Colour(0xff2d3644) : juce::Colour(0xff222934);
        juce::Colour fillBot = isMouseOver ? juce::Colour(0xff1e2530) : juce::Colour(0xff181f28);
        if (isButtonDown) { fillTop = juce::Colour(0xff151a22); fillBot = juce::Colour(0xff10151c); }

        juce::ColourGradient grad(fillTop, bounds.getCentreX(), bounds.getY(),
                                  fillBot, bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 12.0f);

        g.setColour(isMouseOver ? Colors::neonCyan.withAlpha(0.6f) : juce::Colour(0xff30333a));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 12.0f, isMouseOver ? 1.5f : 1.0f);

        g.setColour(juce::Colour(0x35ffffff));
        g.drawLine(bounds.getX() + 6.0f, bounds.getY() + 1.0f, bounds.getRight() - 6.0f, bounds.getY() + 1.0f, 1.0f);
    }

    // Row 1: Header Title & State Pill
    juce::Rectangle<int> row1(static_cast<int>(bounds.getX()) + 12, static_cast<int>(bounds.getY()) + 6,
                             static_cast<int>(bounds.getWidth()) - 24, 18);
    g.setFont(getUnifiedFont(11.5f, true));
    g.setColour(isEnabled ? Colors::mintWhite : Colors::textMuted);
    juce::String headerTxt = isEn ? "AUTO-CHORUS LIFT" : MASTERFIX_STR("ПОДЪЁМ ПРИПЕВА");
    g.drawText(headerTxt, row1, juce::Justification::centredLeft, false);

    // Pill on the right
    juce::String pillTxt = isEnabled ? "[ ON ]" : "[ OFF ]";
    juce::Colour pillCol = isEnabled ? (isChorusActive ? Colors::accentCyan : Colors::neonCyan) : Colors::textMuted;
    g.setFont(getUnifiedFont(11.0f, true));
    g.setColour(pillCol);
    g.drawText(pillTxt, row1, juce::Justification::centredRight, false);

    // Row 2: Live Status Subtitle
    juce::Rectangle<int> row2(static_cast<int>(bounds.getX()) + 12, static_cast<int>(bounds.getY()) + 24,
                             static_cast<int>(bounds.getWidth()) - 24, 18);
    g.setFont(getUnifiedFont(10.5f, false));

    if (!isEnabled)
    {
        g.setColour(Colors::textMuted);
        juce::String st = isEn ? "● DISABLED" : MASTERFIX_STR("● ВЫКЛЮЧЕНО");
        g.drawText(st, row2, juce::Justification::centredLeft, false);
    }
    else if (isChorusActive)
    {
        g.setFont(getUnifiedFont(10.5f, true));
        g.setColour(Colors::neonCyan);
        juce::String st = isEn ? "● CHORUS LIFT (+1 dB SIDE / +1.5 dB SPACE)"
                               : MASTERFIX_STR("● ПРИПЕВ (+1 дБ ШИРИНА / +1.5 дБ ОБЪЁМ)");
        g.drawText(st, row2, juce::Justification::centredLeft, false);
    }
    else
    {
        g.setColour(juce::Colour(0xff8a8f99));
        juce::String st = isEn ? "● VERSE (BASE BALANCE)"
                               : MASTERFIX_STR("● КУПЛЕТ (БАЗОВЫЙ БАЛАНС)");
        g.drawText(st, row2, juce::Justification::centredLeft, false);
    }
}

// =============================================================================
// LearnScanButton Implementation
// =============================================================================
StartModuleView::LearnScanButton::LearnScanButton()
    : juce::Button("LearnScanButton")
{
    setClickingTogglesState(false);
}

void StartModuleView::LearnScanButton::setScanState(AsanovSound::OfflineScannerState state, int calibratedCount)
{
    if (currentState != state || count != calibratedCount)
    {
        currentState = state;
        count = calibratedCount;
        repaint();
    }
}

void StartModuleView::LearnScanButton::clicked()
{
}

void StartModuleView::LearnScanButton::mouseUp(const juce::MouseEvent& e)
{
    juce::Button::mouseUp(e);
}

void StartModuleView::LearnScanButton::paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    auto bounds = getLocalBounds().toFloat().reduced(1.0f);
    const bool isEn = AsanovSound::Localization::isEnglish();

    if (currentState == AsanovSound::OfflineScannerState::Scanning)
    {
        pulsePhase += 0.08f;
        if (pulsePhase > juce::MathConstants<float>::twoPi)
            pulsePhase -= juce::MathConstants<float>::twoPi;

        float alphaGlow = 0.55f + 0.35f * std::sin(pulsePhase);

        // Glowing scanning gradient
        juce::ColourGradient grad(Colors::neonCyan.withAlpha(0.35f * alphaGlow), bounds.getCentreX(), bounds.getY(),
                                 juce::Colour(0xff122b38), bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 12.0f);

        // Animated neon outline
        g.setColour(Colors::neonCyan.withAlpha(alphaGlow));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 12.0f, 2.0f);

        // Progress Text
        g.setFont(getUnifiedFont(12.5f, true));
        g.setColour(Colors::mintWhite);
        juce::String txt = isEn ? "SCANNING PROJECT TRACKS..." : MASTERFIX_STR("СКАНИРОВАНИЕ ДОРОЖЕК ПРОЕКТА...");
        g.drawFittedText(txt, getLocalBounds(), juce::Justification::centred, 1);
    }
    else if (currentState == AsanovSound::OfflineScannerState::Done)
    {
        // Successful Done state
        juce::ColourGradient grad(juce::Colour(0xff183a2c), bounds.getCentreX(), bounds.getY(),
                                 juce::Colour(0xff0d2218), bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 12.0f);

        // Emerald outline
        g.setColour(Colors::accentGreen);
        g.drawRoundedRectangle(bounds.reduced(0.5f), 12.0f, 1.8f);

        // Text
        g.setFont(getUnifiedFont(12.0f, true));
        g.setColour(Colors::mintWhite);
        int phaseCount = AsanovSound::InterPluginPhaseHub::getInstance().getAlignedNodesCount();
        juce::String txt;
        if (phaseCount > 0)
        {
            txt = isEn ? ("CALIBRATED " + juce::String(count) + " TRK | SYNCED " + juce::String(phaseCount) + " PHASE NODES")
                       : (MASTERFIX_STR("КАЛИБРОВАНО ") + juce::String(count) + MASTERFIX_STR(" ТРК | ФАЗИРОВАНО ") + juce::String(phaseCount) + MASTERFIX_STR(" УЗЛОВ"));
        }
        else
        {
            txt = isEn ? ("CALIBRATED " + juce::String(count) + " TRACKS")
                       : (MASTERFIX_STR("ОТКАЛИБРОВАНО ") + juce::String(count) + MASTERFIX_STR(" ТРЕКОВ"));
        }
        g.drawFittedText(txt, getLocalBounds(), juce::Justification::centred, 1);
    }
    else // Idle
    {
        // Metallic carbon background gradient
        juce::Colour fillTop = isMouseOver ? juce::Colour(0xff2d3644) : juce::Colour(0xff222934);
        juce::Colour fillBot = isMouseOver ? juce::Colour(0xff1e2530) : juce::Colour(0xff181f28);
        if (isButtonDown) { fillTop = juce::Colour(0xff151a22); fillBot = juce::Colour(0xff10151c); }

        juce::ColourGradient grad(fillTop, bounds.getCentreX(), bounds.getY(),
                                 fillBot, bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 12.0f);

        // Outline #30333A
        g.setColour(isMouseOver ? Colors::neonCyan.withAlpha(0.6f) : juce::Colour(0xff30333a));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 12.0f, isMouseOver ? 1.5f : 1.0f);

        // Top edge bevel
        g.setColour(juce::Colour(0x35ffffff));
        g.drawLine(bounds.getX() + 6.0f, bounds.getY() + 1.0f, bounds.getRight() - 6.0f, bounds.getY() + 1.0f, 1.0f);

        // Text: [ GLOBAL LEARN (INSTANT SCAN) ]
        g.setFont(getUnifiedFont(12.5f, true));
        g.setColour(isMouseOver ? Colors::mintWhite : juce::Colour(0xffdbe2ea));
        juce::String txt = isEn ? "[ GLOBAL LEARN (INSTANT SCAN) ]" : MASTERFIX_STR("[ МГНОВЕННЫЙ ОФФЛАЙН-СКАНЕР ВСЕХ ТРЕКОВ ]");
        g.drawFittedText(txt, getLocalBounds(), juce::Justification::centred, 1);
    }
}

// =============================================================================
// SegmentedModeBar Implementation (Shared Zero-UI Selector for Pump & AutoBalance)
// =============================================================================
StartModuleView::SegmentedModeBar::SegmentedModeBar(const char* titleEn, const char* titleRuUtf8,
                                                    std::initializer_list<const char*> labelsEn,
                                                    std::initializer_list<const char*> labelsRuUtf8)
    : labelEn(titleEn), labelRu(juce::String::fromUTF8(titleRuUtf8))
{
    for (const char* s : labelsEn) btnLabelsEn.emplace_back(s);
    for (const char* s : labelsRuUtf8) btnLabelsRu.emplace_back(juce::String::fromUTF8(s));
    buttonRects.resize(btnLabelsEn.size());
}

void StartModuleView::SegmentedModeBar::setSelectedMode(int modeIdx)
{
    const int maxIdx = std::max(0, static_cast<int>(btnLabelsEn.size()) - 1);
    const int clamped = std::clamp(modeIdx, 0, maxIdx);
    if (selectedMode != clamped)
    {
        selectedMode = clamped;
        repaint();
    }
}

void StartModuleView::SegmentedModeBar::mouseEnter(const juce::MouseEvent&)
{
    if (onHoverChanged)
        onHoverChanged(true);
}

void StartModuleView::SegmentedModeBar::mouseExit(const juce::MouseEvent&)
{
    if (hoveredBtn != -1)
    {
        hoveredBtn = -1;
        repaint();
    }
    if (onHoverChanged)
        onHoverChanged(false);
}

void StartModuleView::SegmentedModeBar::mouseMove(const juce::MouseEvent& e)
{
    int found = -1;
    for (size_t i = 0; i < buttonRects.size(); ++i)
    {
        if (buttonRects[i].contains(e.getPosition()))
        {
            found = static_cast<int>(i);
            break;
        }
    }
    if (found != hoveredBtn)
    {
        hoveredBtn = found;
        repaint();
    }
}

void StartModuleView::SegmentedModeBar::mouseUp(const juce::MouseEvent& e)
{
    if (!e.mouseWasDraggedSinceMouseDown())
    {
        for (size_t i = 0; i < buttonRects.size(); ++i)
        {
            if (buttonRects[i].contains(e.getPosition()))
            {
                const int idx = static_cast<int>(i);
                setSelectedMode(idx);
                if (onModeSelected)
                    onModeSelected(idx);
                break;
            }
        }
    }
}

void StartModuleView::SegmentedModeBar::resized()
{
    const int count = static_cast<int>(buttonRects.size());
    if (count <= 0)
        return;

    auto b = getLocalBounds().reduced(8, 5);
    const int labelW = std::clamp(b.getWidth() * 24 / 100, 145, 195);
    auto btnsArea = b.withTrimmedLeft(labelW + 8);
    const int gap = 6;
    const int btnW = (btnsArea.getWidth() - gap * (count - 1)) / count;

    for (int i = 0; i < count; ++i)
    {
        int x = btnsArea.getX() + i * (btnW + gap);
        int w = (i == count - 1) ? (btnsArea.getRight() - x) : btnW;
        buttonRects[(size_t)i] = juce::Rectangle<int>(x, btnsArea.getY(), w, btnsArea.getHeight());
    }
}

void StartModuleView::SegmentedModeBar::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    const bool isEn = AsanovSound::Localization::isEnglish();

    g.setColour(juce::Colour(0xff14171b));
    g.fillRoundedRectangle(bounds, 8.0f);
    g.setColour(juce::Colour(0xff273240));
    g.drawRoundedRectangle(bounds, 8.0f, 1.0f);

    auto inner = getLocalBounds().reduced(8, 5);
    const int labelW = std::clamp(inner.getWidth() * 24 / 100, 145, 195);
    juce::Rectangle<int> titleArea(inner.getX() + 4, inner.getY(), labelW - 6, inner.getHeight());
    g.setFont(getUnifiedFont(11.5f, true));
    g.setColour(Colors::mintWhite);
    g.drawFittedText(isEn ? labelEn : labelRu, titleArea, juce::Justification::centredLeft, 1, 0.75f);

    const juce::Colour neonAccent(0xff00d2ff);
    const int count = static_cast<int>(buttonRects.size());

    for (int i = 0; i < count; ++i)
    {
        auto r = buttonRects[(size_t)i].toFloat();
        const bool isActive = (selectedMode == i);
        const bool isHover  = (hoveredBtn == i);

        if (isActive)
        {
            juce::ColourGradient grad(juce::Colour(0xff10323f), r.getCentreX(), r.getY(),
                                      juce::Colour(0xff0b2029), r.getCentreX(), r.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(r, 6.0f);

            g.setColour(neonAccent);
            g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.6f);

            g.setColour(neonAccent.withAlpha(0.65f));
            g.drawLine(r.getX() + 6.0f, r.getY() + 1.0f, r.getRight() - 6.0f, r.getY() + 1.0f, 1.0f);
        }
        else
        {
            g.setColour(isHover ? juce::Colour(0xff262c35) : juce::Colour(0xff212328));
            g.fillRoundedRectangle(r, 6.0f);
            g.setColour(isHover ? neonAccent.withAlpha(0.55f) : juce::Colour(0xff30333a));
            g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);
        }

        g.setFont(getUnifiedFont(11.0f, true));
        g.setColour(isActive ? neonAccent : (isHover ? Colors::mintWhite : Colors::textMuted));
        const juce::String& btnTxt = isEn ? btnLabelsEn[(size_t)i] : btnLabelsRu[(size_t)i];
        g.drawFittedText(btnTxt, buttonRects[(size_t)i].reduced(4, 0), juce::Justification::centred, 1, 0.7f);
    }
}

// =============================================================================
// StartModuleView Implementation
// =============================================================================
StartModuleView::StartModuleView(MasterFixAudioProcessor& processor, juce::AudioProcessorValueTreeState& apvts)
    : processorRef(processor), apvtsRef(apvts),
      pumpSelector("MASTER PUMP",
                   "\xD0\x9D\xD0\x90\xD0\x9A\xD0\x90\xD0\xA7\xD0\x9A\xD0\x90 \xD0\x9C\xD0\x90\xD0\xA1\xD0\xA2\xD0\x95\xD0\xA0\xD0\x90",
                   { "OFF", "NATURAL", "MODERN", "HEAVY" },
                   { "\xD0\x91\xD0\x95\xD0\x97 \xD0\x9D\xD0\x90\xD0\x9A\xD0\x90\xD0\xA7\xD0\x9A\xD0\x98",
                     "\xD0\xA0\xD0\x9E\xD0\x9A",
                     "\xD0\x9F\xD0\x90\xD0\x9D\xD0\xA7",
                     "\xD0\x9C\xD0\x95\xD0\xA2\xD0\x90\xD0\x9B" }),
      autoBalanceSelector("AUTO MASTER",
                          "\xD0\x90\xD0\x92\xD0\xA2\xD0\x9E-\xD0\x9C\xD0\x90\xD0\xA1\xD0\xA2\xD0\x95\xD0\xA0",
                          { "OFF", "SOFT", "MATCH" },
                          { "\xD0\x92\xD0\xAB\xD0\x9A\xD0\x9B",
                            "\xD0\x9C\xD0\xAF\xD0\x93\xD0\x9A\xD0\x9E",
                            "\xD0\xA1\xD0\xA2\xD0\x90\xD0\x9D\xD0\x94\xD0\x90\xD0\xA0\xD0\xA2" })
{
    learnBtn.onClick = [this]()
    {
        AsanovSound::InterPluginOfflineScanner::getInstance().executeInstantOfflineScan();
    };
    addAndMakeVisible(learnBtn);

    chorusCard.onClick = [this]()
    {
        processorRef.setAutoChorusLiftEnabled(!processorRef.isAutoChorusLiftEnabled());
    };
    chorusCard.onHoverChanged = [this](bool hovered)
    {
        if (onChorusHoverChanged)
            onChorusHoverChanged(hovered);
    };
    addAndMakeVisible(chorusCard);

    pumpSelector.setSelectedMode(processorRef.getMasterPumpMode());
    autoBalanceSelector.setSelectedMode(processorRef.getAutoBalanceMode());
    pumpSelector.onModeSelected = [this](int modeIdx)
    {
        processorRef.setMasterPumpMode(modeIdx);
    };
    pumpSelector.onHoverChanged = [this](bool hovered)
    {
        if (onPumpHoverChanged)
            onPumpHoverChanged(hovered);
    };
    addAndMakeVisible(pumpSelector);

    autoBalanceSelector.setSelectedMode(processorRef.getAutoBalanceMode());
    autoBalanceSelector.onModeSelected = [this](int modeIdx)
    {
        processorRef.setAutoBalanceMode(modeIdx);
    };
    autoBalanceSelector.onHoverChanged = [this](bool hovered)
    {
        if (onAutoBalanceHoverChanged)
            onAutoBalanceHoverChanged(hovered);
    };
    addAndMakeVisible(autoBalanceSelector);

    // Clean Mud Slider (Under-the-hood auto parameter)
    cleanMudSlider.setSliderStyle(juce::Slider::LinearVertical);
    cleanMudSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    cleanMudSlider.setLookAndFeel(&cleanMudLaf);
    cleanMudAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvtsRef, "clean_mud", cleanMudSlider);
    cleanMudSlider.onValueChange = [this]() { repaint(); };
    cleanMudSlider.setVisible(false);

    // Stereo Air Slider (Under-the-hood auto parameter)
    stereoAirSlider.setSliderStyle(juce::Slider::LinearVertical);
    stereoAirSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    stereoAirSlider.setLookAndFeel(&stereoAirLaf);
    stereoAirAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvtsRef, "stereo_air", stereoAirSlider);
    stereoAirSlider.onValueChange = [this]() { repaint(); };
    stereoAirSlider.setVisible(false);

    startTimerHz(30);
}

StartModuleView::~StartModuleView()
{
    stopTimer();
    onChorusHoverChanged = nullptr;
    onPumpHoverChanged = nullptr;
    onAutoBalanceHoverChanged = nullptr;
    chorusCard.onHoverChanged = nullptr;
    pumpSelector.onHoverChanged = nullptr;
    pumpSelector.onModeSelected = nullptr;
    autoBalanceSelector.onHoverChanged = nullptr;
    autoBalanceSelector.onModeSelected = nullptr;
    cleanMudAttachment.reset();
    stereoAirAttachment.reset();

    cleanMudSlider.setLookAndFeel(nullptr);
    stereoAirSlider.setLookAndFeel(nullptr);
}

void StartModuleView::timerCallback()
{
    auto& scanner = AsanovSound::InterPluginOfflineScanner::getInstance();
    scanner.checkDoneTimeout();

    auto state = scanner.getState();
    int count = scanner.getCalibratedTracksCount();
    learnBtn.setScanState(state, count);

    chorusCard.setChorusStatus(processorRef.isAutoChorusLiftEnabled(), processorRef.isChorusActive());
    pumpSelector.setSelectedMode(processorRef.getMasterPumpMode());
    autoBalanceSelector.setSelectedMode(processorRef.getAutoBalanceMode());

    const bool isEn = AsanovSound::Localization::isEnglish();
    if (isEn != cachedIsEnglish)
    {
        cachedIsEnglish = isEn;
        repaint();
    }

    int currentProf = 1;
    if (auto* p = apvtsRef.getRawParameterValue("genre_profile"))
        currentProf = std::clamp(static_cast<int>(std::round(p->load())), 0, 2);

    if (currentProf != cachedProfileIdx)
    {
        cachedProfileIdx = currentProf;
        repaint();
    }

    float mudVal = (float)cleanMudSlider.getValue();
    float airVal = (float)stereoAirSlider.getValue();
    if (std::abs(mudVal - cachedCleanMud) > 0.05f || std::abs(airVal - cachedStereoAir) > 0.05f)
    {
        cachedCleanMud = mudVal;
        cachedStereoAir = airVal;
        repaint();
    }

    auto health = AsanovSound::InterPluginGlobalHub::getInstance().getSessionHealthSummary();
    if (health.totalInstances != cachedHealth.totalInstances ||
        health.uncalibratedCount != cachedHealth.uncalibratedCount ||
        health.monoErrorCount != cachedHealth.monoErrorCount ||
        health.inputOverloadCount != cachedHealth.inputOverloadCount ||
        health.hasKick != cachedHealth.hasKick ||
        health.hasBass != cachedHealth.hasBass ||
        health.bassSidechainLinked != cachedHealth.bassSidechainLinked ||
        health.drumCount != cachedHealth.drumCount ||
        health.guitarCount != cachedHealth.guitarCount ||
        health.vocalCount != cachedHealth.vocalCount ||
        health.othersCount != cachedHealth.othersCount)
    {
        cachedHealth = health;
        repaint();
    }
}

void StartModuleView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const bool isEn = AsanovSound::Localization::isEnglish();

    // 1. Dark Main Card Panel (#212328)
    auto cardArea = bounds.reduced(8.0f);
    juce::ColourGradient cardGrad(juce::Colour(0xff212429), cardArea.getCentreX(), cardArea.getY(),
                                 juce::Colour(0xff181a1e), cardArea.getCentreX(), cardArea.getBottom(), false);
    g.setGradientFill(cardGrad);
    g.fillRoundedRectangle(cardArea, 10.0f);

    // Subtle Outer Border (#30333A)
    g.setColour(juce::Colour(0xff30333a));
    g.drawRoundedRectangle(cardArea.reduced(0.5f), 10.0f, 1.0f);

    // Top Glowing Accent Line
    float topW = cardArea.getWidth() * 0.40f;
    float topX = cardArea.getX() + (cardArea.getWidth() - topW) * 0.5f;
    auto topAccent = juce::Rectangle<float>(topX, cardArea.getY(), topW, 3.0f);
    g.setColour(Colors::neonCyan.withAlpha(0.40f));
    g.fillRoundedRectangle(topAccent.expanded(1.0f, 1.0f), 2.0f);
    g.setColour(Colors::neonCyan);
    g.fillRoundedRectangle(topAccent, 1.5f);

    // 2. Banner Header (Updated prominent instruction text, 2 lines)
    g.setFont(getUnifiedFont(12.5f, true));
    g.setColour(Colors::neonCyan);
    juce::String bannerTitle = isEn
        ? "Click the button below to auto-align drum phases and calibrate input levels of all project tracks for optimal plugin performance."
        : MASTERFIX_STR("Нажмите кнопку ниже для автоматической подстройки фаз барабанных дорожек и калибровки входящего уровня сигнала каждой дорожки в проекте для правильной работы плагина.");
    g.drawFittedText(bannerTitle, juce::Rectangle<int>(cardArea.getX() + 20, cardArea.getY() + 8, cardArea.getWidth() - 40, 36),
                     juce::Justification::centred, 2, 0.85f);

    // -------------------------------------------------------------------------
    // Main Content: 2 Cards Side-by-Side (Profile Card + Session Health Monitor)
    // -------------------------------------------------------------------------
    const int contentY = autoBalanceSelector.getBottom() + 8;
    const int contentH = (int)cardArea.getBottom() - contentY - 8;
    const int totalContentW = (int)cardArea.getWidth() - 16;
    const int gap = 12;
    const int cardW = (totalContentW - gap) / 2;
    const int leftX = (int)cardArea.getX() + 8;
    const int rightX = leftX + cardW + gap;
    const int rightW = totalContentW - cardW - gap;

    auto specRect = juce::Rectangle<float>((float)leftX, (float)contentY, (float)cardW, (float)contentH);
    auto healthRect = juce::Rectangle<float>((float)rightX, (float)contentY, (float)rightW, (float)contentH);

    // =========================================================================
    // LEFT CARD: Master Bus Foundation Profile Chassis
    // =========================================================================
    g.setColour(juce::Colour(0xff14171b));
    g.fillRoundedRectangle(specRect, 8.0f);
    g.setColour(juce::Colour(0xff273240));
    g.drawRoundedRectangle(specRect.reduced(0.5f), 8.0f, 1.0f);

    const int profileIdx = std::clamp(cachedProfileIdx, 0, 2);
    juce::Colour profileAccent = (profileIdx == 0) ? Colors::accentRed
                               : (profileIdx == 1) ? Colors::neonCyan
                                                   : Colors::accentAmber;

    // Top accent line on profile card
    g.setColour(profileAccent);
    g.fillRoundedRectangle(specRect.getX() + 8.0f, specRect.getY(), specRect.getWidth() - 16.0f, 2.5f, 1.0f);

    // Profile Title
    g.setFont(getUnifiedFont(14.5f, true));
    g.setColour(Colors::mintWhite);
    juce::String profileHeader = "";
    if (profileIdx == 0)
        profileHeader = isEn ? "PROFILE: MODERN METAL / CORE"
                             : MASTERFIX_STR("ПРОФИЛЬ: MODERN METAL / CORE");
    else if (profileIdx == 1)
        profileHeader = isEn ? "PROFILE: HARD / RADIO ROCK"
                             : MASTERFIX_STR("ПРОФИЛЬ: HARD / RADIO ROCK");
    else
        profileHeader = isEn ? "PROFILE: VINTAGE / INDIE / STONER"
                             : MASTERFIX_STR("ПРОФИЛЬ: VINTAGE / INDIE / STONER");

    g.drawFittedText(profileHeader, juce::Rectangle<int>((int)specRect.getX() + 16, (int)specRect.getY() + 14, (int)specRect.getWidth() - 32, 22),
                     juce::Justification::centredLeft, 1);

    g.setFont(getUnifiedFont(11.0f, false));
    g.setColour(profileAccent.withAlpha(0.85f));
    juce::String profileSub = "";
    if (profileIdx == 0)
        profileSub = isEn ? "Drop A / Drop C Tuning, Djent, Deathcore, Modern Metal"
                          : MASTERFIX_STR("Строй Drop A / Drop C, Джент, Деткор, Модерн-метал");
    else if (profileIdx == 1)
        profileSub = isEn ? "Universal Standard, Modern Rock, Grunge, Pop-Punk"
                          : MASTERFIX_STR("Универсальный стандарт, Модерн-рок, Гранж, Поп-панк");
    else
        profileSub = isEn ? "70s Classic Rock, Vinyl Standard, Analog Warmth"
                          : MASTERFIX_STR("Классический рок 70-х, Винил-стандарт, Теплый аналог");

    g.drawFittedText(profileSub, juce::Rectangle<int>((int)specRect.getX() + 16, (int)specRect.getY() + 38, (int)specRect.getWidth() - 32, 16),
                     juce::Justification::centredLeft, 1);

    // Divider line
    g.setColour(juce::Colour(0xff222a36));
    g.drawHorizontalLine((int)specRect.getY() + 60, specRect.getX() + 12.0f, specRect.getRight() - 12.0f);

    // Enlarged descriptive text block
    float descY = specRect.getY() + 72.0f;
    float descH = specRect.getBottom() - descY - 16.0f;
    juce::String descText = "";

    if (profileIdx == 0)
    {
        descText = isEn
            ? "Surgical clarity and punch for fast riffs and modern high-gain guitars.\n\n"
              "• Infrasonic HPF cuts sub-rumble below 35 Hz (18 dB/oct).\n"
              "• Mono-Maker locks sub-bass (85 Hz, 48 dB/oct) while preserving wide stereo guitars.\n"
              "• Mid punch (125 Hz) + growl (1.35 kHz) with 320 Hz mud cleanup.\n"
              "• 17.0 kHz LPF and +1.5 dB Side contour widen the stereo image cleanly."
            : MASTERFIX_STR("Хирургическая плотность и читаемость для быстрых риффов и тяжелых строев.\n\n"
              "• Инфразвуковой срез 18 дБ/окт убирает саб-гул ниже 35 Гц.\n"
              "• Моно-мейкер 48 дБ/окт собирает саб (85 Гц) в центр, сохраняя широкое стерео гитар.\n"
              "• Плотный толчок (125 Гц), рык середины (1.35 кГц) и расчистка мути на 320 Гц.\n"
              "• LPF 17.0 кГц и +1.5 дБ поддержки Side раскрывают панораму микса.");
    }
    else if (profileIdx == 1)
    {
        descText = isEn
            ? "Universal studio standard for hard rock, radio rock, pop-punk and grunge.\n\n"
              "• Cleans infrasonic rumble and DC below 35 Hz (18 dB/oct).\n"
              "• Centers sub-bass in 100% mono up to 90 Hz (48 dB/oct) without narrowing guitars.\n"
              "• Reinforces chest punch (+1.0 dB @ 125 Hz) and upper-mid drive (+1.2 dB @ 1.35 kHz).\n"
              "• Cleans mud at 280 Hz, widens Side (+1.5 dB) and smooths ultra-highs at 17.5 kHz."
            : MASTERFIX_STR("Универсальный студийный стандарт для хард-рока, поп-рока и гранжа.\n\n"
              "• Очищает инфра-низ и лишний саб-гул ниже 35 Гц (18 дБ/окт).\n"
              "• Центрирует саб-бас в 100% моно до 90 Гц (48 дБ/окт), не сужая гитары и томы.\n"
              "• Уплотняет грудной панч (+1.0 дБ @ 125 Гц) и читаемость середины (+1.2 дБ @ 1.35 кГц).\n"
              "• Расчищает муть (280 Гц), расширяет Side (+1.5 дБ) и смягчает 17.5 кГц.");
    }
    else
    {
        descText = isEn
            ? "Warm vintage foundation recreating analog tape and vinyl pressing response.\n\n"
              "• Gentle 33 Hz roll-off (12 dB/oct).\n"
              "• Classic vinyl-master mono bass crossover at 100 Hz (48 dB/oct).\n"
              "• Warm low-mid presence lift (+1.5 dB @ 125 Hz) and gentle +1.0 dB Side warmth.\n"
              "• Softening dip at 3.8 kHz and 16.0 kHz high cut to tame vintage cab harshness."
            : MASTERFIX_STR("Теплый винтажный фундамент в стиле классического рока 70-х, ленты и винила.\n\n"
              "• Плавный спад инфра-низа (33 Гц, 12 дБ/окт).\n"
              "• Сведение саб-баса в чистое моно до 100 Гц (классический винил-стандарт 48 дБ/окт).\n"
              "• Теплый ламповый подъем на 125 Гц (+1.5 дБ) и +1.0 дБ широты Side.\n"
              "• Мягкое сглаживание резкости гитар на 3.8 кГц и срез верха на 16.0 кГц.");
    }

    g.setFont(getUnifiedFont(13.0f, false));
    g.setColour(juce::Colour(0xffdbe2ea));
    g.drawFittedText(descText, juce::Rectangle<int>((int)specRect.getX() + 16, (int)descY, (int)specRect.getWidth() - 32, (int)descH),
                     juce::Justification::topLeft, 12, 0.85f);

    // =========================================================================
    // RIGHT CARD: Session Health Monitor
    // =========================================================================
    g.setColour(juce::Colour(0xff14171b));
    g.fillRoundedRectangle(healthRect, 8.0f);
    g.setColour(juce::Colour(0xff273240));
    g.drawRoundedRectangle(healthRect.reduced(0.5f), 8.0f, 1.0f);

    // Top emerald accent line on health card
    g.setColour(Colors::accentGreen);
    g.fillRoundedRectangle(healthRect.getX() + 8.0f, healthRect.getY(), healthRect.getWidth() - 16.0f, 2.5f, 1.0f);

    // Header
    g.setFont(getUnifiedFont(14.5f, true));
    g.setColour(Colors::mintWhite);
    juce::String healthHeader = isEn ? "SESSION HEALTH MONITOR"
                                     : MASTERFIX_STR("ДИАГНОСТИКА СЕССИИ // HEALTH MONITOR");
    g.drawFittedText(healthHeader, juce::Rectangle<int>((int)healthRect.getX() + 16, (int)healthRect.getY() + 14, (int)healthRect.getWidth() - 32, 22),
                     juce::Justification::centredLeft, 1);

    g.setFont(getUnifiedFont(11.0f, false));
    g.setColour(Colors::accentGreen.withAlpha(0.85f));
    juce::String healthSub = isEn ? "Live project routing, sidechain and headroom verification"
                                  : MASTERFIX_STR("Сквозной контроль связок, калибровки и маршрутизации");
    g.drawFittedText(healthSub, juce::Rectangle<int>((int)healthRect.getX() + 16, (int)healthRect.getY() + 38, (int)healthRect.getWidth() - 32, 16),
                     juce::Justification::centredLeft, 1);

    // Divider line
    g.setColour(juce::Colour(0xff222a36));
    g.drawHorizontalLine((int)healthRect.getY() + 60, healthRect.getX() + 12.0f, healthRect.getRight() - 12.0f);

    // 4 Diagnostic Rows
    auto drawHealthRow = [&](float rx, float ry, float rw, float rh,
                             juce::Colour dotCol,
                             const juce::String& title,
                             const juce::String& status)
    {
        auto rowBounds = juce::Rectangle<float>(rx, ry, rw, rh);
        g.setColour(juce::Colour(0xff181d24));
        g.fillRoundedRectangle(rowBounds, 6.0f);
        g.setColour(juce::Colour(0xff273341));
        g.drawRoundedRectangle(rowBounds.reduced(0.5f), 6.0f, 1.0f);

        // Indicator Glowing Dot (10x10)
        g.setColour(dotCol.withAlpha(0.35f));
        g.fillEllipse(rowBounds.getX() + 10.0f, rowBounds.getY() + (rh - 14.0f) * 0.5f, 14.0f, 14.0f);
        g.setColour(dotCol);
        g.fillEllipse(rowBounds.getX() + 12.0f, rowBounds.getY() + (rh - 10.0f) * 0.5f, 10.0f, 10.0f);

        // Title
        g.setFont(getUnifiedFont(10.5f, true));
        g.setColour(Colors::textMuted);
        g.drawFittedText(title, juce::Rectangle<int>((int)rowBounds.getX() + 32, (int)rowBounds.getY() + 6, (int)rowBounds.getWidth() - 40, 15),
                         juce::Justification::centredLeft, 1);

        // Status message
        g.setFont(getUnifiedFont(11.5f, true));
        g.setColour((dotCol == Colors::accentRed) ? juce::Colour(0xffff453a)
                  : (dotCol == Colors::accentAmber) ? juce::Colour(0xffffb74d)
                  : Colors::mintWhite);
        g.drawFittedText(status, juce::Rectangle<int>((int)rowBounds.getX() + 32, (int)rowBounds.getY() + 22, (int)rowBounds.getWidth() - 40, (int)rh - 26),
                         juce::Justification::topLeft, 2, 0.85f);
    };

    float rowY = healthRect.getY() + 72.0f;
    float totalRowsH = healthRect.getBottom() - rowY - 14.0f;
    float rowGap = 8.0f;
    float rowH = (totalRowsH - (rowGap * 3.0f)) / 4.0f;
    float rowW = healthRect.getWidth() - 24.0f;
    float rowX = healthRect.getX() + 12.0f;

    // Row 1: Kick ➔ Bass Sidechain
    {
        juce::Colour scCol = Colors::accentGreen;
        juce::String scTitle = isEn ? "KICK ➔ BASS SIDECHAIN LINK" : MASTERFIX_STR("СВЯЗКА БОЧКА ➔ БАС (SIDECHAIN)");
        juce::String scStatus = "";

        if (cachedHealth.hasKick && cachedHealth.hasBass && cachedHealth.bassSidechainLinked)
        {
            scCol = Colors::accentGreen;
            scStatus = isEn ? "Kick + Bass (Sidechain) linked & dynamic ducking active"
                            : MASTERFIX_STR("Связка Бочка + Бас (Sidechain) активна, дакинг работает");
        }
        else if (cachedHealth.hasKick && (!cachedHealth.hasBass || !cachedHealth.bassSidechainLinked))
        {
            scCol = Colors::accentAmber;
            scStatus = isEn ? "Kick detected, Bass not linked to sidechain (check GuitarFIX)"
                            : MASTERFIX_STR("Бочка обнаружена, Бас не подключен к сайдчейну (проверьте GuitarFIX)");
        }
        else if (cachedHealth.hasBass && !cachedHealth.hasKick)
        {
            scCol = Colors::accentAmber;
            scStatus = isEn ? "Bass detected, Kick not found in project (open DrumFIX Kick)"
                            : MASTERFIX_STR("Бас обнаружен, Бочка не найдена в проекте (откройте DrumFIX Kick)");
        }
        else
        {
            scCol = Colors::textMuted;
            scStatus = isEn ? "Waiting for DrumFIX (Kick) and GuitarFIX (Bass) in project"
                            : MASTERFIX_STR("Ожидание появления Бочки (DrumFIX) и Баса (GuitarFIX) в проекте");
        }
        drawHealthRow(rowX, rowY, rowW, rowH, scCol, scTitle, scStatus);
    }

    // Row 2: Level Calibration (Global Learn)
    {
        rowY += rowH + rowGap;
        juce::Colour calCol = Colors::accentGreen;
        juce::String calTitle = isEn ? "INPUT CALIBRATION (GLOBAL LEARN)" : MASTERFIX_STR("КАЛИБРОВКА ВХОДНЫХ УРОВНЕЙ (GLOBAL LEARN)");
        juce::String calStatus = "";

        if (cachedHealth.uncalibratedCount > 0)
        {
            calCol = Colors::accentAmber;
            calStatus = isEn ? juce::String::formatted("Uncalibrated tracks detected (%d) — click button above", cachedHealth.uncalibratedCount)
                             : MASTERFIX_STR("Обнаружены неоткалиброванные дорожки (") + juce::String(cachedHealth.uncalibratedCount) + MASTERFIX_STR(") — нажмите кнопку выше");
        }
        else if (cachedHealth.totalInstances > 0)
        {
            calCol = Colors::accentGreen;
            calStatus = isEn ? "All track input trims calibrated for optimal DSP headroom"
                             : MASTERFIX_STR("Входные уровни всех дорожек проекта откалиброваны");
        }
        else
        {
            calCol = Colors::textMuted;
            calStatus = isEn ? "Waiting for track plugins in project"
                             : MASTERFIX_STR("Ожидание подключения дорожек в проекте");
        }
        drawHealthRow(rowX, rowY, rowW, rowH, calCol, calTitle, calStatus);
    }

    // Row 3: Key Mix Groups
    {
        rowY += rowH + rowGap;
        juce::Colour grpCol = Colors::accentGreen;
        juce::String grpTitle = isEn ? "KEY MIX GROUPS" : MASTERFIX_STR("КЛЮЧЕВЫЕ ГРУППЫ МИКСА");
        juce::String grpStatus = "";

        bool hasDrums = (cachedHealth.drumCount > 0);
        bool hasBass = cachedHealth.hasBass;
        bool hasGtrs = (cachedHealth.guitarCount > 0);
        bool hasVocs = (cachedHealth.vocalCount > 0);

        if (hasDrums && hasBass && hasGtrs && hasVocs)
        {
            grpCol = Colors::accentGreen;
            grpStatus = isEn ? "All key groups (Drums, Bass, Guitars, Vocals) active"
                             : MASTERFIX_STR("Все ключевые группы (Ударные, Бас, Гитары, Вокал) активны");
        }
        else if (cachedHealth.totalInstances == 0)
        {
            grpCol = Colors::textMuted;
            grpStatus = isEn ? "No active track plugins detected in session"
                             : MASTERFIX_STR("В проекте пока не обнаружено открытых плагинов дорожек");
        }
        else
        {
            grpCol = Colors::accentAmber;
            juce::StringArray missing;
            if (!hasDrums) missing.add(isEn ? "Drums (DrumFIX)" : MASTERFIX_STR("Ударные (DrumFIX)"));
            if (!hasBass) missing.add(isEn ? "Bass (GuitarFIX)" : MASTERFIX_STR("Бас (GuitarFIX)"));
            if (!hasGtrs) missing.add(isEn ? "Guitars (GuitarFIX)" : MASTERFIX_STR("Гитары (GuitarFIX)"));
            if (!hasVocs) missing.add(isEn ? "Vocal (VocalFIX)" : MASTERFIX_STR("Вокал (VocalFIX)"));

            grpStatus = (isEn ? "Missing in project: " : MASTERFIX_STR("В проекте не хватает: ")) + missing.joinIntoString(", ");
        }
        drawHealthRow(rowX, rowY, rowW, rowH, grpCol, grpTitle, grpStatus);
    }

    // Row 4: Routing & Headroom Audit
    {
        rowY += rowH + rowGap;
        juce::Colour rtgCol = Colors::accentGreen;
        juce::String rtgTitle = isEn ? "ROUTING & HEADROOM AUDIT" : MASTERFIX_STR("МАРШРУТИЗАЦИЯ И ПЕРЕГРУЗКА");
        juce::String rtgStatus = "";

        if (cachedHealth.monoErrorCount > 0)
        {
            rtgCol = Colors::accentRed;
            rtgStatus = isEn
                ? juce::String::formatted("⚠ Warning: %d track(s) in Mono instead of Stereo (check Footer)", cachedHealth.monoErrorCount)
                : (MASTERFIX_STR("⚠ Внимание: на ") + juce::String(cachedHealth.monoErrorCount) + MASTERFIX_STR(" дорожках Моно вместо Стерео (проверьте Footer)"));
        }
        else if (cachedHealth.inputOverloadCount > 0)
        {
            rtgCol = Colors::accentRed;
            rtgStatus = isEn
                ? juce::String::formatted("⚠ Warning: %d track(s) have input clipping (lower clip gain)", cachedHealth.inputOverloadCount)
                : (MASTERFIX_STR("⚠ Перегрузка: на ") + juce::String(cachedHealth.inputOverloadCount) + MASTERFIX_STR(" дорожках клиппинг входа (уменьшите гейн)"));
        }
        else if (cachedHealth.totalInstances > 0)
        {
            rtgCol = Colors::accentGreen;
            rtgStatus = isEn ? "Channel routing and input headroom OK across all tracks"
                             : MASTERFIX_STR("Маршрутизация каналов и уровни в норме по всему проекту");
        }
        else
        {
            rtgCol = Colors::textMuted;
            rtgStatus = isEn ? "Awaiting session track plugins"
                             : MASTERFIX_STR("Ожидание дорожек проекта");
        }
        drawHealthRow(rowX, rowY, rowW, rowH, rtgCol, rtgTitle, rtgStatus);
    }
}

void StartModuleView::resized()
{
    auto cardArea = getLocalBounds().reduced(8);

    // Top Action Row: [ LEARN BUTTON ] + [ AUTO-CHORUS LIFT CARD ]
    const int gap = 12;
    const int btnH = 42;
    const int btnY = cardArea.getY() + 46;

    const int totalRowW = std::min((int)cardArea.getWidth() - 32, 780);
    const int chorusCardW = std::clamp(totalRowW * 42 / 100, 260, 330);
    const int learnBtnW = totalRowW - chorusCardW - gap;
    const int startX = cardArea.getX() + (cardArea.getWidth() - totalRowW) / 2;

    learnBtn.setBounds(startX, btnY, learnBtnW, btnH);
    chorusCard.setBounds(startX + learnBtnW + gap, btnY, chorusCardW, btnH);

    // 4-Position Master Pump Selector Row & 3-Position Auto Master Balance Row
    const int pumpY = btnY + btnH + 6;
    const int barH  = 35;
    pumpSelector.setBounds(startX, pumpY, totalRowW, barH);
    autoBalanceSelector.setBounds(startX, pumpY + barH + 5, totalRowW, barH);

    // Hidden Macro Sliders (Parameters applied under the hood)
    cleanMudSlider.setBounds(0, 0, 0, 0);
    stereoAirSlider.setBounds(0, 0, 0, 0);
}

} // namespace MasterFixUI
