#include "KickView.h"

namespace DrumFixUI
{

KickView::KickView(KickFixer::KickFixerAudioProcessor& proc)
    : processor(proc)
{
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);

    // Universal Output Card
    outputCard.attachToParameter(processor.getAPVTS(), "output_gain");
    addAndMakeVisible(outputCard);

    // --- GATE TAB ---
    gateInfo = std::make_unique<InfoCardComponent>();
    gateInfo->addEntry(DRUMFIX_STR("ПОРОГ"), Colors::accentOrange, DRUMFIX_STR("задает уровень срабатывания гейта: отсекает фоновый шум и тихие проникновения между ударами."));
    gateInfo->addEntry(DRUMFIX_STR("ПОДРЕЗКА ХВОСТОВ"), Colors::accentGreen, DRUMFIX_STR("устраняет низкочастотный гул и укорачивает затухание после удара бочки."));
    gateInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    addChildComponent(*gateInfo);

    threshFader = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ПОРОГ"), DRUMFIX_STR("УРОВЕНЬ ОТСЕЧКИ"), Colors::accentOrange);
    threshFader->attachToParameter(processor.getAPVTS(), "gate_threshold");
    addChildComponent(*threshFader);

    gateFader = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ПОДРЕЗКА ХВОСТОВ"), DRUMFIX_STR("ОЧИСТКА ГУЛА"), Colors::accentGreen);
    gateFader->attachToParameter(processor.getAPVTS(), "gate_tightness");
    addChildComponent(*gateFader);

    // --- EQ TAB (matching kick eq.jfif) ---
    eqBody = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ТЕЛО (60 Hz)"), DRUMFIX_STR("Добавить тела, если не хватает."), Colors::accentRed);
    eqBody->attachToParameter(processor.getAPVTS(), "body");
    addChildComponent(*eqBody);

    eqMud = std::make_unique<FaderCardComponent>(DRUMFIX_STR("МУТЬ (250 Hz)"), DRUMFIX_STR("Вырезать мутность, если она есть."), Colors::accentAmber);
    eqMud->attachToParameter(processor.getAPVTS(), "mud");
    addChildComponent(*eqMud);

