#include "BassView.h"
#include "../PluginProcessor.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

BassView::BassView(GuitarFixAudioProcessor& proc)
    : processor(proc)
{
    const bool isEn = AsanovSound::Localization::isEnglish();

    visualizer.setSidechainSource(SidechainSource::Kick);
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);

    // Universal Output Card pinned to right
    outputCard.attachToParameter(processor.getAPVTS(), "output_gain");
    addAndMakeVisible(outputCard);

    // =========================================================================
    // TAB 0: SIDECHAIN (65 Hz Collision Ducker)
    // =========================================================================
    scInfo = std::make_unique<InfoCardComponent>();
    addChildComponent(*scInfo);

    scRecovery = std::make_unique<FaderCardComponent>(
        GUITARFIX_STR("ВОССТАНОВЛЕНИЕ"),
        "",
        Colors::accentAmber);
    scRecovery->attachToParameter(processor.getAPVTS(), "bass_recovery");
    addChildComponent(*scRecovery);

    // =========================================================================
    // TAB 1: SAT (Neural Darkglass Djent Saturation + SansAmp Clank)
    // =========================================================================
    satInfo = std::make_unique<InfoCardComponent>();
    addChildComponent(*satInfo);

    satClank = std::make_unique<FaderCardComponent>(
        isEn ? "CLANK" : GUITARFIX_STR("ЛЯЗГ ЛАДОВ"),
        "",
        Colors::accentCyan);
    satClank->attachToParameter(processor.getAPVTS(), "bass_clank");
    addChildComponent(*satClank);

    satGrit = std::make_unique<FaderCardComponent>(
        isEn ? "GRIT" : GUITARFIX_STR("ПЕРЕГРУЗ"),
        "",
        Colors::accentRed);
    satGrit->attachToParameter(processor.getAPVTS(), "bass_grit");
    addChildComponent(*satGrit);

    // =========================================================================
    // TAB 2: EQ (5 Surgical Bands + Hidden 20 Hz Sub HPF)
    // =========================================================================
    eqBody = std::make_unique<FaderCardComponent>(
        GUITARFIX_STR("ТЕЛО (80 Гц)"),
        isEn ? "Add foundation & note weight" : GUITARFIX_STR("Фундамент и плотность нот баса"),
        Colors::accentOrange);
    eqBody->attachToParameter(processor.getAPVTS(), "bass_body");
    addChildComponent(*eqBody);

    eqDebox = std::make_unique<FaderCardComponent>(
        GUITARFIX_STR("ДЕ-БОКС (500 Гц)"),
        isEn ? "Cut boxy & hollow resonance" : GUITARFIX_STR("Срез коробочного полого призвука"),
        Colors::accentAmber);
    eqDebox->attachToParameter(processor.getAPVTS(), "bass_debox");
    addChildComponent(*eqDebox);

    eqGrowl = std::make_unique<FaderCardComponent>(
        GUITARFIX_STR("РЫК (1.3 кГц)"),
        isEn ? "Midrange growl & vocal bass cut" : GUITARFIX_STR("Читаемость партии баса в миксе"),
        Colors::accentGreen);
    eqGrowl->attachToParameter(processor.getAPVTS(), "bass_growl");
    addChildComponent(*eqGrowl);

    eqBite = std::make_unique<FaderCardComponent>(
        GUITARFIX_STR("АТАКА (2.5 кГц)"),
        isEn ? "Pick definition & finger snap" : GUITARFIX_STR("Острота пальцев и медиатора"),
        Colors::accentCyan);
    eqBite->attachToParameter(processor.getAPVTS(), "bass_bite");
    addChildComponent(*eqBite);

    eqHighCut = std::make_unique<FaderCardComponent>(
        GUITARFIX_STR("СРЕЗ ВЕРХА"),
        isEn ? "Tame hiss & string scrape" : GUITARFIX_STR("Срез лишнего песка и свиста"),
        Colors::accentPurple);
    eqHighCut->attachToParameter(processor.getAPVTS(), "bass_high_cut");
    addChildComponent(*eqHighCut);

    // Connect EQ visualizer curve & interactive drag
    std::vector<EQBandNode> eqNodes = {
        { 80.0f, 0.0f, Colors::accentOrange, "80Hz" },
        { 500.0f, 0.0f, Colors::accentAmber, "500Hz" },
        { 1300.0f, 0.0f, Colors::accentGreen, "1.3kHz" },
        { 2500.0f, 0.0f, Colors::accentCyan, "2.5kHz" }
    };
    visualizer.setEQBands(eqNodes);

    visualizer.onEQNodeDragged = [this](int band, float gainDb)
    {
        switch (band)
        {
            case 0: eqBody->getSlider().setValue(gainDb); break;
            case 1: eqDebox->getSlider().setValue(-gainDb); break;
            case 2: eqGrowl->getSlider().setValue(gainDb); break;
            case 3: eqBite->getSlider().setValue(gainDb); break;
        }
    };

    // =========================================================================
    // TAB 3: COMP (Zero-Guesswork 4 Styles: Natural, Punchy, Solid, Smash)
    // =========================================================================
    compInfo = std::make_unique<InfoCardComponent>();
    addChildComponent(*compInfo);

    std::vector<CompStyleOption> bassStyles = {
        {
            GUITARFIX_STR("ЖИВОЙ"),
            "NATURAL",
            GUITARFIX_STR("Деликатное выравнивание динамики без потери живости пальцев или медиатора. Идеально для баллад, инди, джаза и легкого рока."),
            "Gentle dynamic leveling that preserves natural finger or pick feel. Ideal for ballads, indie, jazz, and light rock.",
            Colors::accentGreen
        },
        {
            GUITARFIX_STR("ПРОБИВНОЙ"),
            "PUNCHY",
            GUITARFIX_STR("Сбалансированный студийный панч: пропускает щелчок медиатора и плотно держит тело баса в такт ритму. Универсальный стандарт."),
            "Balanced studio punch: lets pick attack through while locking the bass body in rhythm. The universal rock standard.",
            Colors::neonCyan
        },
        {
            GUITARFIX_STR("МОНОЛИТ"),
            "SOLID",
            GUITARFIX_STR("Плотная, ровная стена низа без провалов на быстрых партиях. Делает фундамент микса густым, тяжелым и непоколебимым."),
            "Dense, rock-solid low-end wall with zero dropouts on fast passages. Makes the mix foundation thick and immovable.",
            Colors::accentAmber
        },
        {
            GUITARFIX_STR("БЕТОН"),
            "SMASH",
            GUITARFIX_STR("Экстремальная рок/метал-фиксация (стиль 1176). Каждая нота выстреливает с одинаковой мощью сквозь самую плотную стену гитар."),
            "Extreme rock/metal lock (1176 style). Every single note hits with equal power through the densest wall of guitars.",
            Colors::accentRed
        }
    };

    compStyleCard = std::make_unique<CompStyleCardComponent>(
        GUITARFIX_STR("ХАРАКТЕР БАСА"), "BASS CHARACTER", bassStyles, Colors::accentRed);

    int initialStyle = 1;
    if (auto* p = processor.getAPVTS().getRawParameterValue("bass_comp_style"))
        initialStyle = std::clamp((int)std::round(p->load()), 0, 3);
    compStyleCard->setSelectedStyle(initialStyle, false);

    compStyleCard->onStyleSelected = [this](int styleIdx)
    {
        if (auto* p = processor.getAPVTS().getParameter("bass_comp_style"))
            p->setValueNotifyingHost(p->convertTo0to1((float)styleIdx));
        updateCompInfo(styleIdx);
        if (onStyleSelected)
            onStyleSelected(styleIdx);
    };

    compStyleCard->onStyleHovered = [this](int hoveredIdx)
    {
        if (hoveredIdx >= 0)
            updateCompInfo(hoveredIdx);
        else if (compStyleCard)
            updateCompInfo(compStyleCard->getSelectedStyle());
    };

    addChildComponent(*compStyleCard);
    updateCompInfo(initialStyle);

    updateTexts();
    setTab(0); // Default to SIDECHAIN tab
}

