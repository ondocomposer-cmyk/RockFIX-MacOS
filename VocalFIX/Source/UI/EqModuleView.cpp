#include "EqModuleView.h"
#include "../Common/Localization.h"

namespace VocalFixUI
{

EqModuleView::EqModuleView(juce::AudioProcessorValueTreeState& apvts)
    : apvtsRef(apvts)
{
    visualizer.setMode(VisualizerMode::Equalizer);
    addAndMakeVisible(visualizer);

    addAndMakeVisible(banner);

    // 1. Mud / 180 Hz
    faderMud = std::make_unique<FaderCardComponent>(
        VOCALFIX_STR("ДЕ-БОКС (180 Гц)"),
        VOCALFIX_STR("Срез коробочного гула"),
        Colors::accentAmber);
    faderMud->attachToParameter(apvtsRef, "vocal_eq_mud");
    addAndMakeVisible(*faderMud);

    // 2. Forward / 2 kHz
    faderForward = std::make_unique<FaderCardComponent>(
        VOCALFIX_STR("ФОКУС (2 кГц)"),
        VOCALFIX_STR("Пронзительность в миксе"),
        Colors::accentOrange);
    faderForward->attachToParameter(apvtsRef, "vocal_eq_forward");
    addAndMakeVisible(*faderForward);

    // 3. Clarity / 4.5 kHz
    faderClarity = std::make_unique<FaderCardComponent>(
        VOCALFIX_STR("ЧИТАЕМОСТЬ (4.5 кГц)"),
        VOCALFIX_STR("Артикуляция согласных"),
        Colors::accentGreen);
    faderClarity->attachToParameter(apvtsRef, "vocal_eq_clarity");
    addAndMakeVisible(*faderClarity);

    // 4. Bright / Sand (7.5 kHz Exciter + 6 kHz High-Shelf)
    faderBrightSand = std::make_unique<FaderCardComponent>(
        VOCALFIX_STR("ЯРКОСТЬ / ПЕСОК"),
        VOCALFIX_STR("Общий верх и бархатный песок"),
        Colors::accentCyan);
    faderBrightSand->attachToParameter(apvtsRef, "vocal_eq_bright_sand");
    faderBrightSand->onHoverChanged = [this](bool hovered)
    {
        if (onBrightSandHoverChanged)
            onBrightSandHoverChanged(hovered);
    };
    addAndMakeVisible(*faderBrightSand);

    // 5. Air (12 kHz)
    faderBiteAir = std::make_unique<FaderCardComponent>(
        VOCALFIX_STR("ВОЗДУХ (12 кГц)"),
        VOCALFIX_STR("Шелковый воздух и лоск"),
        Colors::accentPurple);
    faderBiteAir->attachToParameter(apvtsRef, "vocal_eq_bite_air");
    addAndMakeVisible(*faderBiteAir);

    // 6. De-Esser (Transferred from Dynamics to EQ)
    faderDeEsser = std::make_unique<FaderCardComponent>(
        VOCALFIX_STR("ДЕ-ЭССЕР (7.5 кГц)"),
        VOCALFIX_STR("Смягчение сибилянтов"),
        Colors::neonCyan, true);
    faderDeEsser->attachToParameter(apvtsRef, "vocal_dyn_deesser");
    addAndMakeVisible(*faderDeEsser);

    // Universal Output Card
    outputCard.attachToParameter(apvtsRef, "master_output_gain");
    addAndMakeVisible(outputCard);

    // Visualizer draggable nodes (6 parametric and dynamic de-esser bands)
    std::vector<EQBandNode> nodes = {
        { 180.0f,   0.0f, Colors::accentAmber,  "180Hz" },
        { 2000.0f,  0.0f, Colors::accentOrange, "2kHz" },
        { 4500.0f,  0.0f, Colors::accentGreen,  "4.5kHz" },
        { 7500.0f,  0.0f, Colors::accentCyan,   "7.5kHz" },
        { 12000.0f, 0.0f, Colors::accentPurple, "12kHz" },
        { 8200.0f,  0.0f, Colors::neonCyan,     "DE-ESS" }
    };
    visualizer.setEQBands(nodes);

    // Live Slider to Visualizer Node & Curve Sync
    faderMud->onValueChanged = [this](float val)
    {
        visualizer.updateEQBandGain(0, -val);
    };

    faderForward->onValueChanged = [this](float val)
    {
        float eff = (currentMode == 2) ? -1.5f : val;
        visualizer.updateEQBandGain(1, eff);
    };

    faderClarity->onValueChanged = [this](float val)
    {
        visualizer.updateEQBandGain(2, val);
    };

    faderBrightSand->onValueChanged = [this](float val)
    {
        visualizer.updateEQBandGain(3, val * 4.5f);
    };

    faderBiteAir->onValueChanged = [this](float val)
    {
        visualizer.updateEQBandGain(4, val);
    };

    faderDeEsser->onValueChanged = [this](float val)
    {
        float maxDb = (currentMode == 2 ? 9.0f : 6.0f);
        visualizer.updateEQBandGain(5, -val * maxDb);
    };

    // Graph Node to Slider Sync
    visualizer.onEQNodeDragged = [this](int band, float gainDb, float /*freqHz*/)
    {
        switch (band)
        {
            case 0: faderMud->getSlider().setValue(-gainDb); break;
            case 1:
                if (currentMode != 2)
                    faderForward->getSlider().setValue(gainDb);
                break;
            case 2: faderClarity->getSlider().setValue(gainDb); break;
            case 3:
                faderBrightSand->getSlider().setValue(std::clamp(gainDb / 4.5f, 0.0f, 1.0f));
                break;
            case 4: faderBiteAir->getSlider().setValue(gainDb); break;
            case 5:
            {
                float maxDb = (currentMode == 2 ? 9.0f : 6.0f);
                float val = std::clamp(-gainDb / maxDb, 0.0f, 1.0f);
                faderDeEsser->getSlider().setValue(val);
                break;
            }
        }
    };

    updateTexts();
    syncFromParameters();
}

EqModuleView::~EqModuleView()
{
    visualizer.stopTimer();
    visualizer.onEQNodeDragged = nullptr;
    onBrightSandHoverChanged = nullptr;
    if (faderMud) faderMud->onValueChanged = nullptr;
    if (faderForward) faderForward->onValueChanged = nullptr;
    if (faderClarity) faderClarity->onValueChanged = nullptr;
    if (faderBrightSand)
    {
        faderBrightSand->onValueChanged = nullptr;
        faderBrightSand->onHoverChanged = nullptr;
    }
    if (faderBiteAir) faderBiteAir->onValueChanged = nullptr;
    if (faderDeEsser) faderDeEsser->onValueChanged = nullptr;
}

void EqModuleView::syncFromParameters()
{
    if (auto* p = apvtsRef.getRawParameterValue("vocal_eq_mud"))
        faderMud->getSlider().setValue(p->load(), juce::dontSendNotification);

    if (auto* p = apvtsRef.getRawParameterValue("vocal_eq_forward"))
        faderForward->getSlider().setValue(p->load(), juce::dontSendNotification);

    if (auto* p = apvtsRef.getRawParameterValue("vocal_eq_clarity"))
        faderClarity->getSlider().setValue(p->load(), juce::dontSendNotification);

    if (auto* p = apvtsRef.getRawParameterValue("vocal_eq_bright_sand"))
        faderBrightSand->getSlider().setValue(p->load(), juce::dontSendNotification);

    if (auto* p = apvtsRef.getRawParameterValue("vocal_eq_bite_air"))
        faderBiteAir->getSlider().setValue(p->load(), juce::dontSendNotification);

    if (auto* p = apvtsRef.getRawParameterValue("vocal_dyn_deesser"))
        faderDeEsser->getSlider().setValue(p->load(), juce::dontSendNotification);

    updateTelemetryFromParameters();
}

void EqModuleView::updateTelemetryFromParameters()
{
    if (auto* p = apvtsRef.getRawParameterValue("vocal_eq_mud"))
        visualizer.updateEQBandGain(0, -p->load());

    if (auto* p = apvtsRef.getRawParameterValue("vocal_eq_forward"))
    {
        float fwd = (currentMode == 2) ? -1.5f : p->load();
        visualizer.updateEQBandGain(1, fwd);
    }

    if (auto* p = apvtsRef.getRawParameterValue("vocal_eq_clarity"))
        visualizer.updateEQBandGain(2, p->load());

    if (auto* p = apvtsRef.getRawParameterValue("vocal_eq_bright_sand"))
        visualizer.updateEQBandGain(3, p->load() * 4.5f);

    if (auto* p = apvtsRef.getRawParameterValue("vocal_eq_bite_air"))
        visualizer.updateEQBandGain(4, p->load());

    if (auto* p = apvtsRef.getRawParameterValue("vocal_dyn_deesser"))
    {
        float maxDb = (currentMode == 2 ? 9.0f : 6.0f);
        visualizer.updateEQBandGain(5, -p->load() * maxDb);
    }
}

void EqModuleView::setDeEsserGR(float deEsserGR)
{
    if (faderDeEsser != nullptr)
        faderDeEsser->setGainReduction(deEsserGR);
}

void EqModuleView::updateTexts()
{
    bool isRu = (currentLanguage == 0);

    if (currentMode == 0) // AGGRESSIVE / EXTREME VOCAL
    {
        faderMud->setAccentColor(Colors::accentAmber);
        faderForward->setAccentColor(Colors::accentOrange);
        faderClarity->setAccentColor(Colors::accentRed);
        faderBrightSand->setAccentColor(Colors::accentCyan);
        faderBiteAir->setAccentColor(Colors::accentPurple);
        faderDeEsser->setAccentColor(Colors::neonCyan);

        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("ЭКВАЛАЙЗЕР: АГРЕССИЯ, ЯРКОСТЬ ЭКСТРИМА И ДЕ-ЭССИНГ"));
            faderMud->setTitle(VOCALFIX_STR("ДЕ-БОКС (180 Гц)"));
            faderMud->setSubtitle(VOCALFIX_STR("Срез коробочного гула"));
            faderForward->setTitle(VOCALFIX_STR("ФОКУС (2 кГц)"));
            faderForward->setSubtitle(VOCALFIX_STR("Пронзительность в миксе"));
            faderClarity->setTitle(VOCALFIX_STR("РАСЩЕПЛЕНИЕ (4.5 кГц)"));
            faderClarity->setSubtitle(VOCALFIX_STR("Текстура экстрим-подачи"));
            faderBrightSand->setTitle(VOCALFIX_STR("ЯРКОСТЬ / ПЕСОК"));
            faderBrightSand->setSubtitle(VOCALFIX_STR("Общий верх и бархатный песок"));
            faderBiteAir->setTitle(VOCALFIX_STR("ВОЗДУХ (12 кГц)"));
            faderBiteAir->setSubtitle(VOCALFIX_STR("Шелковый воздух и верх"));
            faderDeEsser->setTitle(VOCALFIX_STR("ДЕ-ЭССЕР (7.5 кГц)"));
            faderDeEsser->setSubtitle(VOCALFIX_STR("Свист связок (-6 dB)"));
        }
        else
        {
            banner.setTitle("VOCAL EQ MATRIX: AGGRESSIVE SCREAM DEFINITION & DE-ESSING");
            faderMud->setTitle("DE-BOX (180 Hz)");
            faderMud->setSubtitle("Cut chest resonance");
            faderForward->setTitle("FORWARD (2 kHz)");
            faderForward->setSubtitle("Mix punch and bite");
            faderClarity->setTitle("GRIT TEXTURE (4.5 kHz)");
            faderClarity->setSubtitle("Extreme vocal grit");
            faderBrightSand->setTitle("BRIGHT / SAND");
            faderBrightSand->setSubtitle("Overall presence & silky air grit");
            faderBiteAir->setTitle("AIR (12 kHz)");
            faderBiteAir->setSubtitle("Silky top-end air (+6 dB)");
            faderDeEsser->setTitle("DE-ESSER (7.5 kHz)");
            faderDeEsser->setSubtitle("Scream whistle clamp");
        }
    }
    else if (currentMode == 1) // MELODIC CLEAN VOCAL
    {
        faderMud->setAccentColor(Colors::accentAmber);
        faderForward->setAccentColor(Colors::accentOrange);
        faderClarity->setAccentColor(Colors::accentGreen);
        faderBrightSand->setAccentColor(Colors::accentCyan);
        faderBiteAir->setAccentColor(Colors::accentPurple);
        faderDeEsser->setAccentColor(Colors::neonCyan);

        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("ЭКВАЛАЙЗЕР: БАРХАТ, ШЕЛК, СТУДИЙНЫЙ ЛОСК И ДЕ-ЭССИНГ"));
            faderMud->setTitle(VOCALFIX_STR("ТЕЛО (180 Гц)"));
            faderMud->setSubtitle(VOCALFIX_STR("Грудной регистр и теплота"));
            faderForward->setTitle(VOCALFIX_STR("ПРИСУТСТВИЕ (2.5 кГц)"));
            faderForward->setSubtitle(VOCALFIX_STR("Эффект близости к микрофону"));
            faderClarity->setTitle(VOCALFIX_STR("ЧИТАЕМОСТЬ (4.5 кГц)"));
            faderClarity->setSubtitle(VOCALFIX_STR("Артикуляция согласных"));
            faderBrightSand->setTitle(VOCALFIX_STR("ЯРКОСТЬ / ПЕСОК"));
            faderBrightSand->setSubtitle(VOCALFIX_STR("Общий верх и бархатный песок"));
            faderBiteAir->setTitle(VOCALFIX_STR("ВОЗДУХ (12 кГц)"));
            faderBiteAir->setSubtitle(VOCALFIX_STR("Шелковый воздух и лоск"));
            faderDeEsser->setTitle(VOCALFIX_STR("ДЕ-ЭССЕР (7.5 кГц)"));
            faderDeEsser->setSubtitle(VOCALFIX_STR("Мягкое подавление свиста"));
        }
        else
        {
            banner.setTitle("VOCAL EQ MATRIX: SILKY PRESENCE, SHEEN & DE-ESSING");
            faderMud->setTitle("BODY (180 Hz)");
            faderMud->setSubtitle("Chest warmth and depth");
            faderForward->setTitle("PRESENCE (2.5 kHz)");
            faderForward->setSubtitle("Mic proximity punch");
            faderClarity->setTitle("CLARITY (4.5 kHz)");
            faderClarity->setSubtitle("Consonant definition");
            faderBrightSand->setTitle("BRIGHT / SAND");
            faderBrightSand->setSubtitle("Overall presence & silky air grit");
            faderBiteAir->setTitle("AIR (12 kHz)");
            faderBiteAir->setSubtitle("Smooth high shelf sheen");
            faderDeEsser->setTitle("DE-ESSER (7.5 kHz)");
            faderDeEsser->setSubtitle("Transparent de-essing");
        }
    }
    else // BACKING VOCALS / HARMONIES
    {
        faderMud->setAccentColor(Colors::accentAmber);
        faderForward->setAccentColor(Colors::textMuted);
        faderClarity->setAccentColor(Colors::accentGreen);
        faderBrightSand->setAccentColor(Colors::accentCyan);
        faderBiteAir->setAccentColor(Colors::accentPurple);
        faderDeEsser->setAccentColor(Colors::neonCyan);

        if (isRu)
        {
            banner.setTitle(VOCALFIX_STR("ЭКВАЛАЙЗЕР: УСТУПКА ЧАСТОТ ДЛЯ ЛИДА И ГЛУБОКИЙ ДЕ-ЭССИНГ"));
            faderMud->setTitle(VOCALFIX_STR("ДЕ-БОКС (180 Гц)"));
            faderMud->setSubtitle(VOCALFIX_STR("Глубокий срез под лид"));
            faderForward->setTitle(VOCALFIX_STR("УСТУПКА ЛИДУ (2 кГц)"));
            faderForward->setSubtitle(VOCALFIX_STR("Авто-карман для лида (-1.5 dB)"));
            faderClarity->setTitle(VOCALFIX_STR("СГЛАЖИВАНИЕ (4.5 кГц)"));
            faderClarity->setSubtitle(VOCALFIX_STR("Мягкая пачка без резкости"));
            faderBrightSand->setTitle(VOCALFIX_STR("ЯРКОСТЬ / ПЕСОК"));
            faderBrightSand->setSubtitle(VOCALFIX_STR("Общий верх и бархатный песок"));
            faderBiteAir->setTitle(VOCALFIX_STR("ВОЗДУХ (12 кГц)"));
            faderBiteAir->setSubtitle(VOCALFIX_STR("Рассеянный верхний блеск"));
            faderDeEsser->setTitle(VOCALFIX_STR("ДЕ-ЭССЕР (7.5 кГц)"));
            faderDeEsser->setSubtitle(VOCALFIX_STR("Срез сибилянтов (-9 dB)"));
        }
        else
        {
            banner.setTitle("VOCAL EQ MATRIX: LEAD POCKET SCOOP & DEEP DE-ESSING");
            faderMud->setTitle("DE-BOX (180 Hz)");
            faderMud->setSubtitle("Deep low cut for lead");
            faderForward->setTitle("LEAD POCKET (2 kHz)");
            faderForward->setSubtitle("Dips -1.5 dB for lead vocal");
            faderClarity->setTitle("SMOOTHING (4.5 kHz)");
            faderClarity->setSubtitle("Tame harmony harshness");
            faderBrightSand->setTitle("BRIGHT / SAND");
            faderBrightSand->setSubtitle("Overall presence & silky air grit");
            faderBiteAir->setTitle("AIR (12 kHz)");
            faderBiteAir->setSubtitle("Gentle diffused top shelf");
            faderDeEsser->setTitle("DE-ESSER (7.5 kHz)");
            faderDeEsser->setSubtitle("Split-band clamp (-9 dB)");
        }
    }
}

