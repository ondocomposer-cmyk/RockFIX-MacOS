#include "SnareView.h"

namespace DrumFixUI
{

SnareView::SnareView(SnareFix::SnareFixAudioProcessor& proc)
    : processor(proc)
{
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);

    outputCard.attachToParameter(processor.getAPVTS(), "output_gain");
    addAndMakeVisible(outputCard);

    // --- GATE TAB (matching snare gate.jfif) ---
    gateInfo = std::make_unique<InfoCardComponent>();
    gateInfo->addEntry(DRUMFIX_STR("ПОРОГ"), Colors::accentOrange, DRUMFIX_STR("задает порог срабатывания: отсекает фоновый шум и тихие шорохи между ударами."));
    gateInfo->addEntry(DRUMFIX_STR("ОЧИСТКА ШУМА"), Colors::neonCyan, DRUMFIX_STR("устраняет проникновение тарелок и хэта в микрофон снейра, сохраняя атаку и ghost-ноты."));
    gateInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    addChildComponent(*gateInfo);

    threshFader = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ПОРОГ"), DRUMFIX_STR("УРОВЕНЬ ОТСЕЧКИ"), Colors::accentOrange);
    threshFader->attachToParameter(processor.getAPVTS(), "gate_threshold");
    addChildComponent(*threshFader);

    gateFader = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ОЧИСТКА ШУМА"), DRUMFIX_STR("ДЕБЛИДИНГ"), Colors::neonCyan);
    gateFader->attachToParameter(processor.getAPVTS(), "gate_tightness");
    addChildComponent(*gateFader);

    // --- EQ TAB ---
    eqBody = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ТЕЛО (240 Hz)"), DRUMFIX_STR("Плотность и вес удара."), Colors::accentOrange);
    eqBody->attachToParameter(processor.getAPVTS(), "body");
    addChildComponent(*eqBody);

    eqBox = std::make_unique<FaderCardComponent>(DRUMFIX_STR("КОРОБКА (600 Hz)"), DRUMFIX_STR("Вырезать картонный призвук."), Colors::accentAmber);
    eqBox->attachToParameter(processor.getAPVTS(), "box");
    addChildComponent(*eqBox);

    eqBite = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ЗВОН (2.3 kHz)"), DRUMFIX_STR("Пронзительность и читаемость."), Colors::accentGreen);
    eqBite->attachToParameter(processor.getAPVTS(), "bite");
    addChildComponent(*eqBite);

    eqAttack = std::make_unique<FaderCardComponent>(DRUMFIX_STR("АТАКА (4.0 kHz)"), DRUMFIX_STR("Удар палочки по пластику."), Colors::accentCyan);
    eqAttack->attachToParameter(processor.getAPVTS(), "attack");
    addChildComponent(*eqAttack);

    eqWires = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ПОДСТРУННИК (10 kHz)"), DRUMFIX_STR("Шелест и воздух струн."), Colors::accentPurple);
    eqWires->attachToParameter(processor.getAPVTS(), "wires");
    addChildComponent(*eqWires);

    // Connect EQ visualizer curve
    std::vector<EQBandNode> eqNodes = {
        { 240.0f, 0.0f, Colors::accentOrange, "240Hz" },
        { 600.0f, 0.0f, Colors::accentAmber, "600Hz" },
        { 2300.0f, 0.0f, Colors::accentGreen, "2.3kHz" },
        { 4000.0f, 0.0f, Colors::accentCyan, "4kHz" },
        { 10000.0f, 0.0f, Colors::accentPurple, "10kHz" }
    };
    visualizer.setEQBands(eqNodes);

    visualizer.onEQNodeDragged = [this](int band, float gainDb)
    {
        switch (band)
        {
            case 0: eqBody->getSlider().setValue(std::max(0.0f, gainDb)); break;
            case 1: eqBox->getSlider().setValue(std::max(0.0f, -gainDb)); break;
            case 2: eqBite->getSlider().setValue(std::max(0.0f, gainDb)); break;
            case 3: eqAttack->getSlider().setValue(std::max(0.0f, gainDb)); break;
            case 4: eqWires->getSlider().setValue(std::max(0.0f, gainDb)); break;
        }
    };

