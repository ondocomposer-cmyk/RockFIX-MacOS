#include "MasterView.h"
#include "../PluginProcessor.h"
#include "../Common/Localization.h"
#include <cmath>

namespace MasterFixUI
{

// =============================================================================
// StartScanCard Implementation
// =============================================================================
MasterView::StartScanCard::ScanButton::ScanButton()
    : juce::Button("ScanButton")
{
    setClickingTogglesState(false);
}

void MasterView::StartScanCard::ScanButton::setScanState(AsanovSound::OfflineScannerState state, int count)
{
    if (currentState != state || calibratedCount != count)
    {
        currentState = state;
        calibratedCount = count;
        repaint();
    }
}

void MasterView::StartScanCard::ScanButton::paintButton(juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    auto bounds = getLocalBounds().toFloat().reduced(1.0f);
    const bool isEn = AsanovSound::Localization::isEnglish();

    if (currentState == AsanovSound::OfflineScannerState::Scanning)
    {
        pulsePhase += 0.08f;
        if (pulsePhase > juce::MathConstants<float>::twoPi)
            pulsePhase -= juce::MathConstants<float>::twoPi;

        float alphaGlow = 0.55f + 0.35f * std::sin(pulsePhase);

        juce::ColourGradient grad(Colors::neonCyan.withAlpha(0.35f * alphaGlow), bounds.getCentreX(), bounds.getY(),
                                 juce::Colour(0xff122b38), bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 10.0f);

        g.setColour(Colors::neonCyan.withAlpha(alphaGlow));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 2.0f);

        g.setFont(getUnifiedFont(13.5f, true));
        g.setColour(Colors::mintWhite);
        juce::String txt = isEn ? "SCANNING PROJECT TRACKS..." : MASTERFIX_STR("СКАНИРОВАНИЕ ДОРОЖЕК ПРОЕКТА...");
        g.drawFittedText(txt, getLocalBounds(), juce::Justification::centred, 1);
    }
    else if (currentState == AsanovSound::OfflineScannerState::Done)
    {
        juce::ColourGradient grad(juce::Colour(0xff183a2c), bounds.getCentreX(), bounds.getY(),
                                 juce::Colour(0xff0d2218), bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 10.0f);

        g.setColour(Colors::accentGreen);
        g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.8f);

        g.setFont(getUnifiedFont(13.5f, true));
        g.setColour(Colors::mintWhite);
        juce::String txt = isEn ? ("CALIBRATED " + juce::String(calibratedCount) + " TRACKS")
                                : (MASTERFIX_STR("ОТКАЛИБРОВАНО ") + juce::String(calibratedCount) + MASTERFIX_STR(" ТРЕКОВ"));
        g.drawFittedText(txt, getLocalBounds(), juce::Justification::centred, 1);
    }
    else // Idle
    {
        juce::Colour fillTop = isMouseOver ? juce::Colour(0xff2d3644) : juce::Colour(0xff222934);
        juce::Colour fillBot = isMouseOver ? juce::Colour(0xff1e2530) : juce::Colour(0xff181f28);
        if (isButtonDown) { fillTop = juce::Colour(0xff151a22); fillBot = juce::Colour(0xff10151c); }

        juce::ColourGradient grad(fillTop, bounds.getCentreX(), bounds.getY(),
                                 fillBot, bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(bounds, 10.0f);

        g.setColour(isMouseOver ? Colors::neonCyan.withAlpha(0.6f) : juce::Colour(0xff30333a));
        g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, isMouseOver ? 1.5f : 1.0f);

        g.setColour(juce::Colour(0x35ffffff));
        g.drawLine(bounds.getX() + 6.0f, bounds.getY() + 1.0f, bounds.getRight() - 6.0f, bounds.getY() + 1.0f, 1.0f);

        g.setFont(getUnifiedFont(13.5f, true));
        g.setColour(isMouseOver ? Colors::mintWhite : juce::Colour(0xffdbe2ea));
        juce::String txt = isEn ? "[ GLOBAL LEARN (INSTANT SCAN) ]" : MASTERFIX_STR("[ МГНОВЕННЫЙ ОФФЛАЙН-СКАНЕР ВСЕХ ТРЕКОВ ]");
        g.drawFittedText(txt, getLocalBounds(), juce::Justification::centred, 1);
    }
}

MasterView::StartScanCard::StartScanCard()
{
    scanBtn.onClick = []()
    {
        AsanovSound::InterPluginOfflineScanner::getInstance().executeInstantOfflineScan();
    };
    addAndMakeVisible(scanBtn);
}

void MasterView::StartScanCard::setScanState(AsanovSound::OfflineScannerState state, int count)
{
    currentState = state;
    calibratedCount = count;
    scanBtn.setScanState(state, count);
    repaint();
}