BassView::~BassView()
{
    visualizer.stopTimer();
    outputCard.stopTimer();
    onStyleSelected = nullptr;

    scRecovery.reset();
    scInfo.reset();
    satClank.reset();
    satGrit.reset();
    satInfo.reset();
    eqBody.reset();
    eqDebox.reset();
    eqGrowl.reset();
    eqBite.reset();
    eqHighCut.reset();
    compInfo.reset();
    if (compStyleCard)
    {
        compStyleCard->onStyleSelected = nullptr;
        compStyleCard->onStyleHovered = nullptr;
    }
    compStyleCard.reset();
}

void BassView::setTab(int tabIndex)
{
    currentTab = std::clamp(tabIndex, 0, 3);
    updateTabVisibility();

    switch (currentTab)
    {
        case 0: visualizer.setMode(VisualizerMode::Sidechain); break;
        case 1: visualizer.setMode(VisualizerMode::Saturation); break;
        case 2: visualizer.setMode(VisualizerMode::Equalizer); break;
        case 3: visualizer.setMode(VisualizerMode::Compressor); break;
        default: visualizer.setMode(VisualizerMode::Sidechain); break;
    }

    updateTexts();
    resized();
    repaint();
}

void BassView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);
    if (compStyleCard)
        compStyleCard->setLanguage(langIndex);
    updateTexts();
    repaint();
}