    // --- SAT TAB ---
    satInfo = std::make_unique<InfoCardComponent>();
    satInfo->addEntry(DRUMFIX_STR("АНАЛОГОВАЯ ЛЕНТА"), Colors::accentOrange, DRUMFIX_STR("насыщает аналоговыми гармониками, уплотняет тело малого барабана и подчеркивает хруст."));
    satInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    addChildComponent(*satInfo);

    satTape = std::make_unique<FaderCardComponent>(DRUMFIX_STR("АНАЛОГОВАЯ ЛЕНТА"), DRUMFIX_STR("НАСЫЩЕНИЕ ТЕЛА"), Colors::accentOrange);
    satTape->attachToParameter(processor.getAPVTS(), "tape");
    addChildComponent(*satTape);

    // --- COMP TAB ---
    compInfo = std::make_unique<InfoCardComponent>();
    addChildComponent(*compInfo);

    std::vector<CompStyleOption> snareStyles = {
        { DRUMFIX_STR("ОТКРЫТЫЙ"), "OPEN",
          DRUMFIX_STR("Свободная и динамичная подача (Ratio 3:1, атака 35 мс). Сохраняет первозданную микродинамику, дроби и дыхание подструнника без пережатия."),
          "Wide open dynamics (Ratio 3:1, 35 ms attack). Retains full touch sensitivity, ghost notes and snare wire sizzle without choking.",
          Colors::neonCyan },
        { DRUMFIX_STR("ПРОБИВНОЙ"), "CRACK",
          DRUMFIX_STR("Четкий хрустящий щелчок (Ratio 4:1, атака 23 мс, релиз 75 мс). Пробивает малый барабан сквозь плотную стену перегруженных гитар и синтезаторов."),
          "Punchy rimshot bite (Ratio 4:1, 23 ms attack, 75 ms release). Cuts straight through dense guitars and full-frequency modern arrangements.",
          Colors::neonCyan },
        { DRUMFIX_STR("ПЛОТНЫЙ"), "THICK",
          DRUMFIX_STR("Мясистый сустейн и плотное тело (Ratio 4:1, релиз 110 мс). Раскрывает резонанс обечайки и обогащает малый аналоговой теплотой и весом."),
          "Beefy body & tone (Ratio 4:1, 110 ms release). Emphasizes shell resonance and adds harmonic thickness and solid fundamental weight.",
          Colors::accentAmber },
        { DRUMFIX_STR("МОЛОТ"), "SMASH",
          DRUMFIX_STR("Бескомпромиссный напор 1176 (Ratio 8:1, сверхбыстрый отклик). Превращает каждый удар в тяжелый артиллерийский выстрел с агрессивным сустейном."),
          "Crushing 1176 smash (Ratio 8:1, ultra-fast response). Transforms snare hits into heavy explosive impacts with saturated transient punch.",
          Colors::accentRed }
    };

    compStyleCard = std::make_unique<CompStyleCardComponent>(
        DRUMFIX_STR("ХАРАКТЕР МАЛОГО"), "SNARE CHARACTER", snareStyles, Colors::accentRed);

    int initialStyle = 1;
    if (auto* p = processor.getAPVTS().getRawParameterValue("comp_style"))
        initialStyle = (int)std::round(p->load());
    compStyleCard->setSelectedStyle(initialStyle, false);

    compStyleCard->onStyleSelected = [this](int styleIdx)
    {
        if (auto* p = processor.getAPVTS().getParameter("comp_style"))
            p->setValueNotifyingHost(p->convertTo0to1((float)styleIdx));
        updateCompInfo(styleIdx);
    };

    compStyleCard->onStyleHovered = [this](int hoveredIdx)
    {
        if (hoveredIdx >= 0)
            updateCompInfo(hoveredIdx);
        else
            updateCompInfo(compStyleCard->getSelectedStyle());
    };

    addChildComponent(*compStyleCard);
    updateCompInfo(initialStyle);

