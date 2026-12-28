#include "EQModuleView.h"
#include "../Common/Localization.h"
#include <cmath>

namespace MasterFixUI
{

EQModuleView::EQModuleView(juce::AudioProcessorValueTreeState& apvts)
    : apvtsRef(apvts)
{
    // 1. Profile Combo
    profileCombo.setLookAndFeel(&comboLaf);
    populateProfileCombo();
    profileAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvtsRef, "genre_profile", profileCombo);
    profileCombo.onChange = [this]()
    {
        cachedProfileIdx = profileCombo.getSelectedId() - 1;
        repaint();
    };

    auto cmd = juce::JUCEApplicationBase::getCommandLineParameters();
    if (cmd.contains("--profile=modern"))
        profileCombo.setSelectedId(1, juce::sendNotificationSync);
    else if (cmd.contains("--profile=vintage"))
        profileCombo.setSelectedId(3, juce::sendNotificationSync);
    else if (cmd.contains("--profile=rock"))
        profileCombo.setSelectedId(2, juce::sendNotificationSync);

    addAndMakeVisible(profileCombo);

    // 2. Clean Mud Slider (Mid 280-320 Hz cut)
    cleanMudSlider.setSliderStyle(juce::Slider::LinearVertical);
    cleanMudSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    cleanMudSlider.setLookAndFeel(&cleanMudLaf);
    cleanMudAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvtsRef, "clean_mud", cleanMudSlider);
    cleanMudSlider.onValueChange = [this]() { repaint(); };
    addAndMakeVisible(cleanMudSlider);

    // 3. Stereo Air Slider (Side 10-12 kHz shelf boost)
    stereoAirSlider.setSliderStyle(juce::Slider::LinearVertical);
    stereoAirSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    stereoAirSlider.setLookAndFeel(&stereoAirLaf);
    stereoAirAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        apvtsRef, "stereo_air", stereoAirSlider);
    stereoAirSlider.onValueChange = [this]() { repaint(); };
    addAndMakeVisible(stereoAirSlider);

    startTimerHz(30);
}

EQModuleView::~EQModuleView()
{
    stopTimer();
    profileAttachment.reset();
    cleanMudAttachment.reset();
    stereoAirAttachment.reset();

    profileCombo.setLookAndFeel(nullptr);
    cleanMudSlider.setLookAndFeel(nullptr);
    stereoAirSlider.setLookAndFeel(nullptr);
}

void EQModuleView::populateProfileCombo()
{
    const int sel = profileCombo.getSelectedId();
    profileCombo.clear(juce::dontSendNotification);
    const bool isEn = AsanovSound::Localization::isEnglish();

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
        profileCombo.setSelectedId(2, juce::dontSendNotification); // Default: Hard Rock
}

void EQModuleView::timerCallback()
{
    const bool isEn = AsanovSound::Localization::isEnglish();
    if (isEn != cachedIsEnglish)
    {
        cachedIsEnglish = isEn;
        populateProfileCombo();
        repaint();
    }

    int currentProf = profileCombo.getSelectedId() - 1;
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
}