    eqPlastic = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ПЛАСТИК (800 Hz)"), DRUMFIX_STR("Вырезать \"пластик\", если есть."), Colors::accentGreen);
    eqPlastic->attachToParameter(processor.getAPVTS(), "plastic");
    addChildComponent(*eqPlastic);

    eqAttack = std::make_unique<FaderCardComponent>(DRUMFIX_STR("АТАКА (3.5 kHz)"), DRUMFIX_STR("Добавить щелчка атаки, если мало."), Colors::accentCyan);
    eqAttack->attachToParameter(processor.getAPVTS(), "attack");
    addChildComponent(*eqAttack);

    eqClick = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ЩЕЛЧОК (8.0 kHz)"), DRUMFIX_STR("Добавить воздуха и разборчивости."), Colors::accentPurple);
    eqClick->attachToParameter(processor.getAPVTS(), "click");
    addChildComponent(*eqClick);

    // Connect EQ visualizer curve
    std::vector<EQBandNode> eqNodes = {
        { 60.0f, 0.0f, Colors::accentRed, "60Hz" },
        { 250.0f, 0.0f, Colors::accentAmber, "250Hz" },
        { 800.0f, 0.0f, Colors::accentGreen, "800Hz" },
        { 3500.0f, 0.0f, Colors::accentCyan, "3.5kHz" },
        { 8000.0f, 0.0f, Colors::accentPurple, "8kHz" }
    };
    visualizer.setEQBands(eqNodes);

    visualizer.onEQNodeDragged = [this](int band, float gainDb)
    {
        switch (band)
        {
            case 0: eqBody->getSlider().setValue(std::max(0.0f, gainDb)); break;
            case 1: eqMud->getSlider().setValue(std::max(0.0f, -gainDb)); break;
            case 2: eqPlastic->getSlider().setValue(std::max(0.0f, -gainDb)); break;
            case 3: eqAttack->getSlider().setValue(std::max(0.0f, gainDb)); break;
            case 4: eqClick->getSlider().setValue(std::max(0.0f, gainDb)); break;
        }
    };

    // --- SAT TAB ---
    satInfo = std::make_unique<InfoCardComponent>();
    satInfo->addEntry(DRUMFIX_STR("АНАЛОГОВАЯ ЛЕНТА"), Colors::accentOrange, DRUMFIX_STR("насыщает гармониками и уплотняет тело бочки."));
    satInfo->addEntry(DRUMFIX_STR("СУБ-ГАРМОНИКИ"), Colors::neonCyan, DRUMFIX_STR("обогащает низ и добавляет веса ниже 85 Гц."));
    satInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    addChildComponent(*satInfo);

    satTape = std::make_unique<FaderCardComponent>(DRUMFIX_STR("АНАЛОГОВАЯ ЛЕНТА"), DRUMFIX_STR("НАСЫЩЕНИЕ ТЕЛА"), Colors::accentOrange);
    satTape->attachToParameter(processor.getAPVTS(), "tape");
    addChildComponent(*satTape);

    satSub = std::make_unique<FaderCardComponent>(DRUMFIX_STR("СУБ-ГАРМОНИКИ"), DRUMFIX_STR("НИЖНИЙ ВЕС"), Colors::neonCyan);
    satSub->attachToParameter(processor.getAPVTS(), "sub");
    addChildComponent(*satSub);

    // --- COMP TAB ---
    compInfo = std::make_unique<InfoCardComponent>();
    addChildComponent(*compInfo);

    std::vector<CompStyleOption> kickStyles = {
        { DRUMFIX_STR("ЕСТЕСТВЕННЫЙ"), "NATURAL",
          DRUMFIX_STR("Мягкий контроль динамики (Ratio 3:1, медленная атака 45 мс). Сохраняет естественное дыхание и первозданный щелчок колотушки без сплющивания."),
          "Gentle dynamics leveling (Ratio 3:1, slow 45 ms attack). Preserves natural transient snap and dynamic touch without squashing.",
          Colors::neonCyan },
        { DRUMFIX_STR("ХЛЕСТКИЙ"), "PUNCHY",
          DRUMFIX_STR("Быстрый панч в грудь (Ratio 4:1, атака 30 мс, релиз 65 мс). Выделяет начальный фронт удара и собирает тело бочки для плотного рок- и поп-микса."),
          "Fast chest thump (Ratio 4:1, 30 ms attack, 65 ms release). Emphasizes initial beater click and tightens body for rock and modern mixes.",
          Colors::neonCyan },
        { DRUMFIX_STR("ЖИРНЫЙ"), "FAT",
          DRUMFIX_STR("Массивный низ и сустейн (Ratio 4:1, жирный саб-панч). Раскрывает низкочастотный хвост бочки, уплотняет вибрацию сабвуфера и добавляет аналоговый вес."),
          "Heavy low-end sustain (Ratio 4:1, extended sub-punch). Enhances low-end resonance and gives maximum weight and analog presence.",
          Colors::accentAmber },
        { DRUMFIX_STR("ВЗРЫВНОЙ"), "SMASH",
          DRUMFIX_STR("Экстремальный режим 1176 All-Buttons (Ratio 8:1, сверхбыстрый релиз). Раскачивает агрессивную компрессионную накачку и насыщает панч гармониками."),
          "Aggressive 1176 All-Buttons character (Ratio 8:1, 35 ms release). Delivers explosive room-pumping transients and harmonically saturated punch.",
          Colors::accentRed }
    };

    compStyleCard = std::make_unique<CompStyleCardComponent>(
        DRUMFIX_STR("ХАРАКТЕР БОЧКИ"), "KICK CHARACTER", kickStyles, Colors::accentRed);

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

    // --- LIMIT TAB ---
    limitCard = std::make_unique<LimitCardComponent>(true);
    limitCard->setLoadedFile(processor.getCurrentAudioFilePath());
    {
        const bool limByp = processor.isLimiterBypassed();
        int limMode = 2;
        if (!limByp)
        {
            if (auto* p = processor.getAPVTS().getRawParameterValue("limiter_mode"))
                limMode = juce::jlimit(0, 2, (int)std::round(p->load()));
            else
                limMode = (int)processor.getFinalLimiter().getMode();
        }
        limitCard->setSelectedMode(limMode);
    }
    limitCard->onFileSelected = [this](const juce::File& file)
    {
        processor.setCurrentAudioFilePath(file.getFullPathName());
        processor.getFinalLimiter().triggerAudioFileAnalysisAsync(file);

        int currentMode = limitCard ? limitCard->getSelectedMode() : 2;
        if (currentMode == 2)
        {
            currentMode = 0; // Auto-enable SMOOTH when user explicitly loads WAV
            if (limitCard) limitCard->setSelectedMode(0);
        }
        auto m = (currentMode == 1) ? KickFixer::FinalLimiterDSP::Mode::Hard
                                    : KickFixer::FinalLimiterDSP::Mode::Smooth;
        processor.getFinalLimiter().setMode(m);
        processor.getFinalLimiter().setBypassed(false);
        if (auto* p = processor.getAPVTS().getParameter("limiter_bypass"))
            p->setValueNotifyingHost(0.0f);
        if (auto* pm = processor.getAPVTS().getParameter("limiter_mode"))
            pm->setValueNotifyingHost(pm->convertTo0to1((float)currentMode));
    };
    limitCard->onModeChanged = [this](int modeIndex)
    {
        const bool bypass = (modeIndex == 2);
        auto m = (modeIndex == 0) ? KickFixer::FinalLimiterDSP::Mode::Smooth
               : (modeIndex == 1) ? KickFixer::FinalLimiterDSP::Mode::Hard
                                  : KickFixer::FinalLimiterDSP::Mode::Off;
        processor.getFinalLimiter().setMode(m);
        processor.getFinalLimiter().setBypassed(bypass);
        if (auto* p = processor.getAPVTS().getParameter("limiter_bypass"))
            p->setValueNotifyingHost(bypass ? 1.0f : 0.0f);
        if (auto* pm = processor.getAPVTS().getParameter("limiter_mode"))
            pm->setValueNotifyingHost(pm->convertTo0to1((float)modeIndex));
    };
    addChildComponent(*limitCard);

    setTab(1);
}