    // --- LIMIT TAB (AutoVolume P90 Leveler: 2 modes ON / OFF) ---
    limitCard = std::make_unique<LimitCardComponent>(false);
    limitCard->setLoadedFile(processor.getCurrentAudioFilePath());
    {
        bool autoByp = true;
        if (auto* p = processor.getAPVTS().getRawParameterValue("auto_vol_bypass"))
            autoByp = (p->load(std::memory_order_relaxed) > 0.5f);
        limitCard->setSelectedMode(autoByp ? 1 : 0);
    }
    limitCard->onFileSelected = [this](const juce::File& file)
    {
        processor.setCurrentAudioFilePath(file.getFullPathName());
        processor.getAutoVolume().triggerAudioFileAnalysisAsync(file);

        if (limitCard && limitCard->getSelectedMode() == 1)
            limitCard->setSelectedMode(0);
        processor.getAutoVolume().setBypassed(false);
        if (auto* p = processor.getAPVTS().getParameter("auto_vol_bypass"))
            p->setValueNotifyingHost(0.0f);
    };
    limitCard->onModeChanged = [this](int modeIndex)
    {
        const bool bypass = (modeIndex != 0);
        processor.getAutoVolume().setBypassed(bypass);
        if (auto* p = processor.getAPVTS().getParameter("auto_vol_bypass"))
            p->setValueNotifyingHost(bypass ? 1.0f : 0.0f);
    };
    addChildComponent(*limitCard);

    setTab(0);
}

SnareView::~SnareView()
{
    visualizer.stopTimer();
    outputCard.stopTimer();
    if (limitCard)
    {
        limitCard->onFileSelected = nullptr;
        limitCard->onModeChanged = nullptr;
    }
}


void SnareView::setTab(int tabIndex)
{
    currentTab = tabIndex;
    updateTabVisibility();
    resized();
    repaint();
}

void SnareView::updateTabVisibility()
{
    gateInfo->setVisible(currentTab == 0);
    threshFader->setVisible(currentTab == 0);
    gateFader->setVisible(currentTab == 0);

    eqBody->setVisible(currentTab == 1);
    eqBox->setVisible(currentTab == 1);
    eqBite->setVisible(currentTab == 1);
    eqAttack->setVisible(currentTab == 1);
    eqWires->setVisible(currentTab == 1);

    satInfo->setVisible(currentTab == 2);
    satTape->setVisible(currentTab == 2);

    compInfo->setVisible(currentTab == 3);
    compStyleCard->setVisible(currentTab == 3);

    if (limitCard)
        limitCard->setVisible(currentTab == 4);

    switch (currentTab)
    {
        case 0:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("ОЧИСТКА ОТ ЛИШНЕГО ШУМА И ХВОСТОВ") : "TAIL CUT & DE-BLEED");
            visualizer.setMode(VisualizerMode::Gate);
            break;
        case 1:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("ЭКВАЛИЗАЦИЯ МАЛОГО БАРАБАНА") : "SNARE EQUALIZER");
            visualizer.setMode(VisualizerMode::Equalizer);
            break;
        case 2:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("САТУРАЦИЯ МАЛОГО БАРАБАНА") : "SNARE SATURATION");
            visualizer.setMode(VisualizerMode::Saturation);
            break;
        case 3:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("КОМПРЕССОР МАЛОГО БАРАБАНА") : "SNARE COMPRESSOR");
            visualizer.setMode(VisualizerMode::Compressor);
            break;
        case 4:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("АВТОГРОМКОСТЬ МАЛОГО БАРАБАНА (P90)") : "SNARE AUTO-VOLUME LEVELER (P90)");
            visualizer.setMode(VisualizerMode::Limiter);
            break;
    }
}