void MasterView::StartScanCard::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const bool isEn = (currentLang == 1);

    // Dark Slate Card Gradient
    juce::ColourGradient cardGrad(juce::Colour(0xff181d25), bounds.getCentreX(), bounds.getY(),
                                 juce::Colour(0xff12161c), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(cardGrad);
    g.fillRoundedRectangle(bounds, 10.0f);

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

    // Header Title
    g.setFont(getUnifiedFont(14.0f, true));
    g.setColour(Colors::mintWhite);
    juce::String title = isEn ? "ECOSYSTEM CALIBRATION STATUS" : MASTERFIX_STR("СТАТУС КАЛИБРОВКИ ЭКОСИСТЕМЫ");
    g.drawFittedText(title, juce::Rectangle<int>(16, 10, (int)bounds.getWidth() - 32, 20), juce::Justification::centredLeft, 1);

    // Subtitle
    g.setFont(getUnifiedFont(10.5f, false));
    g.setColour(Colors::textMuted);
    juce::String sub = isEn ? "Zero-Playback direct audio buffer gain staging" : MASTERFIX_STR("Прямое выравнивание гейн-стейджинга без проигрывания");
    g.drawFittedText(sub, juce::Rectangle<int>(16, 28, (int)bounds.getWidth() - 32, 16), juce::Justification::centredLeft, 1);

    // 2 Telemetry Target Boxes below scanBtn
    float boxY = scanBtn.getBottom() + 14.0f;
    float boxW = (bounds.getWidth() - 40.0f) * 0.5f;
    float boxH = 44.0f;

    auto drawTelemBox = [&](float x, float y, float w, float h, const juce::String& bTitle, const juce::String& bVal, juce::Colour col)
    {
        auto br = juce::Rectangle<float>(x, y, w, h);
        g.setColour(juce::Colour(0xff14171b));
        g.fillRoundedRectangle(br, 6.0f);
        g.setColour(juce::Colour(0xff293442));
        g.drawRoundedRectangle(br.reduced(0.5f), 6.0f, 1.0f);

        g.setFont(getUnifiedFont(10.0f, true));
        g.setColour(Colors::textMuted);
        g.drawFittedText(bTitle, juce::Rectangle<int>((int)br.getX() + 10, (int)br.getY() + 3, (int)br.getWidth() - 20, 16),
                         juce::Justification::centredLeft, 1);

        g.setFont(getUnifiedFont(12.5f, true));
        g.setColour(col);
        g.drawFittedText(bVal, juce::Rectangle<int>((int)br.getX() + 10, (int)br.getY() + 19, (int)br.getWidth() - 20, 18),
                         juce::Justification::centredLeft, 1);
    };

    drawTelemBox(16.0f, boxY, boxW, boxH,
                 isEn ? "NOMINAL SIGNAL (RMS)" : MASTERFIX_STR("НОМИНАЛЬНЫЙ RMS"),
                 "-18.0 dBFS", Colors::neonCyan);
    drawTelemBox(16.0f + boxW + 8.0f, boxY, boxW, boxH,
                 isEn ? "TARGET HEADROOM (PEAK)" : MASTERFIX_STR("ЦЕЛЕВОЙ ПИК (PEAK)"),
                 "-6.0 dBFS", Colors::accentGreen);

    // Explanatory Studio Description
    float textY = boxY + boxH + 10.0f;
    float textH = bounds.getBottom() - textY - 10.0f;
    g.setFont(getUnifiedFont(11.0f, false));
    g.setColour(juce::Colour(0xffc8d2dc));
    juce::String descText = isEn
        ? "Instant Global Learn operates entirely offline without requiring playback in your DAW. By reading project clip peaks and RMS energy in 0.2-0.5s, it normalizes DrumFIX, GuitarFIX, BassFIX and VocalFIX into uniform gain staging, eliminating track level spikes and ensuring optimal headroom for the master bus."
        : MASTERFIX_STR("Мгновенный офлайн-сканер работает без необходимости включать воспроизведение в DAW. Считывая пики и RMS дорожек проекта за 0.2–0.5 с, сканер выравнивает входные уровни DrumFIX, GuitarFIX, BassFIX и VocalFIX в идеальный гейн-стейджинг, предотвращая клиппирование и обеспечивая оптимальный хэдрум мастер-шины.");

    g.drawFittedText(descText, juce::Rectangle<int>(16, (int)textY, (int)bounds.getWidth() - 32, (int)textH),
                     juce::Justification::topLeft, 5, 0.85f);
}

void MasterView::StartScanCard::resized()
{
    int btnW = getWidth() - 32;
    int btnH = 48;
    int btnX = 16;
    int btnY = 52;
    scanBtn.setBounds(btnX, btnY, btnW, btnH);
}

// =============================================================================
// ReverbSpaceCard Implementation
// =============================================================================
MasterView::ReverbSpaceCard::ReverbSpaceCard(juce::AudioProcessorValueTreeState& apvts)
    : apvtsRef(apvts)
{
    onBtn.setLookAndFeel(&toggleLaf);
    offBtn.setLookAndFeel(&toggleLaf);
    onBtn.setClickingTogglesState(false);
    offBtn.setClickingTogglesState(false);

    onBtn.onClick = [this]()
    {
        if (auto* param = apvtsRef.getParameter("reverb_enable"))
            param->setValueNotifyingHost(1.0f);
        updateToggleStates(true);
    };

    offBtn.onClick = [this]()
    {
        if (auto* param = apvtsRef.getParameter("reverb_enable"))
            param->setValueNotifyingHost(0.0f);
        updateToggleStates(false);
    };

    addAndMakeVisible(onBtn);
    addAndMakeVisible(offBtn);

    sizeCombo.setLookAndFeel(&comboLaf);
    populateCombo();
    sizeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvtsRef, "reverb_size", sizeCombo);
    sizeCombo.onChange = [this]()
    {
        sizeIdxCached = sizeCombo.getSelectedItemIndex();
        repaint();
    };
    addAndMakeVisible(sizeCombo);

    if (auto* raw = apvtsRef.getRawParameterValue("reverb_enable"))
        updateToggleStates(raw->load() > 0.5f);
}

MasterView::ReverbSpaceCard::~ReverbSpaceCard()
{
    sizeAttachment.reset();
    sizeCombo.setLookAndFeel(nullptr);
    onBtn.setLookAndFeel(nullptr);
    offBtn.setLookAndFeel(nullptr);
}

void MasterView::ReverbSpaceCard::updateToggleStates(bool isEnabled)
{
    isEnabledCached = isEnabled;
    onBtn.setToggleState(isEnabled, juce::dontSendNotification);
    offBtn.setToggleState(!isEnabled, juce::dontSendNotification);
    repaint();
}

void MasterView::ReverbSpaceCard::populateCombo()
{
    const int sel = sizeCombo.getSelectedId();
    sizeCombo.clear(juce::dontSendNotification);
    const bool isEn = (currentLang == 1);

    if (isEn)
    {
        sizeCombo.addItem("1. SMALL (Tight / Fast - Drum Crack Space)", 1);
        sizeCombo.addItem("2. MEDIUM (Studio Standard - Cohesive Ambient Glue)", 2);
        sizeCombo.addItem("3. LARGE (Stadium / Arena - Deep Acoustic Dimension)", 3);
    }
    else
    {
        sizeCombo.addItem(MASTERFIX_STR("1. МАЛЫЙ (Быстрый / Плотный - Пространство малого)"), 1);
        sizeCombo.addItem(MASTERFIX_STR("2. СРЕДНИЙ (Студийный стандарт - Объем барабанов)"), 2);
        sizeCombo.addItem(MASTERFIX_STR("3. БОЛЬШОЙ (Стадион / Арена - Глубокая трехмерная сцена)"), 3);
    }

    if (sel > 0)
        sizeCombo.setSelectedId(sel, juce::dontSendNotification);
    else
        sizeCombo.setSelectedId(2, juce::dontSendNotification);
}

void MasterView::ReverbSpaceCard::setLanguage(int lang)
{
    currentLang = lang;
    populateCombo();
    repaint();
}