void BassView::updateTexts()
{
    const bool isEn = (currentLanguage == 1);

    if (currentTab == 0) // SIDECHAIN
    {
        banner.setTitle(isEn ? "65 Hz DYNAMIC RESONANCE COLLISION RESOLVER"
                             : GUITARFIX_STR("ДИНАМИЧЕСКИЙ РЕЗОНАНСНЫЙ ПОДАВИТЕЛЬ КОНФЛИКТА 65 Гц"));

        scInfo->clearEntries();
        scInfo->addEntry(isEn ? "SIDECHAIN:" : GUITARFIX_STR("САЙДЧЕЙН:"), Colors::neonCyan,
            isEn ? "Automatic ducking of bass fundamental resonance (65 Hz, -5 dB) on every kick drum transient."
                 : GUITARFIX_STR("Автоматическое подавление конфликта баса с бочкой на частоте 65 Гц при каждом ударе бочки."));
        scInfo->addEntry(isEn ? "RECOVERY:" : GUITARFIX_STR("ВОССТАНОВЛЕНИЕ:"), Colors::accentAmber,
            isEn ? "Controls how fast the bass sub-bass recovers (25-200 ms) to keep the low end tight."
                 : GUITARFIX_STR("Регулирует время возврата саб-баса (25-200 мс), сохраняя низ монолитным и чистым."));
        scInfo->setFooterText(isEn ? "LISTEN TOGETHER WITH KICK DRUM TO DIAL IN THE TIGHTEST GROOVE."
                                   : GUITARFIX_STR("ПРИ НАСТРОЙКЕ СЛУШАТЬ ВМЕСТЕ С БОЧКОЙ ДЛЯ СОГЛАСОВАНИЯ КАЧА."));

        scRecovery->setTitle(isEn ? "RECOVERY (ms)" : GUITARFIX_STR("ВОССТАНОВЛЕНИЕ"));
        scRecovery->setSubtitle("");
    }
    else if (currentTab == 1) // SAT
    {
        banner.setTitle(isEn ? "SATURATION WITH CABINET EMULATORS & GUITAR EFFECTS"
                             : GUITARFIX_STR("НАСЫЩЕНИЕ ЭМУЛЯТОРАМИ КАБИНЕТОВ И ГИТАРНЫХ ЭФФЕКТОВ"));

        satInfo->clearEntries();
        satInfo->addEntry(isEn ? "CLANK:" : GUITARFIX_STR("ЛЯЗГ ЛАДОВ:"), Colors::accentCyan,
            isEn ? "SansAmp clank chain: 1.4 kHz attack band-pass, +6 dB presence bell @ 2.8 kHz, and dual-stage transient shaper for biting fret clatter."
                 : GUITARFIX_STR("Эмуляция цепи SansAmp: полосовой фильтр атаки 1.4 кГц, презенс-колокол +6 дБ на 2.8 кГц и быстрый транзиент-шейпер для высекания четкого металлического удара о лады."));
        satInfo->addEntry(isEn ? "GRIT:" : GUITARFIX_STR("ПЕРЕГРУЗ:"), Colors::accentRed,
            isEn ? "Darkglass B7K neural drive: mid saturation above 180 Hz, 2.4 kHz Pre-EQ boost, 8x10 cab curve with 3.8 kHz anti-fizz LPF, and auto-loudness scaling."
                 : GUITARFIX_STR("Нейросеть Darkglass B7K: перегруз середины выше 180 Гц, Pre-EQ буст 2.4 кГц, басовый кабинет 8x10 со срезом верха 3.8 кГц и умная автокомпенсация громкости."));
        satInfo->setFooterText(isEn ? "ADD SATURATION WHILE LISTENING TO THE FULL MIX."
                                   : GUITARFIX_STR("ДОБАВЛЯТЬ САТУРАЦИЮ НЕОБХОДИМО ПРИ ПРОСЛУШИВАНИИ ВСЕГО ТРЕКА."));

        satClank->setTitle(isEn ? "CLANK" : GUITARFIX_STR("ЛЯЗГ ЛАДОВ"));
        satClank->setSubtitle("");

        satGrit->setTitle(isEn ? "GRIT" : GUITARFIX_STR("ПЕРЕГРУЗ"));
        satGrit->setSubtitle("");
    }
    else if (currentTab == 2) // EQ
    {
        banner.setTitle(isEn ? "SURGICAL BASS EQUALIZER + HIDDEN 20 Hz SUB HPF"
                             : GUITARFIX_STR("ХИРУРГИЧЕСКИЙ ЭКВАЛАЙЗЕР БАСА + 20 Гц SUB HPF"));

        eqBody->setTitle(isEn ? "BODY (80 Hz)" : GUITARFIX_STR("ТЕЛО (80 Гц)"));
        eqBody->setSubtitle(isEn ? "Add foundation & note weight"
                                 : GUITARFIX_STR("Фундамент и плотность нот баса"));

        eqDebox->setTitle(isEn ? "DE-BOX (500 Hz)" : GUITARFIX_STR("ДЕ-БОКС (500 Гц)"));
        eqDebox->setSubtitle(isEn ? "Cut boxy & hollow resonance"
                                  : GUITARFIX_STR("Срез коробочного полого призвука"));

        eqGrowl->setTitle(isEn ? "GROWL (1.3 kHz)" : GUITARFIX_STR("РЫК (1.3 кГц)"));
        eqGrowl->setSubtitle(isEn ? "Midrange growl & vocal bass cut"
                                  : GUITARFIX_STR("Читаемость партии баса в миксе"));

        eqBite->setTitle(isEn ? "BITE (2.5 kHz)" : GUITARFIX_STR("АТАКА (2.5 кГц)"));
        eqBite->setSubtitle(isEn ? "Pick definition & finger snap"
                                 : GUITARFIX_STR("Острота пальцев и медиатора"));

        eqHighCut->setTitle(isEn ? "HIGH CUT" : GUITARFIX_STR("СРЕЗ ВЕРХА"));
        eqHighCut->setSubtitle(isEn ? "Tame hiss & string scrape"
                                    : GUITARFIX_STR("Срез лишнего песка и свиста"));
    }
    else if (currentTab == 3) // COMP
    {
        banner.setTitle(isEn ? "STUDIO BASS COMPRESSOR"
                             : GUITARFIX_STR("СТУДИЙНЫЙ КОМПРЕССОР БАС-ГИТАРЫ"));

        updateCompInfo(compStyleCard ? compStyleCard->getSelectedStyle() : 1);
    }
}