void SnareView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    updateTabVisibility();

    gateInfo->clearEntries();
    satInfo->clearEntries();
    compInfo->clearEntries();

    if (langIndex == 0) // Russian
    {
        gateInfo->addEntry(DRUMFIX_STR("ПОРОГ"), Colors::accentOrange, DRUMFIX_STR("задает порог срабатывания: отсекает фоновый шум и тихие шорохи между ударами."));
        gateInfo->addEntry(DRUMFIX_STR("ОЧИСТКА ШУМА"), Colors::neonCyan, DRUMFIX_STR("устраняет проникновение тарелок и хэта в микрофон снейра, сохраняя атаку и ghost-ноты."));
        gateInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));

        satInfo->addEntry(DRUMFIX_STR("АНАЛОГОВАЯ ЛЕНТА"), Colors::accentOrange, DRUMFIX_STR("насыщает аналоговыми гармониками, уплотняет тело малого барабана и подчеркивает хруст."));
        satInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));

        compInfo->addEntry("PUNCH", Colors::accentRed, DRUMFIX_STR("подчеркивает удар палочки и плотность атаки."));
        compInfo->addEntry("ENERGY", Colors::accentAmber, DRUMFIX_STR("раскрывает подструнник и дыхание хвоста барабана."));
        compInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));

        threshFader->setTitle(DRUMFIX_STR("ПОРОГ"));
        threshFader->setSubtitle(DRUMFIX_STR("УРОВЕНЬ ОТСЕЧКИ"));
        gateFader->setTitle(DRUMFIX_STR("ОЧИСТКА ШУМА"));
        gateFader->setSubtitle(DRUMFIX_STR("ДЕБЛИДИНГ"));
        eqBody->setTitle(DRUMFIX_STR("ТЕЛО (240 Hz)"));
        eqBody->setSubtitle(DRUMFIX_STR("Плотность и вес удара."));
        eqBox->setTitle(DRUMFIX_STR("КОРОБКА (600 Hz)"));
        eqBox->setSubtitle(DRUMFIX_STR("Вырезать картонный призвук."));
        eqBite->setTitle(DRUMFIX_STR("ЗВОН (2.3 kHz)"));
        eqBite->setSubtitle(DRUMFIX_STR("Пронзительность и читаемость."));
        eqAttack->setTitle(DRUMFIX_STR("АТАКА (4.0 kHz)"));
        eqAttack->setSubtitle(DRUMFIX_STR("Удар палочки по пластику."));
        eqWires->setTitle(DRUMFIX_STR("ПОДСТРУННИК (10 kHz)"));
        eqWires->setSubtitle(DRUMFIX_STR("Шелест и воздух струн."));
        satTape->setTitle(DRUMFIX_STR("АНАЛОГОВАЯ ЛЕНТА"));
        satTape->setSubtitle(DRUMFIX_STR("НАСЫЩЕНИЕ ТЕЛА"));
    }
    else // English
    {
        gateInfo->addEntry("THRESHOLD", Colors::accentOrange, "sets detection threshold: mutes background noise and spill between snare hits.");
        gateInfo->addEntry("DE-BLEED", Colors::neonCyan, "suppresses hi-hat and cymbal spill in the snare mic while preserving attack and ghost notes.");
        gateInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");

        satInfo->addEntry("TAPE DRIVE", Colors::accentOrange, "saturates analog harmonics, thickens snare body, and brings out crack.");
        satInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");

        threshFader->setTitle("THRESHOLD");
        threshFader->setSubtitle("TRIGGER LEVEL");
        gateFader->setTitle("DE-BLEED");
        gateFader->setSubtitle("CYMBAL LEAK");
        eqBody->setTitle("BODY (240 Hz)");
        eqBody->setSubtitle("Snare weight and punch.");
        eqBox->setTitle("BOX (600 Hz)");
        eqBox->setSubtitle("Remove boxy cardboard tone.");
        eqBite->setTitle("BITE (2.3 kHz)");
        eqBite->setSubtitle("Clarity and bite presence.");
        eqAttack->setTitle("ATTACK (4.0 kHz)");
        eqAttack->setSubtitle("Stick attack on drumhead.");
        eqWires->setTitle("WIRES (10 kHz)");
        eqWires->setSubtitle("Snare wire buzz and air.");
        satTape->setTitle("TAPE DRIVE");
        satTape->setSubtitle("BODY SATURATION");
    }

    if (compStyleCard)
    {
        compStyleCard->setLanguage(langIndex);
        updateCompInfo(compStyleCard->getSelectedStyle());
    }

    if (limitCard)
    {
        limitCard->setLanguage(langIndex);
        if (langIndex == 0)
        {
            limitCard->setStep1Texts(DRUMFIX_STR("ШАГ 1: АНАЛИЗ МАЛОГО БАРАБАНА (P90)"),
                                     DRUMFIX_STR("Выберите или перетащите WAV-файл снейра для выравнивания громкости ударов"),
                                     DRUMFIX_STR("ВЫБРАТЬ WAV-ФАЙЛ"));
            limitCard->setStep2Title(DRUMFIX_STR("ШАГ 2: РЕЖИМ АВТОГРОМКОСТИ"));
        }
        else
        {
            limitCard->setStep1Texts("STEP 1: SNARE HIT ANALYSIS (P90)",
                                     "Select or drag & drop snare WAV file for per-hit auto-leveling",
                                     "SELECT WAV FILE");
            limitCard->setStep2Title("STEP 2: AUTO-VOLUME MODE");
        }
    }

    repaint();
}