void MasterView::ReverbSpaceCard::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const bool isEn = (currentLang == 1);

    // Dark Slate Card Gradient
    juce::ColourGradient cardGrad(juce::Colour(0xff181d25), bounds.getCentreX(), bounds.getY(),
                                 juce::Colour(0xff12161c), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(cardGrad);
    g.fillRoundedRectangle(bounds, 10.0f);

    g.setColour(Colors::cardBorder);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.0f);

    // Top Glowing Accent Line
    float topW = bounds.getWidth() * 0.45f;
    float topX = bounds.getX() + (bounds.getWidth() - topW) * 0.5f;
    auto topAccent = juce::Rectangle<float>(topX, bounds.getY(), topW, 3.5f);
    g.setColour(Colors::accentAmber.withAlpha(0.40f));
    g.fillRoundedRectangle(topAccent.expanded(1.0f, 1.0f), 2.0f);
    g.setColour(Colors::accentAmber);
    g.fillRoundedRectangle(topAccent, 1.75f);

    // Header Title
    g.setFont(getUnifiedFont(14.0f, true));
    g.setColour(Colors::mintWhite);
    juce::String title = isEn ? "PARALLEL PLATE REVERB ENGINE" : MASTERFIX_STR("ДВУХПРОЦЕССОРНЫЙ PLATE РЕВЕРБЕРАТОР");
    g.drawFittedText(title, juce::Rectangle<int>(16, 10, (int)bounds.getWidth() - 32, 20), juce::Justification::centredLeft, 1);

    // Subtitle
    g.setFont(getUnifiedFont(10.5f, false));
    g.setColour(Colors::textMuted);
    juce::String sub = isEn ? "Receiving live feeds from DrumFIX (Snare 100%, Toms 100%, Cymbals 25%)"
                            : MASTERFIX_STR("Прием аудиопотоков из DrumFIX (Малый 100%, Томы 100%, Железо 25%)");
    g.drawFittedText(sub, juce::Rectangle<int>(16, 28, (int)bounds.getWidth() - 32, 16), juce::Justification::centredLeft, 1);

    // 3 Technical Specs Badges below sizeCombo
    auto drawRevBadge = [&](float x, float y, float w, float h, const juce::String& bTitle, const juce::String& bVal, juce::Colour col)
    {
        auto br = juce::Rectangle<float>(x, y, w, h);
        g.setColour(juce::Colour(0xff14171b));
        g.fillRoundedRectangle(br, 6.0f);
        g.setColour(juce::Colour(0xff293442));
        g.drawRoundedRectangle(br.reduced(0.5f), 6.0f, 1.0f);

        g.setColour(col);
        g.fillEllipse(br.getX() + 8.0f, br.getY() + (h - 8.0f) * 0.5f, 8.0f, 8.0f);

        g.setFont(getUnifiedFont(10.0f, true));
        g.setColour(Colors::textMuted);
        g.drawFittedText(bTitle, juce::Rectangle<int>((int)br.getX() + 20, (int)br.getY() + 3, (int)br.getWidth() - 24, 15),
                         juce::Justification::centredLeft, 1);

        g.setFont(getUnifiedFont(12.0f, true));
        g.setColour(Colors::mintWhite);
        g.drawFittedText(bVal, juce::Rectangle<int>((int)br.getX() + 20, (int)br.getY() + 18, (int)br.getWidth() - 24, 18),
                         juce::Justification::centredLeft, 1);
    };

    float bY = sizeCombo.getBottom() + 14.0f;
    float bW = (bounds.getWidth() - 32.0f - 16.0f) / 3.0f;
    float bH = 40.0f;

    juce::String preStr = (sizeIdxCached == 0) ? "8 ms" : (sizeIdxCached == 1 ? "12 ms" : "25 ms");
    juce::String decStr = (sizeIdxCached == 0) ? "0.50 s" : (sizeIdxCached == 1 ? "0.90 s" : "1.80 s");
    juce::String dampStr = (sizeIdxCached == 0) ? "38 % (Warm)" : (sizeIdxCached == 1 ? "26 % (Natural)" : "24 % (Airy)");

    drawRevBadge(16.0f, bY, bW, bH,
                 isEn ? "PRE-DELAY" : MASTERFIX_STR("ПРЕД-ЗАДЕРЖКА"), preStr, Colors::neonCyan);
    drawRevBadge(16.0f + bW + 8.0f, bY, bW, bH,
                 isEn ? "DECAY TIME" : MASTERFIX_STR("ЗАТУХАНИЕ"), decStr, Colors::accentAmber);
    drawRevBadge(16.0f + (bW + 8.0f) * 2.0f, bY, bW, bH,
                 isEn ? "HF DAMPING" : MASTERFIX_STR("ПОГЛОЩЕНИЕ ВЧ"), dampStr, Colors::accentGreen);

    // Description text below badges
    float textY = bY + bH + 12.0f;
    float textH = bounds.getBottom() - textY - 28.0f;

    juce::String descText;
    if (sizeIdxCached == 0)
        descText = isEn ? "Short tail for fast tempos, speed rock and heavy metal. Preserves surgical clarity of drum fills and riffs."
                        : MASTERFIX_STR("Короткий шлейф для быстрых темпов, скоростного рока и тяжелого металла. Сохраняет хирургическую читаемость сбивок и риффов.");
    else if (sizeIdxCached == 1)
        descText = isEn ? "Classic studio space. Dense snare tail and natural depth of drum kit and rhythm section."
                        : MASTERFIX_STR("Классическое студийное пространство. Плотный хвост снейра и естественная глубина барабанной установки и ритм-секции.");
    else
        descText = isEn ? "Deep stadium ambience for ballads, doom and slow rock. Airy 3D soundstage without cluttering the center."
                        : MASTERFIX_STR("Глубокий стадионный объем для баллад, дума и медленного рока. Воздушная трехмерная сцена без забивания центра.");

    g.setFont(getUnifiedFont(11.0f, false));
    g.setColour(juce::Colour(0xffc8d2dc));
    g.drawFittedText(descText, juce::Rectangle<int>(16, (int)textY, (int)bounds.getWidth() - 32, (int)textH),
                     juce::Justification::topLeft, 3, 0.85f);

    // Bottom Abbey Road Trick notice
    g.setFont(getUnifiedFont(10.5f, true));
    g.setColour(Colors::neonCyan.withAlpha(0.85f));
    juce::String abbeyText = isEn
        ? "* ABBEY ROAD TRICK: High-pass at 500 Hz & Low-pass at 10 kHz keep the master center crisp and transparent."
        : MASTERFIX_STR("* ТРЮК ABBEY ROAD: Фильтры HPF (500 Гц) и LPF (10 кГц) активны в реверб-шине для чистоты центра микса.");
    g.drawFittedText(abbeyText, juce::Rectangle<int>(16, (int)bounds.getBottom() - 24, (int)bounds.getWidth() - 32, 18),
                     juce::Justification::centredLeft, 1);
}

void MasterView::ReverbSpaceCard::resized()
{
    int btnW = (getWidth() - 40) / 2;
    int btnH = 34;
    onBtn.setBounds(16, 50, btnW, btnH);
    offBtn.setBounds(16 + btnW + 8, 50, btnW, btnH);

    sizeCombo.setBounds(16, onBtn.getBottom() + 10, getWidth() - 32, 34);
}