void BassView::updateCompInfo(int styleIdx)
{
    if (!compInfo || !compStyleCard)
        return;

    compInfo->clearEntries();
    const auto& opt = compStyleCard->getOption(styleIdx);
    const bool isEn = (currentLanguage == 1);

    if (!isEn)
    {
        compInfo->addEntry(GUITARFIX_STR("КОМПРЕССИЯ БАС-ГИТАРЫ"), Colors::accentRed, "");
        compInfo->addEntry(opt.nameRu, opt.accentColor, opt.descRu);
        compInfo->setFooterText(GUITARFIX_STR("НАСТРАИВАТЬ КОМПРЕССИЮ НЕОБХОДИМО ПРИ ПРОСЛУШИВАНИИ БАСА ВМЕСТЕ С БАРАБАНАМИ."));
    }
    else
    {
        compInfo->addEntry("BASS COMPRESSION", Colors::accentRed, "");
        compInfo->addEntry(opt.nameEn, opt.accentColor, opt.descEn);
        compInfo->setFooterText("ADJUST COMPRESSION WHILE LISTENING TO BASS WITH DRUMS.");
    }
}

void BassView::updateTabVisibility()
{
    scInfo->setVisible(currentTab == 0);
    scRecovery->setVisible(currentTab == 0);

    satInfo->setVisible(currentTab == 1);
    satClank->setVisible(currentTab == 1);
    satGrit->setVisible(currentTab == 1);

    eqBody->setVisible(currentTab == 2);
    eqDebox->setVisible(currentTab == 2);
    eqGrowl->setVisible(currentTab == 2);
    eqBite->setVisible(currentTab == 2);
    eqHighCut->setVisible(currentTab == 2);

    compInfo->setVisible(currentTab == 3);
    if (compStyleCard)
        compStyleCard->setVisible(currentTab == 3);
}