void EqModuleView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);
    updateTexts();
    repaint();
}

void EqModuleView::setVocalMode(int modeIndex)
{
    currentMode = modeIndex;
    visualizer.setVocalMode(modeIndex);
    visualizer.updateEQBandFreq(1, modeIndex == 1 ? 2500.0f : 2000.0f);
    visualizer.updateEQBandFreq(3, 7500.0f);
    visualizer.updateEQBandFreq(4, 12000.0f);
    visualizer.updateEQBandFreq(5, 8200.0f);
    updateTexts();
    syncFromParameters();
    repaint();
}

void EqModuleView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg(Colors::bgTop, bounds.getCentreX(), bounds.getY(),
                           Colors::bgBottom, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Decorative etched corner lines in bottom right
    const float cx = bounds.getRight();
    const float cy = bounds.getBottom();
    for (int i = 0; i < 6; ++i)
    {
        float offset = (float)(i * 12 + 10);
        g.setColour(juce::Colour(0x0cffffff));
        g.drawLine(cx - offset - 80.0f, cy, cx, cy - offset - 80.0f, 1.0f);
    }
}

void EqModuleView::resized()
{
    const int marginX = 14;
    const int visualizerH = 195;
    const int bannerH = 34;

    visualizer.setBounds(marginX, 6, getWidth() - marginX * 2, visualizerH);
    banner.setBounds(marginX, visualizer.getBottom() + 6, getWidth() - marginX * 2, bannerH);

    int cardsY = banner.getBottom() + 17;
    int cardsH = getHeight() - cardsY - 8;
    int outputW = 150;
    outputCard.setBounds(getWidth() - marginX - outputW, cardsY, outputW, cardsH);

    // 6 Faders Centered in available area
    const int fadersAreaW = outputCard.getX() - marginX - 14;
    const int eqSpacing = 12;
    const int faderW = std::min(132, (fadersAreaW - 5 * eqSpacing) / 6);
    const int totalW = 6 * faderW + 5 * eqSpacing;
    const int startX = marginX + (fadersAreaW - totalW) / 2;

    faderMud->setBounds(startX + 0 * (faderW + eqSpacing), cardsY, faderW, cardsH);
    faderForward->setBounds(startX + 1 * (faderW + eqSpacing), cardsY, faderW, cardsH);
    faderClarity->setBounds(startX + 2 * (faderW + eqSpacing), cardsY, faderW, cardsH);
    faderBrightSand->setBounds(startX + 3 * (faderW + eqSpacing), cardsY, faderW, cardsH);
    faderBiteAir->setBounds(startX + 4 * (faderW + eqSpacing), cardsY, faderW, cardsH);
    faderDeEsser->setBounds(startX + 5 * (faderW + eqSpacing), cardsY, faderW, cardsH);
}

} // namespace VocalFixUI