// =============================================================================
// EQProfileCard Implementation
// =============================================================================
MasterView::EQProfileCard::EQProfileCard(juce::AudioProcessorValueTreeState& apvts)
    : apvtsRef(apvts)
{
    profileCombo.setLookAndFeel(&comboLaf);
    populateCombo();
    profileAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvtsRef, "genre_profile", profileCombo);
    profileCombo.onChange = [this]()
    {
        cachedProfileIdx = profileCombo.getSelectedId() - 1;
        if (onProfileChanged)
            onProfileChanged(cachedProfileIdx);
        repaint();
    };
    addAndMakeVisible(profileCombo);
}

MasterView::EQProfileCard::~EQProfileCard()
{
    profileAttachment.reset();
    profileCombo.setLookAndFeel(nullptr);
}

void MasterView::EQProfileCard::populateCombo()
{
    const int sel = profileCombo.getSelectedId();
    profileCombo.clear(juce::dontSendNotification);
    const bool isEn = (currentLang == 1);

    if (isEn)
    {
        profileCombo.addItem("1. MODERN METAL / CORE (Drop A / Drop C, Djent, Metalcore)", 1);
        profileCombo.addItem("2. HARD / RADIO ROCK (Standard E / Drop D, Pop-Rock, Grunge)", 2);
        profileCombo.addItem("3. VINTAGE / INDIE / STONER (Classic 70s Rock, Garage, Stoner)", 3);
    }
    else
    {
        profileCombo.addItem(MASTERFIX_STR("1. MODERN METAL / CORE (Drop A / Drop C, Джент, Металкор)"), 1);
        profileCombo.addItem(MASTERFIX_STR("2. HARD / RADIO ROCK (Хард-рок, Поп-рок, Гранж — Стандарт)"), 2);
        profileCombo.addItem(MASTERFIX_STR("3. VINTAGE / INDIE / STONER (Классический рок 70-х, Гараж, Стоунер)"), 3);
    }

    if (sel > 0)
        profileCombo.setSelectedId(sel, juce::dontSendNotification);
    else
        profileCombo.setSelectedId(2, juce::dontSendNotification);
}

void MasterView::EQProfileCard::setLanguage(int lang)
{
    currentLang = lang;
    populateCombo();
    repaint();
}