void BassView::updateMetering()
{
    animTime += 0.05f;

    // Output card update
    outputCard.setLevels(processor.getOutputPeakL(), processor.getOutputPeakR());

    if (currentTab == 0) // SIDECHAIN
    {
        visualizer.updateSidechain(processor.isKickConnected(), processor.getDuckerGR(), processor.getWaveSample());
    }
    else if (currentTab == 1) // SAT
    {
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getLatestSaturationSamples(inSamples, outSamples, 512);

        float clankVal = (float)satClank->getSlider().getValue() * 0.01f;
        float gritVal  = (float)satGrit->getSlider().getValue() * 0.01f;
        float drive = std::max(gritVal, processor.getGritRms());
        float sub   = std::max(0.35f, processor.getSubRms() * 1.5f);

        visualizer.pushSaturationSamples(inSamples, outSamples, 512, drive, sub);
        visualizer.updateSaturation(processor.getSubRms(), processor.getClankRms(), processor.getGritRms(),
                                   processor.getOutputPeakL(), processor.getOutputPeakR());
    }
    else if (currentTab == 2) // EQ
    {
        visualizer.updateEQBandGain(0, (float)eqBody->getSlider().getValue());
        visualizer.updateEQBandGain(1, -(float)eqDebox->getSlider().getValue());
        visualizer.updateEQBandGain(2, (float)eqGrowl->getSlider().getValue());
        visualizer.updateEQBandGain(3, (float)eqBite->getSlider().getValue());

        float hcVal = (float)eqHighCut->getSlider().getValue();
        float hcHz = 12000.0f - (hcVal * 0.01f) * 8000.0f;
        visualizer.setHighCutFreq(hcHz);
    }
    else if (currentTab == 3) // COMP
    {
        float gr = processor.getCompGR();
        if (compStyleCard)
        {
            compStyleCard->setGainReduction(gr);

            if (auto* p = processor.getAPVTS().getRawParameterValue("bass_comp_style"))
            {
                int pStyle = std::clamp((int)std::round(p->load()), 0, 3);
                if (pStyle != compStyleCard->getSelectedStyle())
                {
                    compStyleCard->syncFromParameter(pStyle);
                    updateCompInfo(pStyle);
                }
            }
        }
        visualizer.updateCompressor(gr, processor.getWaveSample());
    }
}

void BassView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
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

void BassView::resized()
{
    const int marginX = 14;
    const int visualizerH = 195;
    const int bannerH = 34;

    visualizer.setBounds(marginX, 6, getWidth() - marginX * 2, visualizerH);
    banner.setBounds(marginX, visualizer.getBottom() + 6, getWidth() - marginX * 2, bannerH);

    int cardsY = banner.getBottom() + 17;
    int cardsH = getHeight() - cardsY - 8;
    int outputW = 130;
    outputCard.setBounds(getWidth() - marginX - outputW, cardsY, outputW, cardsH);

    int visualizerCenterX = visualizer.getX() + visualizer.getWidth() / 2;

    if (currentTab == 0) // SIDECHAIN: Info card + 1 fader
    {
        int infoW = 288;
        int faderW = 150;
        scInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int recX = visualizerCenterX - faderW / 2;
        scRecovery->setBounds(recX, cardsY, faderW, cardsH);
    }
    else if (currentTab == 1) // SAT: Info card + 2 faders
    {
        int spacing = 14;
        int infoW = 310;
        int faderW = 150;
        satInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int totalW = 2 * faderW + spacing;
        int startX = visualizerCenterX - totalW / 2;
        satClank->setBounds(startX, cardsY, faderW, cardsH);
        satGrit->setBounds(startX + faderW + spacing, cardsY, faderW, cardsH);
    }
    else if (currentTab == 2) // EQ: 5 faders centered
    {
        int faderW = 150;
        int eqSpacing = 10;
        int totalW = 5 * faderW + 4 * eqSpacing;
        int fadersAreaW = outputCard.getX() - marginX - 14;
        int startX = marginX + (fadersAreaW - totalW) / 2;

        eqBody->setBounds(startX + 0 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqDebox->setBounds(startX + 1 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqGrowl->setBounds(startX + 2 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqBite->setBounds(startX + 3 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqHighCut->setBounds(startX + 4 * (faderW + eqSpacing), cardsY, faderW, cardsH);
    }
    else if (currentTab == 3) // COMP: Info card (W=300) + Style Card filling to Output Card
    {
        int infoW = 300;
        compInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int styleX = compInfo->getRight() + 14;
        int styleW = outputCard.getX() - styleX - 14;
        if (compStyleCard)
            compStyleCard->setBounds(styleX, cardsY, styleW, cardsH);
    }
}

} // namespace GuitarFixUI