KickView::~KickView()
{
    visualizer.stopTimer();
    outputCard.stopTimer();
    if (limitCard)
    {
        limitCard->onFileSelected = nullptr;
        limitCard->onModeChanged = nullptr;
    }
}


void KickView::setTab(int tabIndex)
{
    currentTab = tabIndex;
    updateTabVisibility();
    resized();
    repaint();
}

void KickView::updateTabVisibility()
{
    gateInfo->setVisible(currentTab == 0);
    threshFader->setVisible(currentTab == 0);
    gateFader->setVisible(currentTab == 0);

    eqBody->setVisible(currentTab == 1);
    eqMud->setVisible(currentTab == 1);
    eqPlastic->setVisible(currentTab == 1);
    eqAttack->setVisible(currentTab == 1);
    eqClick->setVisible(currentTab == 1);

    satInfo->setVisible(currentTab == 2);
    satTape->setVisible(currentTab == 2);
    satSub->setVisible(currentTab == 2);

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
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("ЭКВАЛИЗАЦИЯ БОЧКИ") : "KICK EQUALIZER");
            visualizer.setMode(VisualizerMode::Equalizer);
            break;
        case 2:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("САТУРАЦИЯ БОЧКИ") : "KICK SATURATION");
            visualizer.setMode(VisualizerMode::Saturation);
            break;
        case 3:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("КОМПРЕССОР") : "KICK COMPRESSOR");
            visualizer.setMode(VisualizerMode::Compressor);
            break;
        case 4:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("УМНЫЙ ЛИМИТЕР БОЧКИ") : "KICK SMART LIMITER");
            visualizer.setMode(VisualizerMode::Limiter);
            break;
    }
}