void MasterView::EQProfileCard::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const bool isEn = (currentLang == 1);

    // Dark Slate Card Gradient
    juce::ColourGradient cardGrad(juce::Colour(0xff181d25), bounds.getCentreX(), bounds.getY(),
                                 juce::Colour(0xff12161c), bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(cardGrad);
    g.fillRoundedRectangle(bounds, 10.0f);

    g.setColour(Colors::cardBorder);
    g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.0f);

    const int profileIdx = std::clamp(profileCombo.getSelectedId() - 1, 0, 2);
    juce::Colour profileAccent = (profileIdx == 0) ? Colors::accentRed
                               : (profileIdx == 1) ? Colors::neonCyan
                                                   : Colors::accentAmber;

    // Top Glowing Accent Line
    float topW = bounds.getWidth() * 0.45f;
    float topX = bounds.getX() + (bounds.getWidth() - topW) * 0.5f;
    auto topAccent = juce::Rectangle<float>(topX, bounds.getY(), topW, 3.5f);
    g.setColour(profileAccent.withAlpha(0.40f));
    g.fillRoundedRectangle(topAccent.expanded(1.0f, 1.0f), 2.0f);
    g.setColour(profileAccent);
    g.fillRoundedRectangle(topAccent, 1.75f);

    // Header Title
    g.setFont(getUnifiedFont(14.0f, true));
    g.setColour(Colors::mintWhite);
    juce::String title = isEn ? "MASTER BUS FOUNDATION GENRE PROFILE" : MASTERFIX_STR("ЖАНРОВЫЙ ПРОФИЛЬ ФУНДАМЕНТА МАСТЕР-ШИНЫ");
    g.drawFittedText(title, juce::Rectangle<int>(16, 10, (int)bounds.getWidth() - 32, 20), juce::Justification::centredLeft, 1);

    // 4 Badges in 2x2 layout below profileCombo
    auto drawBadge = [&](float x, float y, float w, float h, const juce::String& bTitle, const juce::String& bVal, juce::Colour col)
    {
        auto br = juce::Rectangle<float>(x, y, w, h);
        g.setColour(juce::Colour(0xff14171b));
        g.fillRoundedRectangle(br, 6.0f);
        g.setColour(juce::Colour(0xff293442));
        g.drawRoundedRectangle(br.reduced(0.5f), 6.0f, 1.0f);

        g.setColour(col);
        g.fillEllipse(br.getX() + 8.0f, br.getY() + (h - 8.0f) * 0.5f, 8.0f, 8.0f);

        g.setFont(getUnifiedFont(10.0f, true));
        g.setColour(Colors::textMuted);
        g.drawFittedText(bTitle, juce::Rectangle<int>((int)br.getX() + 20, (int)br.getY() + 3, (int)br.getWidth() - 24, 15),
                         juce::Justification::centredLeft, 1);

        g.setFont(getUnifiedFont(11.5f, true));
        g.setColour(Colors::mintWhite);
        g.drawFittedText(bVal, juce::Rectangle<int>((int)br.getX() + 20, (int)br.getY() + 18, (int)br.getWidth() - 24, 18),
                         juce::Justification::centredLeft, 1);
    };

    float badgeY = profileCombo.getBottom() + 10.0f;
    float badgeW = (bounds.getWidth() - 40.0f) * 0.5f;
    float badgeH = 38.0f;

    if (profileIdx == 0) // Modern Metal
    {
        drawBadge(16.0f, badgeY, badgeW, badgeH,
                  isEn ? "INFRASONIC HPF" : MASTERFIX_STR("ИНФРАЗВУКОВОЙ HPF"),
                  "25 Hz (18 dB/oct) | Drop A / C", Colors::accentRed);
        drawBadge(16.0f + badgeW + 8.0f, badgeY, badgeW, badgeH,
                  isEn ? "BASS MONO-MAKER" : MASTERFIX_STR("МОНО-БАС (SIDE HPF)"),
                  "95 Hz (12 dB/oct) | Tight Sub", Colors::accentGreen);

        drawBadge(16.0f, badgeY + badgeH + 6.0f, badgeW, badgeH,
                  isEn ? "HIGH CUT (LPF)" : MASTERFIX_STR("УЛЬТРА-ВЕРХ (LPF)"),
                  "18.5 kHz (12 dB/oct)", Colors::accentAmber);
        drawBadge(16.0f + badgeW + 8.0f, badgeY + badgeH + 6.0f, badgeW, badgeH,
                  isEn ? "TONAL CONTOUR" : MASTERFIX_STR("ТОНАЛЬНЫЙ КОНТУР"),
                  "-2.0 dB @ 320 Hz | +1.5 dB Air", Colors::neonCyan);
    }
    else if (profileIdx == 1) // Hard Rock
    {
        drawBadge(16.0f, badgeY, badgeW, badgeH,
                  isEn ? "INFRASONIC HPF" : MASTERFIX_STR("ИНФРАЗВУКОВОЙ HPF"),
                  "28 Hz (18 dB/oct) | DC Offset Clean", Colors::accentRed);
        drawBadge(16.0f + badgeW + 8.0f, badgeY, badgeW, badgeH,
                  isEn ? "BASS MONO-MAKER" : MASTERFIX_STR("МОНО-БАС (SIDE HPF)"),
                  "110 Hz (12 dB/oct) | Solid Punch", Colors::accentGreen);

        drawBadge(16.0f, badgeY + badgeH + 6.0f, badgeW, badgeH,
                  isEn ? "HIGH CUT (LPF)" : MASTERFIX_STR("УЛЬТРА-ВЕРХ (LPF)"),
                  "19.5 kHz (12 dB/oct)", Colors::accentAmber);
        drawBadge(16.0f + badgeW + 8.0f, badgeY + badgeH + 6.0f, badgeW, badgeH,
                  isEn ? "TONAL CONTOUR" : MASTERFIX_STR("ТОНАЛЬНЫЙ КОНТУР"),
                  "-1.5 dB @ 280 Hz | +1 dB 65 Hz", Colors::neonCyan);
    }
    else // Vintage
    {
        drawBadge(16.0f, badgeY, badgeW, badgeH,
                  isEn ? "INFRASONIC HPF" : MASTERFIX_STR("ИНФРАЗВУКОВОЙ HPF"),
                  "31 Hz (12 dB/oct) | Analog Roll-off", Colors::accentRed);
        drawBadge(16.0f + badgeW + 8.0f, badgeY, badgeW, badgeH,
                  isEn ? "BASS MONO-MAKER" : MASTERFIX_STR("МОНО-БАС (SIDE HPF)"),
                  "128 Hz (12 dB/oct) | Vinyl Standard", Colors::accentGreen);

        drawBadge(16.0f, badgeY + badgeH + 6.0f, badgeW, badgeH,
                  isEn ? "HIGH CUT (LPF)" : MASTERFIX_STR("УЛЬТРА-ВЕРХ (LPF)"),
                  "16.2 kHz (12 dB/oct)", Colors::accentAmber);
        drawBadge(16.0f + badgeW + 8.0f, badgeY + badgeH + 6.0f, badgeW, badgeH,
                  isEn ? "TONAL CONTOUR" : MASTERFIX_STR("ТОНАЛЬНЫЙ КОНТУР"),
                  "-1.0 dB @ 300 Hz | +1.5 dB 120 Hz", Colors::neonCyan);
    }

    // Descriptive text block
    float descY = badgeY + badgeH * 2.0f + 14.0f;
    float descH = bounds.getBottom() - descY - 26.0f;
    juce::String descText = "";

    if (profileIdx == 0)
    {
        descText = isEn ? "Surgical clarity and punch for fast riffs and modern high-gain guitars. Infrasonic HPF cuts DC offset below 25 Hz, while Mono-Maker locks sub-bass (95 Hz) into a monolithic punch. Mid-channel cut at 320 Hz removes boxiness, and 18.5 kHz LPF eliminates digital hash."
                        : MASTERFIX_STR("Хирургическая плотность и читаемость для быстрых риффов и тяжелых строев. Инфразвуковой срез очищает микс от постоянного тока ниже 25 Гц, моно-мейкер собирает саб-бас (95 Гц) в кулак, вырез коробочной мути на 320 Гц расчищает середину, а LPF 18.5 кГц защищает от цифрового песка.");
    }
    else if (profileIdx == 1)
    {
        descText = isEn ? "Universal standard for hard rock, radio rock, pop-punk and grunge. Cleans infrasonic energy below 28 Hz, focuses punch in mono center up to 110 Hz, reinforces fundamental kick impact (+1 dB @ 65 Hz), cleans boxy mud at 280 Hz and leaves an open 19.5 kHz top end."
                        : MASTERFIX_STR("Универсальный стандарт для хард-рока, поп-рока и гранжа. Очищает инфра-низ ниже 28 Гц, центрирует панч бочки и баса до 110 Гц, уплотняет тело на 65 Гц (+1.0 дБ в Mid), деликатно расчищает муть на 280 Гц и сохраняет кристальный естественный воздух до 19.5 кГц.");
    }
    else
    {
        descText = isEn ? "Warm vintage foundation recreating the warm acoustic response of analog tape and vinyl pressing. Gentle 31 Hz roll-off, higher vinyl mono bass crossover at 128 Hz, warm low-mid presence (+1.5 dB @ 120 Hz), and softening dip at 3.8 kHz to tame vintage cab harshness."
                        : MASTERFIX_STR("Теплый винтажный фундамент в стиле классического рока 70-х, аналоговой ленты и винила. Плавный спад инфра-низа (31 Гц), классическое сведение баса в моно до 128 Гц, теплый ламповый подъем на 120 Гц и мягкое сглаживание резкости гитар на 3.8 кГц и 16.2 кГц.");
    }

    g.setFont(getUnifiedFont(11.0f, false));
    g.setColour(juce::Colour(0xffc8d2dc));
    g.drawFittedText(descText, juce::Rectangle<int>(16, (int)descY, (int)bounds.getWidth() - 32, (int)descH),
                     juce::Justification::topLeft, 4, 0.85f);

    // Bottom Auto-Protection Footer
    g.setFont(getUnifiedFont(10.0f, true));
    g.setColour(Colors::accentGreen.withAlpha(0.90f));
    juce::String protText = isEn ? "* ZERO-UI ENGINE: Infrasonic HPF, Ultrasonic LPF and Bass Mono-Maker are always active automatically."
                                 : MASTERFIX_STR("* АВТО-ЗАЩИТА ZERO-UI: Инфразвуковой срез, срез ультра-верха и моно-бас работают непрерывно.");
    g.drawFittedText(protText, juce::Rectangle<int>(16, (int)bounds.getBottom() - 24, (int)bounds.getWidth() - 32, 18),
                     juce::Justification::centredLeft, 1);
}

void MasterView::EQProfileCard::resized()
{
    profileCombo.setBounds(16, 36, getWidth() - 32, 34);
}