void SnareView::updateCompInfo(int styleIdx)
{
    if (!compInfo || !compStyleCard) return;
    compInfo->clearEntries();
    const auto& opt = compStyleCard->getOption(styleIdx);
    if (currentLanguage == 0)
    {
        compInfo->addEntry(DRUMFIX_STR("ХАРАКТЕР МАЛОГО"), Colors::accentRed, "");
        compInfo->addEntry(opt.nameRu, opt.accentColor, opt.descRu);
        compInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    }
    else
    {
        compInfo->addEntry("SNARE CHARACTER", Colors::accentRed, "");
        compInfo->addEntry(opt.nameEn, opt.accentColor, opt.descEn);
        compInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");
    }
}

void SnareView::updateMetering()
{
    outputCard.setLevels(processor.getOutputPeakL(), processor.getOutputPeakR());
    visualizer.pushSample(processor.getOutputPeakL());

    if (currentTab == 0) // GATE
    {
        visualizer.setThresholdDb(processor.getGateThreshold());
        float samples[512] {};
        processor.getLatestAudioSamples(samples, 512);
        visualizer.pushGateSamples(samples, 512, processor.getGateEnvelope(), processor.getGateReductionDb());
    }
    else if (currentTab == 1)
    {
        visualizer.updateEQBandGain(0, eqBody->getSlider().getValue());
        visualizer.updateEQBandGain(1, -eqBox->getSlider().getValue());
        visualizer.updateEQBandGain(2, eqBite->getSlider().getValue());
        visualizer.updateEQBandGain(3, eqAttack->getSlider().getValue());
        visualizer.updateEQBandGain(4, eqWires->getSlider().getValue());
    }
    else if (currentTab == 3)
    {
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getLatestCompressorSamples(inSamples, outSamples, 512);
        float gr = processor.getGainReductionDb();
        if (compStyleCard)
        {
            compStyleCard->setGainReduction(gr);
            if (auto* p = processor.getAPVTS().getRawParameterValue("comp_style"))
            {
                int pStyle = (int)std::round(p->load());
                if (pStyle != compStyleCard->getSelectedStyle())
                {
                    compStyleCard->syncFromParameter(pStyle);
                    updateCompInfo(pStyle);
                }
            }
        }
        visualizer.pushCompressorSamples(inSamples, outSamples, 512, gr);
    }
    else if (currentTab == 2)
    {
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getLatestSaturationSamples(inSamples, outSamples, 512);
        float tapeVal = (float)satTape->getSlider().getValue() * 0.01f;
        float drive = std::max(tapeVal, processor.getTapeDriveMeter());
        visualizer.pushSaturationSamples(inSamples, outSamples, 512, drive, 0.0f);
    }
    else if (currentTab == 4) // LIMIT (AutoVolume)
    {
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getLatestAutoVolSamples(inSamples, outSamples, 512);
        float deltaDb = processor.getAutoVolumeGainDeltaDb();
        if (limitCard)
        {
            limitCard->setLevel(std::abs(deltaDb));
            bool autoByp = true;
            if (auto* p = processor.getAPVTS().getRawParameterValue("auto_vol_bypass"))
                autoByp = (p->load(std::memory_order_relaxed) > 0.5f);
            int targetMode = autoByp ? 1 : 0;
            if (limitCard->getSelectedMode() != targetMode)
                limitCard->setSelectedMode(targetMode);
            if (processor.getCurrentAudioFilePath() != limitCard->getLoadedFilePath())
                limitCard->setLoadedFile(processor.getCurrentAudioFilePath());
        }
        visualizer.pushLimiterSamples(inSamples, outSamples, 512, std::max(0.0f, -deltaDb), deltaDb);
    }
}