void KickView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    updateTabVisibility();

    gateInfo->clearEntries();
    satInfo->clearEntries();
    compInfo->clearEntries();

    if (langIndex == 0) // Russian
    {
        gateInfo->addEntry(DRUMFIX_STR("ПОРОГ"), Colors::accentOrange, DRUMFIX_STR("задает уровень срабатывания гейта: отсекает фоновый шум и тихие проникновения между ударами."));
        gateInfo->addEntry(DRUMFIX_STR("ПОДРЕЗКА ХВОСТОВ"), Colors::accentGreen, DRUMFIX_STR("устраняет низкочастотный гул и укорачивает затухание после удара бочки."));
        gateInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));

        satInfo->addEntry(DRUMFIX_STR("АНАЛОГОВАЯ ЛЕНТА"), Colors::accentOrange, DRUMFIX_STR("насыщает гармониками и уплотняет тело бочки."));
        satInfo->addEntry(DRUMFIX_STR("СУБ-ГАРМОНИКИ"), Colors::neonCyan, DRUMFIX_STR("обогащает низ и добавляет веса ниже 85 Гц."));
        satInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));

        compInfo->addEntry("PUNCH", Colors::accentRed, DRUMFIX_STR("задает плотность и щелчок атаки."));
        compInfo->addEntry("ENERGY", Colors::accentAmber, DRUMFIX_STR("регулирует длительность и объем хвоста бочки."));
        compInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));

        threshFader->setTitle(DRUMFIX_STR("ПОРОГ"));
        threshFader->setSubtitle(DRUMFIX_STR("УРОВЕНЬ ОТСЕЧКИ"));
        gateFader->setTitle(DRUMFIX_STR("ПОДРЕЗКА ХВОСТОВ"));
        gateFader->setSubtitle(DRUMFIX_STR("ОЧИСТКА ГУЛА"));

        eqBody->setTitle(DRUMFIX_STR("ТЕЛО (60 Hz)"));
        eqBody->setSubtitle(DRUMFIX_STR("Добавить тела, если не хватает."));

        eqMud->setTitle(DRUMFIX_STR("МУТЬ (250 Hz)"));
        eqMud->setSubtitle(DRUMFIX_STR("Вырезать мутность, если она есть."));

        eqPlastic->setTitle(DRUMFIX_STR("ПЛАСТИК (800 Hz)"));
        eqPlastic->setSubtitle(DRUMFIX_STR("Вырезать \"пластик\", если есть."));

        eqAttack->setTitle(DRUMFIX_STR("АТАКА (3.5 kHz)"));
        eqAttack->setSubtitle(DRUMFIX_STR("Добавить щелчка атаки, если мало."));

        eqClick->setTitle(DRUMFIX_STR("ЩЕЛЧОК (8.0 kHz)"));
        eqClick->setSubtitle(DRUMFIX_STR("Добавить воздуха и разборчивости."));

        satTape->setTitle(DRUMFIX_STR("АНАЛОГОВАЯ ЛЕНТА"));
        satTape->setSubtitle(DRUMFIX_STR("НАСЫЩЕНИЕ ТЕЛА"));
        satSub->setTitle(DRUMFIX_STR("СУБ-ГАРМОНИКИ"));
        satSub->setSubtitle(DRUMFIX_STR("НИЖНИЙ ВЕС"));
    }
    else // English
    {
        gateInfo->addEntry("THRESHOLD", Colors::accentOrange, "sets gate trigger level: mutes background noise and spill between kick hits.");
        gateInfo->addEntry("TAIL CUT", Colors::accentGreen, "removes low-end rumble wash and tightens kick decay after each hit.");
        gateInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");

        satInfo->addEntry("TAPE DRIVE", Colors::accentOrange, "saturates harmonics and thickens kick body.");
        satInfo->addEntry("SUB WEIGHT", Colors::neonCyan, "enhances sub low-end weight below 85 Hz.");
        satInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");

        threshFader->setTitle("THRESHOLD");
        threshFader->setSubtitle("TRIGGER LEVEL");
        gateFader->setTitle("TAIL CUT");
        gateFader->setSubtitle("DE-BLEED");

        eqBody->setTitle("BODY (60 Hz)");
        eqBody->setSubtitle("Add sub low-end body.");

        eqMud->setTitle("MUD (250 Hz)");
        eqMud->setSubtitle("Cut boxy kick mud.");

        eqPlastic->setTitle("PLASTIC (800 Hz)");
        eqPlastic->setSubtitle("Remove plastic knock.");

        eqAttack->setTitle("ATTACK (3.5 kHz)");
        eqAttack->setSubtitle("Boost beater attack punch.");

        eqClick->setTitle("CLICK (8.0 kHz)");
        eqClick->setSubtitle("Enhance top-end snap.");

        satTape->setTitle("TAPE DRIVE");
        satTape->setSubtitle("BODY SATURATION");
        satSub->setTitle("SUB WEIGHT");
        satSub->setSubtitle("SUB-BASS ENERGY");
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
            limitCard->setStep1Texts(DRUMFIX_STR("ШАГ 1: ПРОФИЛИРОВАНИЕ БОЧКИ"),
                                     DRUMFIX_STR("Выберите или перетащите WAV-файл бочки для выравнивания ударов"),
                                     DRUMFIX_STR("ВЫБРАТЬ WAV-ФАЙЛ"));
            limitCard->setStep2Title(DRUMFIX_STR("ШАГ 2: РЕЖИМ ЛИМИТЕРА"));
        }
        else
        {
            limitCard->setStep1Texts("STEP 1: KICK TRACK PROFILING",
                                     "Select or drag & drop kick WAV file for per-hit loudness leveling",
                                     "SELECT WAV FILE");
            limitCard->setStep2Title("STEP 2: LIMITER MODE");
        }
    }

    repaint();
}