// =============================================================================
// MasterView Implementation
// =============================================================================
MasterView::MasterView(MasterFixAudioProcessor& proc)
    : processor(proc)
{
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);

    outputCard.attachToParameter(processor.getAPVTS(), "output_gain");
    addAndMakeVisible(outputCard);

    // TAB 0: START
    startScanCard = std::make_unique<StartScanCard>();
    addChildComponent(*startScanCard);

    startWorkflowCard = std::make_unique<InfoCardComponent>();
    startWorkflowCard->setTopAccentColor(Colors::accentAmber);
    startWorkflowCard->addEntry("1. START", Colors::neonCyan, MASTERFIX_STR("Офлайн-калибровка и нулевой баланс дорожек экосистемы."));
    startWorkflowCard->addEntry("2. REVERB", Colors::accentAmber, MASTERFIX_STR("Параллельное пространство барабанов (DrumFIX Feed)."));
    startWorkflowCard->addEntry("3. EQ", Colors::accentGreen, MASTERFIX_STR("Фундамент шины: срез инфра-низа, моно-бас и макро-шейперы."));
    startWorkflowCard->addEntry("4. COMP", Colors::accentRed, MASTERFIX_STR("Склейка микса и контроль динамического диапазона."));
    startWorkflowCard->addEntry("5. LIMIT / CLIP", Colors::neonCyan, MASTERFIX_STR("Финальная коммерческая громкость и потолок True Peak."));
    startWorkflowCard->setFooterText(MASTERFIX_STR("ПЕРЕЙДИТЕ НА ВКЛАДКУ EQ ДЛЯ НАСТРОЙКИ ЖАНРОВОГО ФУНДАМЕНТА И МАКРО-ФЕЙДЕРОВ."));
    addChildComponent(*startWorkflowCard);

    // TAB 1: REVERB
    reverbSpaceCard = std::make_unique<ReverbSpaceCard>(processor.getAPVTS());
    addChildComponent(*reverbSpaceCard);

    reverbAmountFader = std::make_unique<FaderCardComponent>(
        MASTERFIX_STR("ПРИМЕШИВАНИЕ"),
        MASTERFIX_STR("WET ПОДМЕС"),
        Colors::neonCyan);
    reverbAmountFader->attachToParameter(processor.getAPVTS(), "reverb_space_amount");
    addChildComponent(*reverbAmountFader);

    reverbInfoCard = std::make_unique<InfoCardComponent>();
    reverbInfoCard->setTopAccentColor(Colors::neonCyan);
    reverbInfoCard->addEntry("DRUM SUM", Colors::neonCyan, MASTERFIX_STR("принимает потоки барабанов без перегрузки мастер-шины."));
    reverbInfoCard->addEntry("ABBEY ROAD", Colors::accentAmber, MASTERFIX_STR("фильтры 500 Hz и 10 kHz очищают центр от мути и резкости."));
    reverbInfoCard->setFooterText(MASTERFIX_STR("ПРИ НАСТРОЙКЕ СЛУШАТЬ В МИКСЕ С БАРАБАНАМИ ДЛЯ СОГЛАСОВАНИЯ ЗВУЧАНИЯ."));
    addChildComponent(*reverbInfoCard);

    // TAB 2: EQ
    eqProfileCard = std::make_unique<EQProfileCard>(processor.getAPVTS());
    eqProfileCard->onProfileChanged = [this](int)
    {
        syncEQNodes();
    };
    addChildComponent(*eqProfileCard);

    cleanMudFader = std::make_unique<FaderCardComponent>(
        MASTERFIX_STR("ВЫРЕЗ МУТИ"),
        MASTERFIX_STR("280-320 Hz Mid"),
        Colors::accentAmber);
    cleanMudFader->attachToParameter(processor.getAPVTS(), "clean_mud");
    cleanMudFader->getSlider().onValueChange = [this]()
    {
        syncEQNodes();
    };
    addChildComponent(*cleanMudFader);

    stereoAirFader = std::make_unique<FaderCardComponent>(
        MASTERFIX_STR("ВОЗДУХ ШИНЫ"),
        MASTERFIX_STR("10-12 kHz Side"),
        Colors::neonCyan);
    stereoAirFader->attachToParameter(processor.getAPVTS(), "stereo_air");
    stereoAirFader->getSlider().onValueChange = [this]()
    {
        syncEQNodes();
    };
    addChildComponent(*stereoAirFader);

    // TAB 3: COMP
    compInfo = std::make_unique<InfoCardComponent>();
    compInfo->setTopAccentColor(Colors::accentRed);
    compInfo->addEntry("VCA BUS GLUE", Colors::accentRed, MASTERFIX_STR("классическая склейка микса в стиле легендарных аналоговых консолей."));
    compInfo->setFooterText(MASTERFIX_STR("ПРИ НАСТРОЙКЕ СЛУШАТЬ ВЕСЬ МИКС ЦЕЛИКОМ ДЛЯ ТОЧНОГО БАЛАНСА."));
    addChildComponent(*compInfo);

    compGlue = std::make_unique<FaderCardComponent>(
        MASTERFIX_STR("ШИННАЯ СКЛЕЙКА"),
        MASTERFIX_STR("Плотность и сустейн"),
        Colors::accentRed, true);
    addChildComponent(*compGlue);

    // TAB 4: LIMIT
    limitInfo = std::make_unique<InfoCardComponent>();
    limitInfo->setTopAccentColor(Colors::accentGreen);
    limitInfo->addEntry("TRUE-PEAK", Colors::accentGreen, MASTERFIX_STR("защита от межсемпловых пиков и цифрового клиппирования стриминга."));
    limitInfo->setFooterText(MASTERFIX_STR("ПРИ НАСТРОЙКЕ СЛУШАТЬ ВЕСЬ МИКС ЦЕЛИКОМ ДЛЯ ТОЧНОГО БАЛАНСА."));
    addChildComponent(*limitInfo);

    limitCeiling = std::make_unique<FaderCardComponent>(
        MASTERFIX_STR("ПОТОЛОК (CEIL)"),
        MASTERFIX_STR("True-Peak Ceiling"),
        Colors::accentGreen);
    addChildComponent(*limitCeiling);

    // TAB 5: CLIP
    clipInfo = std::make_unique<InfoCardComponent>();
    clipInfo->setTopAccentColor(Colors::accentAmber);
    clipInfo->addEntry("ANALOG CLIPPER", Colors::accentAmber, MASTERFIX_STR("мягкое бритье быстрых транзиентов без эффекта пампинга."));
    clipInfo->setFooterText(MASTERFIX_STR("ПРИ НАСТРОЙКЕ СЛУШАТЬ ВЕСЬ МИКС ЦЕЛИКОМ ДЛЯ ТОЧНОГО БАЛАНСА."));
    addChildComponent(*clipInfo);

    clipDrive = std::make_unique<FaderCardComponent>(
        MASTERFIX_STR("КЛИППЕР ДРАЙВ"),
        MASTERFIX_STR("Плотность пиков"),
        Colors::accentAmber);
    addChildComponent(*clipDrive);

    syncEQNodes();
    setTab(0);
    startTimerHz(30);
}

MasterView::~MasterView()
{
    stopTimer();
}