void EQModuleView::paint(juce::Graphics& g)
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

    // 2. Banner Header
    g.setFont(getUnifiedFont(14.5f, true));
    g.setColour(Colors::neonCyan);
    juce::String bannerTitle = isEn ? "MASTER BUS FOUNDATION | GENRE EQ & DYNAMIC TONAL CONTOUR"
                                    : MASTERFIX_STR("ФУНДАМЕНТ МАСТЕР-ШИНЫ | ЖАНРОВЫЙ EQ И ТОНАЛЬНЫЙ КОНТУР");
    g.drawFittedText(bannerTitle, juce::Rectangle<int>(cardArea.getX(), cardArea.getY() + 12, cardArea.getWidth(), 22),
                     juce::Justification::centred, 1);

    // Subtitle Zero-UI Notice
    g.setFont(getUnifiedFont(11.0f, false));
    g.setColour(Colors::textMuted);
    juce::String subNotice = isEn ? "Zero-UI DSP: Infrasonic HPF, Bass Mono-Maker and Ultrasonic LPF are active automatically."
                                  : MASTERFIX_STR("Zero-UI DSP: Инфразвуковой срез, моно-мейкер баса и ультра-LPF работают непрерывно.");
    g.drawFittedText(subNotice, juce::Rectangle<int>(cardArea.getX() + 10, cardArea.getY() + 34, cardArea.getWidth() - 20, 18),
                     juce::Justification::centred, 1);

    // -------------------------------------------------------------------------
    // Main Content Division: Left = Profile & Spec Card, Right = 2 Macro Fader Cards
    // -------------------------------------------------------------------------
    const int contentY = (int)cardArea.getY() + 58;
    const int contentH = (int)cardArea.getBottom() - contentY - 8;
    const int rightW = 320;
    const int gap = 14;
    const int leftW = (int)cardArea.getWidth() - rightW - gap - 16;
    const int leftX = (int)cardArea.getX() + 10;
    const int rightX = leftX + leftW + gap;

    // -------------------------------------------------------------------------
    // LEFT SECTION: Profile Selector & Tech Spec Card
    // -------------------------------------------------------------------------
    g.setFont(getUnifiedFont(11.5f, true));
    g.setColour(Colors::textMuted);
    juce::String profLabel = isEn ? "MASTER BUS FOUNDATION GENRE PROFILE:"
                                  : MASTERFIX_STR("ЖАНРОВЫЙ ПРОФИЛЬ ФУНДАМЕНТА МАСТЕР-ШИНЫ:");
    g.drawFittedText(profLabel, juce::Rectangle<int>(leftX, contentY, leftW, 18),
                     juce::Justification::centredLeft, 1);

    // Spec Card below profileCombo
    int specCardY = profileCombo.getBottom() + 12;
    int specCardH = contentY + contentH - specCardY;
    auto specRect = juce::Rectangle<float>((float)leftX, (float)specCardY, (float)leftW, (float)specCardH);

    g.setColour(juce::Colour(0xff14171b));
    g.fillRoundedRectangle(specRect, 8.0f);
    g.setColour(juce::Colour(0xff273240));
    g.drawRoundedRectangle(specRect.reduced(0.5f), 8.0f, 1.0f);

    const int profileIdx = std::clamp(profileCombo.getSelectedId() - 1, 0, 2);
    juce::Colour profileAccent = (profileIdx == 0) ? Colors::accentRed
                               : (profileIdx == 1) ? Colors::neonCyan
                                                   : Colors::accentAmber;

    // Top accent line on spec card
    g.setColour(profileAccent);
    g.fillRoundedRectangle(specRect.getX() + 8.0f, specRect.getY(), specRect.getWidth() - 16.0f, 3.0f, 1.5f);

    // Profile Title
    g.setFont(getUnifiedFont(14.0f, true));
    g.setColour(Colors::mintWhite);
    juce::String profileHeader = "";
    if (profileIdx == 0)
        profileHeader = isEn ? "PROFILE: MODERN METAL / CORE (Drop A / Drop C, Djent, Deathcore)"
                             : MASTERFIX_STR("ПРОФИЛЬ: MODERN METAL / CORE (Джент, Деткор, Drop A / C)");
    else if (profileIdx == 1)
        profileHeader = isEn ? "PROFILE: HARD / RADIO ROCK (Universal Standard, Grunge, Punk)"
                             : MASTERFIX_STR("ПРОФИЛЬ: HARD / RADIO ROCK (Универсальный стандарт, Гранж)");
    else
        profileHeader = isEn ? "PROFILE: VINTAGE / INDIE / STONER (70s Classic Rock, Vinyl Standard)"
                             : MASTERFIX_STR("ПРОФИЛЬ: VINTAGE / INDIE / STONER (Винтажный рок 70-х, Винил)");

    g.drawFittedText(profileHeader, juce::Rectangle<int>((int)specRect.getX() + 14, (int)specRect.getY() + 10, (int)specRect.getWidth() - 28, 22),
                     juce::Justification::centredLeft, 1);

    // 4 Badges in 2x2 layout
    auto drawBadge = [&](float x, float y, float w, float h, const juce::String& bTitle, const juce::String& bVal, juce::Colour col)
    {
        auto br = juce::Rectangle<float>(x, y, w, h);
        g.setColour(juce::Colour(0xff181c22));
        g.fillRoundedRectangle(br, 6.0f);
        g.setColour(juce::Colour(0xff293442));
        g.drawRoundedRectangle(br.reduced(0.5f), 6.0f, 1.0f);

        // Dot
        g.setColour(col);
        g.fillEllipse(br.getX() + 10.0f, br.getY() + (h - 8.0f) * 0.5f, 8.0f, 8.0f);

        g.setFont(getUnifiedFont(10.5f, true));
        g.setColour(Colors::textMuted);
        g.drawFittedText(bTitle, juce::Rectangle<int>((int)br.getX() + 24, (int)br.getY() + 4, (int)br.getWidth() - 30, 16),
                         juce::Justification::centredLeft, 1);

        g.setFont(getUnifiedFont(12.0f, true));
        g.setColour(Colors::mintWhite);
        g.drawFittedText(bVal, juce::Rectangle<int>((int)br.getX() + 24, (int)br.getY() + 20, (int)br.getWidth() - 30, 18),
                         juce::Justification::centredLeft, 1);
    };

    float badgeY = specRect.getY() + 40.0f;
    float badgeH = 44.0f;
    float badgeW = (specRect.getWidth() - 34.0f) * 0.5f;

    if (profileIdx == 0) // Modern Metal
    {
        drawBadge(specRect.getX() + 12.0f, badgeY, badgeW, badgeH,
                  isEn ? "INFRASONIC HPF (LOW CUT)" : MASTERFIX_STR("ИНФРАЗВУКОВОЙ СРЕЗ (HPF)"),
                  "25 Hz (18 dB/oct) | Drop A / C Sub", Colors::accentRed);
        drawBadge(specRect.getX() + 22.0f + badgeW, badgeY, badgeW, badgeH,
                  isEn ? "BASS MONO-MAKER (SIDE HPF)" : MASTERFIX_STR("МОНОФОНИЗАЦИЯ БАСА (SIDE HPF)"),
                  "95 Hz (12 dB/oct) | Tight Sub Center", Colors::accentGreen);

        drawBadge(specRect.getX() + 12.0f, badgeY + badgeH + 8.0f, badgeW, badgeH,
                  isEn ? "MASTER HIGH CUT (LPF)" : MASTERFIX_STR("ФИЛЬТРАЦИЯ УЛЬТРА-ВЕРХА (LPF)"),
                  "18.5 kHz (12 dB/oct) | Anti-Alias", Colors::accentAmber);
        drawBadge(specRect.getX() + 22.0f + badgeW, badgeY + badgeH + 8.0f, badgeW, badgeH,
                  isEn ? "TONAL CONTOUR (MID/SIDE EQ)" : MASTERFIX_STR("ТОНАЛЬНЫЙ КОНТУР (MID/SIDE)"),
                  "-2.0 dB @ 320 Hz Mid | +1.5 dB Air Side", Colors::neonCyan);
    }
    else if (profileIdx == 1) // Hard Rock
    {
        drawBadge(specRect.getX() + 12.0f, badgeY, badgeW, badgeH,
                  isEn ? "INFRASONIC HPF (LOW CUT)" : MASTERFIX_STR("ИНФРАЗВУКОВОЙ СРЕЗ (HPF)"),
                  "28 Hz (18 dB/oct) | DC Offset Clean", Colors::accentRed);
        drawBadge(specRect.getX() + 22.0f + badgeW, badgeY, badgeW, badgeH,
                  isEn ? "BASS MONO-MAKER (SIDE HPF)" : MASTERFIX_STR("МОНОФОНИЗАЦИЯ БАСА (SIDE HPF)"),
                  "110 Hz (12 dB/oct) | Solid Punch Mono", Colors::accentGreen);

        drawBadge(specRect.getX() + 12.0f, badgeY + badgeH + 8.0f, badgeW, badgeH,
                  isEn ? "MASTER HIGH CUT (LPF)" : MASTERFIX_STR("ФИЛЬТРАЦИЯ УЛЬТРА-ВЕРХА (LPF)"),
                  "19.5 kHz (12 dB/oct) | Natural Air", Colors::accentAmber);
        drawBadge(specRect.getX() + 22.0f + badgeW, badgeY + badgeH + 8.0f, badgeW, badgeH,
                  isEn ? "TONAL CONTOUR (MID/SIDE EQ)" : MASTERFIX_STR("ТОНАЛЬНЫЙ КОНТУР (MID/SIDE)"),
                  "-1.5 dB @ 280 Hz | +1 dB 65 Hz | +1 dB Side", Colors::neonCyan);
    }
    else // Vintage
    {
        drawBadge(specRect.getX() + 12.0f, badgeY, badgeW, badgeH,
                  isEn ? "INFRASONIC HPF (LOW CUT)" : MASTERFIX_STR("ИНФРАЗВУКОВОЙ СРЕЗ (HPF)"),
                  "31 Hz (12 dB/oct) | Analog Roll-off", Colors::accentRed);
        drawBadge(specRect.getX() + 22.0f + badgeW, badgeY, badgeW, badgeH,
                  isEn ? "BASS MONO-MAKER (SIDE HPF)" : MASTERFIX_STR("МОНОФОНИЗАЦИЯ БАСА (SIDE HPF)"),
                  "128 Hz (12 dB/oct) | Vinyl Master Standard", Colors::accentGreen);

        drawBadge(specRect.getX() + 12.0f, badgeY + badgeH + 8.0f, badgeW, badgeH,
                  isEn ? "MASTER HIGH CUT (LPF)" : MASTERFIX_STR("ФИЛЬТРАЦИЯ УЛЬТРА-ВЕРХА (LPF)"),
                  "16.2 kHz (12 dB/oct) | Tape High Cut", Colors::accentAmber);
        drawBadge(specRect.getX() + 22.0f + badgeW, badgeY + badgeH + 8.0f, badgeW, badgeH,
                  isEn ? "TONAL CONTOUR (MID/SIDE EQ)" : MASTERFIX_STR("ТОНАЛЬНЫЙ КОНТУР (MID/SIDE)"),
                  "-1.0 dB @ 300 Hz | +1.5 dB 120 Hz | -1.5 dB 3.8k", Colors::neonCyan);
    }

    // Descriptive text block
    float descY = badgeY + badgeH * 2.0f + 20.0f;
    float descH = specRect.getBottom() - descY - 34.0f;
    juce::String descText = "";

    if (profileIdx == 0)
    {
        descText = isEn ? "Surgical clarity and punch for fast riffs and modern high-gain guitars. Infrasonic HPF cuts DC offset below 25 Hz, while Mono-Maker locks sub-bass (95 Hz) into a monolithic punch. Mid-channel cut at 320 Hz removes boxiness, and 18.5 kHz LPF eliminates digital hash and aliasing."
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

    g.setFont(getUnifiedFont(11.5f, false));
    g.setColour(juce::Colour(0xffc8d2dc));
    g.drawFittedText(descText, juce::Rectangle<int>((int)specRect.getX() + 14, (int)descY, (int)specRect.getWidth() - 28, (int)descH),
                     juce::Justification::topLeft, 5, 0.85f);

    // Bottom Auto-Protection Footer
    g.setFont(getUnifiedFont(10.5f, true));
    g.setColour(Colors::accentGreen.withAlpha(0.90f));
    juce::String protText = isEn ? "* ZERO-UI ENGINE: Infrasonic HPF, Ultrasonic LPF and Bass Mono-Maker are always active automatically."
                                 : MASTERFIX_STR("* АВТО-ЗАЩИТА ZERO-UI: Инфразвуковой срез, срез ультра-верха и моно-бас работают непрерывно.");
    g.drawFittedText(protText, juce::Rectangle<int>((int)specRect.getX() + 10, (int)specRect.getBottom() - 26, (int)specRect.getWidth() - 20, 20),
                     juce::Justification::centred, 1);

    // -------------------------------------------------------------------------
    // RIGHT SECTION: 2 Macro Fader Cards (CLEAN MUD & STEREO AIR)
    // -------------------------------------------------------------------------
    const int cardW = (rightW - 12) / 2;
    const int card1X = rightX;
    const int card2X = rightX + cardW + 12;
    const int faderCardY = contentY;
    const int faderCardH = contentH;

    auto drawFaderCardBg = [&](int x, int y, int w, int h, const juce::String& title, const juce::String& sub,
                               const juce::String& tag, juce::Colour accent, const juce::String& valStr)
    {
        auto r = juce::Rectangle<float>((float)x, (float)y, (float)w, (float)h);
        g.setColour(juce::Colour(0xff181c22));
        g.fillRoundedRectangle(r, 8.0f);
        g.setColour(juce::Colour(0xff2c3542));
        g.drawRoundedRectangle(r.reduced(0.5f), 8.0f, 1.0f);

        // Top accent line
        g.setColour(accent);
        g.fillRoundedRectangle(r.getX() + 8.0f, r.getY(), r.getWidth() - 16.0f, 3.0f, 1.5f);

        // Title
        g.setFont(getUnifiedFont(13.5f, true));
        g.setColour(Colors::mintWhite);
        g.drawFittedText(title, juce::Rectangle<int>(x + 4, y + 10, w - 8, 20), juce::Justification::centred, 1);

        // Subtitle
        g.setFont(getUnifiedFont(10.5f, false));
        g.setColour(Colors::textMuted);
        g.drawFittedText(sub, juce::Rectangle<int>(x + 4, y + 30, w - 8, 16), juce::Justification::centred, 1);

        // Frequency Tag Badge
        auto tagRect = juce::Rectangle<float>((float)x + 12.0f, (float)y + 50.0f, (float)w - 24.0f, 20.0f);
        g.setColour(juce::Colour(0xff101317));
        g.fillRoundedRectangle(tagRect, 4.0f);
        g.setColour(juce::Colour(0xff273240));
        g.drawRoundedRectangle(tagRect.reduced(0.5f), 4.0f, 1.0f);

        g.setFont(getUnifiedFont(10.5f, true));
        g.setColour(accent);
        g.drawFittedText(tag, juce::Rectangle<int>((int)tagRect.getX(), (int)tagRect.getY(), (int)tagRect.getWidth(), (int)tagRect.getHeight()),
                         juce::Justification::centred, 1);

        // Value Badge at Bottom
        auto valRect = juce::Rectangle<float>((float)x + 14.0f, r.getBottom() - 36.0f, (float)w - 28.0f, 24.0f);
        g.setColour(juce::Colour(0xff12161b));
        g.fillRoundedRectangle(valRect, 4.0f);
        g.setColour(accent.withAlpha(0.6f));
        g.drawRoundedRectangle(valRect.reduced(0.5f), 4.0f, 1.0f);

        g.setFont(getUnifiedFont(12.0f, true));
        g.setColour(Colors::mintWhite);
        g.drawFittedText(valStr, juce::Rectangle<int>((int)valRect.getX(), (int)valRect.getY(), (int)valRect.getWidth(), (int)valRect.getHeight()),
                         juce::Justification::centred, 1);
    };

    // 1. Clean Mud Fader Card
    const float mudVal = (float)cleanMudSlider.getValue();
    juce::String mudStr = (mudVal < 0.05f) ? "0.0 dB" : ("-" + juce::String(mudVal, 1) + " dB");
    drawFaderCardBg(card1X, faderCardY, cardW, faderCardH,
                    "CLEAN MUD",
                    isEn ? "MUD CUT" : MASTERFIX_STR("ВЫРЕЗ МУТИ"),
                    "280-320 Hz Mid",
                    Colors::accentAmber,
                    mudStr);

    // 2. Stereo Air Fader Card
    const float airVal = (float)stereoAirSlider.getValue();
    juce::String airStr = (airVal < 0.05f) ? "0.0 dB" : ("+" + juce::String(airVal, 1) + " dB");
    drawFaderCardBg(card2X, faderCardY, cardW, faderCardH,
                    "STEREO AIR",
                    isEn ? "SIDE AIR" : MASTERFIX_STR("ВОЗДУХ ШИНЫ"),
                    "10-12 kHz Side",
                    Colors::neonCyan,
                    airStr);
}

void EQModuleView::resized()
{
    auto cardArea = getLocalBounds().reduced(8);

    const int contentY = cardArea.getY() + 58;
    const int contentH = cardArea.getBottom() - contentY - 8;
    const int rightW = 320;
    const int gap = 14;
    const int leftW = cardArea.getWidth() - rightW - gap - 16;
    const int leftX = cardArea.getX() + 10;
    const int rightX = leftX + leftW + gap;

    // Profile Combo
    profileCombo.setBounds(leftX, contentY + 22, leftW, 36);

    // Two Macro Sliders
    const int cardW = (rightW - 12) / 2;
    const int card1X = rightX;
    const int card2X = rightX + cardW + 12;

    const int sliderY = contentY + 76;
    const int sliderH = contentH - 120;

    cleanMudSlider.setBounds(card1X + 16, sliderY, cardW - 32, sliderH);
    stereoAirSlider.setBounds(card2X + 16, sliderY, cardW - 32, sliderH);
}

} // namespace MasterFixUI