void KickView::updateCompInfo(int styleIdx)
{
    if (!compInfo || !compStyleCard) return;
    compInfo->clearEntries();
    const auto& opt = compStyleCard->getOption(styleIdx);
    if (currentLanguage == 0)
    {
        compInfo->addEntry(DRUMFIX_STR("КОМПРЕССИЯ БОЧКИ"), Colors::accentRed, "");
        compInfo->addEntry(opt.nameRu, opt.accentColor, opt.descRu);
        compInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    }
    else
    {
        compInfo->addEntry("KICK COMPRESSION", Colors::accentRed, "");
        compInfo->addEntry(opt.nameEn, opt.accentColor, opt.descEn);
        compInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");
    }
}

void KickView::updateMetering()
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
        visualizer.updateEQBandGain(1, -eqMud->getSlider().getValue());
        visualizer.updateEQBandGain(2, -eqPlastic->getSlider().getValue());
        visualizer.updateEQBandGain(3, eqAttack->getSlider().getValue());
        visualizer.updateEQBandGain(4, eqClick->getSlider().getValue());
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
        float subVal = (float)satSub->getSlider().getValue() * 0.01f;
        float drive = std::max(tapeVal, processor.getTapeDriveMeter());
        float sub = std::max(subVal, processor.getSubEnergyMeter());
        visualizer.pushSaturationSamples(inSamples, outSamples, 512, drive, sub);
    }
    else if (currentTab == 4) // LIMIT
    {
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getLatestFinalLimiterSamples(inSamples, outSamples, 512);
        float gr = processor.getFinalLimiterGR();
        float boost = processor.getFinalLimiterGain();
        if (limitCard)
        {
            limitCard->setLevel(gr);
            const bool limByp = processor.isLimiterBypassed();
            int pMode = limByp ? 2 : (int)processor.getFinalLimiter().getMode();
            if (auto* pm = processor.getAPVTS().getRawParameterValue("limiter_mode"))
                pMode = limByp ? 2 : juce::jlimit(0, 2, (int)std::round(pm->load(std::memory_order_relaxed)));
            if (limitCard->getSelectedMode() != pMode)
                limitCard->setSelectedMode(pMode);
            if (processor.getCurrentAudioFilePath() != limitCard->getLoadedFilePath())
                limitCard->setLoadedFile(processor.getCurrentAudioFilePath());
        }
        visualizer.pushLimiterSamples(inSamples, outSamples, 512, gr, boost);
    }
}

void KickView::loadAudioFile(const juce::File& file)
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

void KickView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg(Colors::bgTop, bounds.getCentreX(), bounds.getY(),
                           Colors::bgBottom, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Subtle corner lines
    const float cx = bounds.getRight();
    const float cy = bounds.getBottom();
    for (int i = 0; i < 6; ++i)
    {
        float offset = (float)(i * 12 + 10);
        g.setColour(juce::Colour(0x0cffffff));
        g.drawLine(cx - offset - 80.0f, cy, cx, cy - offset - 80.0f, 1.0f);
    }
}

void KickView::resized()
{
    const int marginX = 14;
    const int visualizerH = 195;
    const int bannerH = 34;

    visualizer.setBounds(marginX, 6, getWidth() - marginX * 2, visualizerH);
    banner.setBounds(marginX, visualizer.getBottom() + 6, getWidth() - marginX * 2, bannerH);

    int cardsY = banner.getBottom() + 17; // Half the banner thickness (34/2 = 17)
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
        eqMud->setBounds(startX + 1 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqPlastic->setBounds(startX + 2 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqAttack->setBounds(startX + 3 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqClick->setBounds(startX + 4 * (faderW + eqSpacing), cardsY, faderW, cardsH);
    }
    else if (currentTab == 2) // SAT: Info + 2 faders centered relative to graph
    {
        int spacing = 14;
        int infoW = 288;
        int faderW = 150;
        satInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int totalW = 2 * faderW + spacing;
        int startX = visualizerCenterX - totalW / 2;
        satTape->setBounds(startX, cardsY, faderW, cardsH);
        satSub->setBounds(startX + faderW + spacing, cardsY, faderW, cardsH);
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