void SnareView::loadAudioFile(const juce::File& file)
{
    if (!file.existsAsFile())
        return;
    if (limitCard)
    {
        limitCard->setLoadedFile(file.getFullPathName());
        if (limitCard->onFileSelected)
            limitCard->onFileSelected(file);
    }
}

void SnareView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg(Colors::bgTop, bounds.getCentreX(), bounds.getY(),
                           Colors::bgBottom, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    const float cx = bounds.getRight();
    const float cy = bounds.getBottom();
    for (int i = 0; i < 6; ++i)
    {
        float offset = (float)(i * 12 + 10);
        g.setColour(juce::Colour(0x0cffffff));
        g.drawLine(cx - offset - 80.0f, cy, cx, cy - offset - 80.0f, 1.0f);
    }
}

void SnareView::resized()
{
    const int marginX = 14;
    const int visualizerH = 195;
    const int bannerH = 34;

    visualizer.setBounds(marginX, 6, getWidth() - marginX * 2, visualizerH);
    banner.setBounds(marginX, visualizer.getBottom() + 6, getWidth() - marginX * 2, bannerH);

    int cardsY = banner.getBottom() + 17; // Half banner thickness (34/2 = 17)
    int cardsH = getHeight() - cardsY - 8;
    int outputW = 150;
    outputCard.setBounds(getWidth() - marginX - outputW, cardsY, outputW, cardsH);

    int leftAreaW = outputCard.getX() - marginX - 10;
    int visualizerCenterX = visualizer.getX() + visualizer.getWidth() / 2;

    if (currentTab == 0) // GATE: Info + 2 faders centered relative to graph
    {
        int spacing = 14;
        int infoW = 288;
        int faderW = 150;
        gateInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int totalW = 2 * faderW + spacing;
        int startX = visualizerCenterX - totalW / 2;
        threshFader->setBounds(startX, cardsY, faderW, cardsH);
        gateFader->setBounds(startX + faderW + spacing, cardsY, faderW, cardsH);
    }
    else if (currentTab == 1) // EQ: 5 faders centered
    {
        int faderW = 150;
        int eqSpacing = 10;
        int totalW = 5 * faderW + 4 * eqSpacing;
        int fadersAreaW = outputCard.getX() - marginX - 14;
        int startX = marginX + (fadersAreaW - totalW) / 2;
        eqBody->setBounds(startX + 0 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqBox->setBounds(startX + 1 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqBite->setBounds(startX + 2 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqAttack->setBounds(startX + 3 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqWires->setBounds(startX + 4 * (faderW + eqSpacing), cardsY, faderW, cardsH);
    }
    else if (currentTab == 2) // SAT: Info + fader centered relative to graph
    {
        int spacing = 14;
        int infoW = 288;
        int faderW = 150;
        satInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int satX = visualizerCenterX - faderW / 2;
        satTape->setBounds(satX, cardsY, faderW, cardsH);
    }
    else if (currentTab == 3) // COMP: Info + Style Card
    {
        int spacing = 14;
        int infoW = 300;
        compInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int styleX = compInfo->getRight() + spacing;
        int styleW = outputCard.getX() - 14 - styleX;
        compStyleCard->setBounds(styleX, cardsY, styleW, cardsH);
    }
    else if (currentTab == 4 && limitCard) // LIMIT
    {
        limitCard->setBounds(marginX, cardsY, outputCard.getX() - marginX - 14, cardsH);
    }
}

} // namespace DrumFixUI