void MasterView::syncEQNodes()
{
    int profIdx = eqProfileCard ? eqProfileCard->getSelectedProfileIndex() : 1;
    float hpfFreq = (profIdx == 0) ? 25.0f : (profIdx == 1 ? 28.0f : 31.0f);
    float lpfFreq = (profIdx == 0) ? 18500.0f : (profIdx == 1 ? 19500.0f : 16200.0f);

    float mudGain = cleanMudFader ? -static_cast<float>(cleanMudFader->getSlider().getValue()) : 0.0f;
    float airGain = stereoAirFader ? static_cast<float>(stereoAirFader->getSlider().getValue()) : 0.0f;

    std::vector<EQBandNode> nodes = {
        { hpfFreq, 0.0f, Colors::accentRed, "HPF" },
        { 300.0f, mudGain, Colors::accentAmber, "Mud" },
        { 11000.0f, airGain, Colors::neonCyan, "Air" },
        { lpfFreq, 0.0f, Colors::accentPurple, "LPF" }
    };
    visualizer.setEQBands(nodes);
}

void MasterView::setTab(int tabIndex)
{
    currentTab = tabIndex;
    updateTabVisibility();
    resized();
    repaint();
}

void MasterView::updateTabVisibility()
{
    startScanCard->setVisible(currentTab == 0);
    startWorkflowCard->setVisible(currentTab == 0);

    reverbSpaceCard->setVisible(currentTab == 1);
    reverbAmountFader->setVisible(currentTab == 1);
    reverbInfoCard->setVisible(currentTab == 1);

    eqProfileCard->setVisible(currentTab == 2);
    cleanMudFader->setVisible(currentTab == 2);
    stereoAirFader->setVisible(currentTab == 2);

    compInfo->setVisible(currentTab == 3);
    compGlue->setVisible(currentTab == 3);

    limitInfo->setVisible(currentTab == 4);
    limitCeiling->setVisible(currentTab == 4);

    clipInfo->setVisible(currentTab == 5);
    clipDrive->setVisible(currentTab == 5);

    const bool isEn = (currentLanguage == 1);

    switch (currentTab)
    {
        case 0:
            banner.setTitle(isEn ? "INSTANT OFFLINE GLOBAL LEARN & HEADROOM STAGING"
                                 : MASTERFIX_STR("КАЛИБРОВКА И БАЛАНСИРОВКА МАСТЕР-ШИНЫ (ZERO-PLAYBACK)"));
            visualizer.setMode(VisualizerMode::Waveform);
            break;
        case 1:
            banner.setTitle(isEn ? "PARALLEL DUAL-ENGINE PLATE REVERB (ABBEY ROAD TRICK)"
                                 : MASTERFIX_STR("ПАРАЛЛЕЛЬНЫЙ PLATE РЕВЕРБЕРАТОР (ABBEY ROAD TRICK)"));
            visualizer.setMode(VisualizerMode::Waveform);
            break;
        case 2:
            banner.setTitle(isEn ? "MASTER BUS FOUNDATION EQUALIZER & GENRE SHAPING"
                                 : MASTERFIX_STR("ФУНДАМЕНТ МАСТЕР-ШИНЫ И ЖАНРОВЫЙ ЭКВАЛАЙЗЕР"));
            visualizer.setMode(VisualizerMode::Equalizer);
            syncEQNodes();
            break;
        case 3:
            banner.setTitle(isEn ? "MASTER BUS VCA GLUE COMPRESSOR"
                                 : MASTERFIX_STR("ШИННЫЙ VCA КОМПРЕССОР СКЛЕЙКИ"));
            visualizer.setMode(VisualizerMode::Compressor);
            break;
        case 4:
            banner.setTitle(isEn ? "STUDIO MASTER TRUE-PEAK LIMITER"
                                 : MASTERFIX_STR("СТУДИЙНЫЙ TRUE-PEAK МАСТЕР-ЛИМИТЕР"));
            visualizer.setMode(VisualizerMode::Limiter);
            break;
        case 5:
            banner.setTitle(isEn ? "ANALOG MASTER BUS SOFT CLIPPER"
                                 : MASTERFIX_STR("АНАЛОГОВЫЙ МАСТЕР-КЛИППЕР"));
            visualizer.setMode(VisualizerMode::Saturation);
            break;
    }
}

void MasterView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    const bool isEn = (langIndex == 1);

    visualizer.setLanguage(langIndex);
    startScanCard->setLanguage(langIndex);
    reverbSpaceCard->setLanguage(langIndex);
    eqProfileCard->setLanguage(langIndex);

    startWorkflowCard->clearEntries();
    if (isEn)
    {
        startWorkflowCard->addEntry("1. START", Colors::neonCyan, "Offline calibration and nominal track headroom staging.");
        startWorkflowCard->addEntry("2. REVERB", Colors::accentAmber, "Parallel drum summing ambience (DrumFIX feed).");
        startWorkflowCard->addEntry("3. EQ", Colors::accentGreen, "Master low cut, mono-maker, clean mud & stereo air.");
        startWorkflowCard->addEntry("4. COMP", Colors::accentRed, "Master bus glue compression and dynamic control.");
        startWorkflowCard->addEntry("5. LIMIT / CLIP", Colors::neonCyan, "Final commercial loudness and True Peak ceiling.");
        startWorkflowCard->setFooterText("SWITCH TO THE EQ TAB TO CONFIGURE GENRE PROFILES AND MACRO FADERS.");

        reverbAmountFader->setTitle("SPACE AMOUNT");
        reverbAmountFader->setSubtitle("PARALLEL WET");

        reverbInfoCard->clearEntries();
        reverbInfoCard->addEntry("DRUM SUM", Colors::neonCyan, "receives drum feeds transparently without cluttering master center.");
        reverbInfoCard->addEntry("ABBEY ROAD", Colors::accentAmber, "500 Hz & 10 kHz filters preserve punch and air.");
        reverbInfoCard->setFooterText("LISTEN IN FULL MIX CONTEXT TO DIAL IN DESIRED AMBIENT DEPTH.");

        cleanMudFader->setTitle("CLEAN MUD");
        cleanMudFader->setSubtitle("280-320 Hz Mid");
        stereoAirFader->setTitle("STEREO AIR");
        stereoAirFader->setSubtitle("10-12 kHz Side");

        compGlue->setTitle("BUS GLUE");
        compGlue->setSubtitle("Density & Sustain");
        limitCeiling->setTitle("CEILING");
        limitCeiling->setSubtitle("True-Peak Ceiling");
        clipDrive->setTitle("CLIPPER DRIVE");
        clipDrive->setSubtitle("Peak Density");
    }
    else
    {
        startWorkflowCard->addEntry("1. START", Colors::neonCyan, MASTERFIX_STR("Офлайн-калибровка и нулевой баланс дорожек экосистемы."));
        startWorkflowCard->addEntry("2. REVERB", Colors::accentAmber, MASTERFIX_STR("Параллельное пространство барабанов (DrumFIX Feed)."));
        startWorkflowCard->addEntry("3. EQ", Colors::accentGreen, MASTERFIX_STR("Фундамент шины: срез инфра-низа, моно-бас и макро-шейперы."));
        startWorkflowCard->addEntry("4. COMP", Colors::accentRed, MASTERFIX_STR("Склейка микса и контроль динамического диапазона."));
        startWorkflowCard->addEntry("5. LIMIT / CLIP", Colors::neonCyan, MASTERFIX_STR("Финальная коммерческая громкость и потолок True Peak."));
        startWorkflowCard->setFooterText(MASTERFIX_STR("ПЕРЕЙДИТЕ НА ВКЛАДКУ EQ ДЛЯ НАСТРОЙКИ ЖАНРОВОГО ФУНДАМЕНТА И МАКРО-ФЕЙДЕРОВ."));

        reverbAmountFader->setTitle(MASTERFIX_STR("ПРИМЕШИВАНИЕ"));
        reverbAmountFader->setSubtitle(MASTERFIX_STR("WET ПОДМЕС"));

        reverbInfoCard->clearEntries();
        reverbInfoCard->addEntry("DRUM SUM", Colors::neonCyan, MASTERFIX_STR("принимает потоки барабанов без перегрузки мастер-шины."));
        reverbInfoCard->addEntry("ABBEY ROAD", Colors::accentAmber, MASTERFIX_STR("фильтры 500 Hz и 10 kHz очищают центр от мути и резкости."));
        reverbInfoCard->setFooterText(MASTERFIX_STR("ПРИ НАСТРОЙКЕ СЛУШАТЬ В МИКСЕ С БАРАБАНАМИ ДЛЯ СОГЛАСОВАНИЯ ЗВУЧАНИЯ."));

        cleanMudFader->setTitle(MASTERFIX_STR("ВЫРЕЗ МУТИ"));
        cleanMudFader->setSubtitle(MASTERFIX_STR("280-320 Hz Mid"));
        stereoAirFader->setTitle(MASTERFIX_STR("ВОЗДУХ ШИНЫ"));
        stereoAirFader->setSubtitle(MASTERFIX_STR("10-12 kHz Side"));

        compGlue->setTitle(MASTERFIX_STR("ШИННАЯ СКЛЕЙКА"));
        compGlue->setSubtitle(MASTERFIX_STR("Плотность и сустейн"));
        limitCeiling->setTitle(MASTERFIX_STR("ПОТОЛОК (CEIL)"));
        limitCeiling->setSubtitle(MASTERFIX_STR("True-Peak Ceiling"));
        clipDrive->setTitle(MASTERFIX_STR("КЛИППЕР ДРАЙВ"));
        clipDrive->setSubtitle(MASTERFIX_STR("Плотность пиков"));
    }

    updateTabVisibility();
    repaint();
}

void MasterView::updateMetering()
{
    float pL = processor.getOutputPeakL();
    float pR = processor.getOutputPeakR();
    outputCard.setLevels(pL, pR);
    visualizer.pushSample(std::max(pL, pR));

    auto& scanner = AsanovSound::InterPluginOfflineScanner::getInstance();
    scanner.checkDoneTimeout();
    if (startScanCard)
        startScanCard->setScanState(scanner.getState(), scanner.getCalibratedTracksCount());
}

void MasterView::timerCallback()
{
    updateMetering();
}

void MasterView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Dark Background Gradient matching DrumFIX & GuitarFIX (#15191e -> #101317)
    juce::ColourGradient bg(Colors::bgTop, bounds.getCentreX(), bounds.getY(),
                           Colors::bgBottom, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Subtle corner lines matching DrumFIX design
    const float cx = bounds.getRight();
    const float cy = bounds.getBottom();
    for (int i = 0; i < 6; ++i)
    {
        float offset = (float)(i * 12 + 10);
        g.setColour(juce::Colour(0x0cffffff));
        g.drawLine(cx - offset - 80.0f, cy, cx, cy - offset - 80.0f, 1.0f);
    }
}

void MasterView::resized()
{
    const int marginX = 14;
    const int visualizerH = 195;
    const int bannerH = 34;

    visualizer.setBounds(marginX, 8, getWidth() - marginX * 2, visualizerH);
    banner.setBounds(marginX, visualizer.getBottom() + 8, getWidth() - marginX * 2, bannerH);

    int cardsY = banner.getBottom() + 16;
    int cardsH = getHeight() - cardsY - 10;
    int outputW = 140;
    outputCard.setBounds(getWidth() - marginX - outputW, cardsY, outputW, cardsH);

    int leftAreaW = outputCard.getX() - marginX - 14;

    if (currentTab == 0) // START: Scan Card (520px) + Workflow Card
    {
        int scanW = std::min(520, leftAreaW * 55 / 100);
        startScanCard->setBounds(marginX, cardsY, scanW, cardsH);

        int flowX = startScanCard->getRight() + 14;
        int flowW = outputCard.getX() - flowX - 14;
        startWorkflowCard->setBounds(flowX, cardsY, flowW, cardsH);
    }
    else if (currentTab == 1) // REVERB: Space Card + Amount Fader + Info Card
    {
        int spaceW = 460;
        reverbSpaceCard->setBounds(marginX, cardsY, spaceW, cardsH);

        int faderW = 150;
        int faderX = reverbSpaceCard->getRight() + 14;
        reverbAmountFader->setBounds(faderX, cardsY, faderW, cardsH);

        int infoX = reverbAmountFader->getRight() + 14;
        int infoW = outputCard.getX() - infoX - 14;
        reverbInfoCard->setBounds(infoX, cardsY, infoW, cardsH);
    }
    else if (currentTab == 2) // EQ: Profile Card + 2 Macro Faders
    {
        int profW = std::min(520, leftAreaW - 320 - 28);
        eqProfileCard->setBounds(marginX, cardsY, profW, cardsH);

        int faderW = 150;
        int fader1X = eqProfileCard->getRight() + 14;
        int fader2X = fader1X + faderW + 14;
        cleanMudFader->setBounds(fader1X, cardsY, faderW, cardsH);
        stereoAirFader->setBounds(fader2X, cardsY, faderW, cardsH);
    }
    else if (currentTab == 3) // COMP
    {
        int infoW = 480;
        compInfo->setBounds(marginX, cardsY, infoW, cardsH);
        compGlue->setBounds(compInfo->getRight() + 14, cardsY, 150, cardsH);
    }
    else if (currentTab == 4) // LIMIT
    {
        int infoW = 480;
        limitInfo->setBounds(marginX, cardsY, infoW, cardsH);
        limitCeiling->setBounds(limitInfo->getRight() + 14, cardsY, 150, cardsH);
    }
    else if (currentTab == 5) // CLIP
    {
        int infoW = 480;
        clipInfo->setBounds(marginX, cardsY, infoW, cardsH);
        clipDrive->setBounds(clipInfo->getRight() + 14, cardsY, 150, cardsH);
    }
}

} // namespace MasterFixUI
