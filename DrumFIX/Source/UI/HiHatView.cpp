#include "HiHatView.h"

namespace DrumFixUI
{

HiHatView::HiHatView(HatFix::HatFixAudioProcessor& proc)
    : processor(proc)
{
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);

    outputCard.attachToParameter(processor.getAPVTS(), "output_gain");
    addAndMakeVisible(outputCard);

    // --- EQ TAB (6 Faders + Bleed Info card with Cut Kick & Cut Snare) ---
    // LOW CUT is automatically fixed at 50 Hz and not shown in UI per user request
    if (auto* p = processor.getAPVTS().getParameter("low_cut_freq"))
        p->setValueNotifyingHost(p->convertTo0to1(50.0f));

    eqLowCut = std::make_unique<FaderCardComponent>("LOW CUT", "", Colors::accentOrange);
    eqLowCut->attachToParameter(processor.getAPVTS(), "low_cut_freq");
    eqLowCut->setVisible(false);

    eqBody = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ТЕЛО (900 Hz)"),
                                                  DRUMFIX_STR("Срезает мутный коробочный призвук."),
                                                  Colors::accentGreen);
    eqBody->attachToParameter(processor.getAPVTS(), "eq_body");
    eqBody->getSlider().onValueChange = [this]()
    {
        float val = (float)eqBody->getSlider().getValue();
        visualizer.updateEQBandGain(1, -std::clamp(val * 0.01f, 0.0f, 1.0f) * 6.0f);
    };
    addChildComponent(*eqBody);

    eqRing = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ЗВОН (4.0 kHz)"),
                                                  DRUMFIX_STR("Срезает едкий металлический звон."),
                                                  Colors::accentRed);
    eqRing->attachToParameter(processor.getAPVTS(), "eq_ring");
    eqRing->getSlider().onValueChange = [this]()
    {
        float val = (float)eqRing->getSlider().getValue();
        visualizer.updateEQBandGain(2, -std::clamp(val * 0.01f, 0.0f, 1.0f) * 6.0f);
    };
    addChildComponent(*eqRing);

    eqStickSoft = std::make_unique<FaderCardComponent>(DRUMFIX_STR("СМЯГЧИТЬ АТАКУ"),
                                                       DRUMFIX_STR("Смягчает жесткий щелчок палочки."),
                                                       Colors::accentAmber);
    eqStickSoft->attachToParameter(processor.getAPVTS(), "stick_soft");
    addChildComponent(*eqStickSoft);

    eqRingTamer = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ПОДАВИТЬ 5.5 kHz"),
                                                       DRUMFIX_STR("Динамически гасит ядовитый звон."),
                                                       Colors::accentYellow);
    eqRingTamer->attachToParameter(processor.getAPVTS(), "ring_tamer");
    addChildComponent(*eqRingTamer);

    eqOpenDyn = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ОТКР. ХЭТ (6.0 kHz)"),
                                                     DRUMFIX_STR("Срезает резкость при открытии хэта."),
                                                     Colors::neonCyan);
    eqOpenDyn->attachToParameter(processor.getAPVTS(), "eq_open_dyn");
    eqOpenDyn->getSlider().onValueChange = [this]()
    {
        float val = (float)eqOpenDyn->getSlider().getValue();
        visualizer.updateEQBandGain(3, -std::clamp(val * 0.01f, 0.0f, 1.0f) * 4.0f);
    };
    addChildComponent(*eqOpenDyn);

    eqAir = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ВОЗДУХ (12.0 kHz)"),
                                                 DRUMFIX_STR("Добавляет шелковистый блеск и воздух."),
                                                 Colors::accentPurple);
    eqAir->attachToParameter(processor.getAPVTS(), "bright_gain");
    eqAir->getSlider().onValueChange = [this]()
    {
        float val = (float)eqAir->getSlider().getValue();
        visualizer.updateEQBandGain(4, std::clamp(val * 0.01f, 0.0f, 1.0f) * 6.0f);
    };
    addChildComponent(*eqAir);

    // Info card to the right of faders matching Toms START button card design
    eqBleedInfo = std::make_unique<InfoCardComponent>();
    eqBleedInfo->setTopAccentColor(Colors::accentYellow);
    eqBleedInfo->addEntry("BLEED CUT", Colors::neonCyan,
                          DRUMFIX_STR("УДАЛЕНИЕ ПРОТЕЧЕК ИЗ МИКРОФОНА ХЭТА."));
    eqBleedInfo->setFooterText(DRUMFIX_STR("ХИРУРГИЧЕСКИЙ СРЕЗ КИКА (<350Hz) И ВЫРЕЗ СНЕЙРА (220Hz)."));
    addChildComponent(*eqBleedInfo);

    cutKickButton = std::make_unique<juce::TextButton>(DRUMFIX_STR("СРЕЗ КИК (< 350 Hz)"));
    cutKickButton->setLookAndFeel(&eqBtnLaf);
    cutKickButton->setClickingTogglesState(true);
    if (auto* p = processor.getAPVTS().getRawParameterValue("cut_kick"))
        cutKickButton->setToggleState(p->load() > 0.5f, juce::dontSendNotification);
    cutKickButton->onClick = [this]()
    {
        if (auto* param = processor.getAPVTS().getParameter("cut_kick"))
            param->setValueNotifyingHost(cutKickButton->getToggleState() ? 1.0f : 0.0f);
        updateMetering();
    };
    addChildComponent(*cutKickButton);

    cutSnareButton = std::make_unique<juce::TextButton>(DRUMFIX_STR("СРЕЗ СНЕЙР (220 Hz Notch)"));
    cutSnareButton->setLookAndFeel(&eqBtnLaf);
    cutSnareButton->setClickingTogglesState(true);
    if (auto* p = processor.getAPVTS().getRawParameterValue("cut_snare"))
        cutSnareButton->setToggleState(p->load() > 0.5f, juce::dontSendNotification);
    cutSnareButton->onClick = [this]()
    {
        if (auto* param = processor.getAPVTS().getParameter("cut_snare"))
            param->setValueNotifyingHost(cutSnareButton->getToggleState() ? 1.0f : 0.0f);
        updateMetering();
    };
    addChildComponent(*cutSnareButton);

    std::vector<EQBandNode> eqNodes = {
        { 50.0f,    0.0f, juce::Colours::transparentBlack, "HPF" },
        { 900.0f,   0.0f, Colors::accentGreen,  "900Hz" },
        { 4000.0f,  0.0f, Colors::accentRed,    "4kHz" },
        { 6000.0f,  0.0f, Colors::neonCyan,     "6kHz" },
        { 12000.0f, 0.0f, Colors::accentPurple, "12kHz" }
    };
    visualizer.setEQBands(eqNodes);

    visualizer.onEQNodeDragged = [this](int band, float gainDb)
    {
        switch (band)
        {
            case 1: // Body (-6 to 0 dB -> 100% to 0%)
                eqBody->getSlider().setValue(std::clamp(-gainDb / 6.0f, 0.0f, 1.0f) * 100.0f);
                break;
            case 2: // Ring (-6 to 0 dB -> 100% to 0%)
                eqRing->getSlider().setValue(std::clamp(-gainDb / 6.0f, 0.0f, 1.0f) * 100.0f);
                break;
            case 3: // Open Dyn (-4 to 0 dB -> 100% to 0%)
                eqOpenDyn->getSlider().setValue(std::clamp(-gainDb / 4.0f, 0.0f, 1.0f) * 100.0f);
                break;
            case 4: // Air (0 to +6 dB -> 0% to 100%)
                eqAir->getSlider().setValue(std::clamp(gainDb / 6.0f, 0.0f, 1.0f) * 100.0f);
                break;
        }
    };

    // --- COMP TAB ---
    compInfo = std::make_unique<InfoCardComponent>();
    addChildComponent(*compInfo);

    std::vector<CompStyleOption> hatStyles = {
        { DRUMFIX_STR("МЯГКИЙ"), "SMOOTH",
          DRUMFIX_STR("Деликатное сглаживание пиков (Ratio 2:1). Убирает колкость и резкость тарелки, сохраняя естественное шелковое звучание."),
          "Silky peak smoothing (Ratio 2:1). Tames harsh transient spikes while maintaining open, transparent and airy cymbal tone.",
          Colors::neonCyan },
        { DRUMFIX_STR("ЧЕТКИЙ"), "CRISP",
          DRUMFIX_STR("Акцентированный ритмический грув (Ratio 4:1). Подчеркивает четкость ударов кончиком палочки и артикуляцию 16-х долей."),
          "Defined groove articulation (Ratio 4:1). Emphasizes stick bead definition and clarifies continuous sixteenth-note patterns.",
          Colors::accentAmber },
        { DRUMFIX_STR("ПЛОТНЫЙ"), "LOCKED",
          DRUMFIX_STR("Железная фиксация динамики (Ratio 6:1). Монолитный уровень железа для тяжелых стилей и плотного электронного микса."),
          "Solid level lock (Ratio 6:1). Locks hi-hat dynamics firmly in place for high-energy rock and modern metal mixes.",
          Colors::accentRed }
    };

    compStyleCard = std::make_unique<CompStyleCardComponent>(
        DRUMFIX_STR("ХАРАКТЕР ХЭТА"), "HI-HAT CHARACTER", hatStyles, Colors::accentAmber);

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
        bool limByp = true;
        if (auto* pb = processor.getAPVTS().getRawParameterValue("limiter_bypass"))
            limByp = (pb->load(std::memory_order_relaxed) > 0.5f);
        int limMode = 2;
        if (!limByp)
        {
            if (auto* pm = processor.getAPVTS().getRawParameterValue("limiter_mode"))
                limMode = juce::jlimit(0, 2, (int)std::round(pm->load(std::memory_order_relaxed)));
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
            currentMode = 0;
            if (limitCard) limitCard->setSelectedMode(0);
        }
        auto m = (currentMode == 1) ? HatFix::FinalLimiterDSP::Mode::Hard
                                    : HatFix::FinalLimiterDSP::Mode::Smooth;
        processor.getFinalLimiter().setMode(m);
        processor.getFinalLimiter().setBypassed(false);
        if (auto* p = processor.getAPVTS().getParameter("limiter_bypass"))
            p->setValueNotifyingHost(0.0f);
        if (auto* pm = processor.getAPVTS().getParameter("limiter_mode"))
            pm->setValueNotifyingHost((float)currentMode / 2.0f);
    };
    limitCard->onModeChanged = [this](int modeIndex)
    {
        const bool bypass = (modeIndex == 2);
        auto m = (modeIndex == 0) ? HatFix::FinalLimiterDSP::Mode::Smooth
               : (modeIndex == 1) ? HatFix::FinalLimiterDSP::Mode::Hard
                                  : HatFix::FinalLimiterDSP::Mode::Off;
        processor.getFinalLimiter().setMode(m);
        processor.getFinalLimiter().setBypassed(bypass);
        if (auto* p = processor.getAPVTS().getParameter("limiter_bypass"))
            p->setValueNotifyingHost(bypass ? 1.0f : 0.0f);
        if (auto* pm = processor.getAPVTS().getParameter("limiter_mode"))
            pm->setValueNotifyingHost((float)modeIndex / 2.0f);
    };
    addChildComponent(*limitCard);

    setTab(0);
}

HiHatView::~HiHatView()
{
    visualizer.stopTimer();
    outputCard.stopTimer();
    if (limitCard)
    {
        limitCard->onFileSelected = nullptr;
        limitCard->onModeChanged = nullptr;
    }
    if (cutKickButton)
        cutKickButton->setLookAndFeel(nullptr);
    if (cutSnareButton)
        cutSnareButton->setLookAndFeel(nullptr);
}

void HiHatView::setTab(int tabIndex)
{
    currentTab = tabIndex;
    updateTabVisibility();
    resized();
    repaint();
}

void HiHatView::updateTabVisibility()
{
    bool isEq = (currentTab == 0);
    if (eqLowCut) eqLowCut->setVisible(false);
    eqBody->setVisible(isEq);
    eqRing->setVisible(isEq);
    eqStickSoft->setVisible(isEq);
    eqRingTamer->setVisible(isEq);
    eqOpenDyn->setVisible(isEq);
    eqAir->setVisible(isEq);
    eqBleedInfo->setVisible(isEq);
    if (cutKickButton) cutKickButton->setVisible(isEq);
    if (cutSnareButton) cutSnareButton->setVisible(isEq);

    compInfo->setVisible(currentTab == 1);
    if (compStyleCard) compStyleCard->setVisible(currentTab == 1);

    if (limitCard)
        limitCard->setVisible(currentTab == 2);

    switch (currentTab)
    {
        case 0:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("ЭКВАЛИЗАЦИЯ ХЭТА") : "HI-HAT EQUALIZER");
            visualizer.setMode(VisualizerMode::Equalizer);
            break;
        case 1:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("КОМПРЕССОР ХЭТА") : "HI-HAT COMPRESSOR");
            visualizer.setMode(VisualizerMode::Compressor);
            break;
        case 2:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("УМНЫЙ ЛИМИТЕР ХЭТА") : "HI-HAT SMART LIMITER");
            visualizer.setMode(VisualizerMode::Limiter);
            break;
    }
}

void HiHatView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    compInfo->clearEntries();
    eqBleedInfo->clearEntries();

    if (langIndex == 0) // Russian
    {
        eqBleedInfo->addEntry("BLEED CUT", Colors::neonCyan,
                              DRUMFIX_STR("УДАЛЕНИЕ ПРОТЕЧЕК ИЗ МИКРОФОНА ХЭТА."));
        eqBleedInfo->setFooterText(DRUMFIX_STR("ХИРУРГИЧЕСКИЙ СРЕЗ КИКА (<350Hz) И ВЫРЕЗ СНЕЙРА (220Hz)."));
        if (cutKickButton) cutKickButton->setButtonText(DRUMFIX_STR("СРЕЗ КИК (< 350 Hz)"));
        if (cutSnareButton) cutSnareButton->setButtonText(DRUMFIX_STR("СРЕЗ СНЕЙР (220 Hz Notch)"));

        eqBody->setTitle(DRUMFIX_STR("ТЕЛО (900 Hz)"));
        eqBody->setSubtitle(DRUMFIX_STR("Срезает мутный коробочный призвук."));
        eqRing->setTitle(DRUMFIX_STR("ЗВОН (4.0 kHz)"));
        eqRing->setSubtitle(DRUMFIX_STR("Срезает едкий металлический звон."));
        eqStickSoft->setTitle(DRUMFIX_STR("СМЯГЧИТЬ АТАКУ"));
        eqStickSoft->setSubtitle(DRUMFIX_STR("Смягчает жесткий щелчок палочки."));
        eqRingTamer->setTitle(DRUMFIX_STR("ПОДАВИТЬ 5.5 kHz"));
        eqRingTamer->setSubtitle(DRUMFIX_STR("Динамически гасит ядовитый звон."));
        eqOpenDyn->setTitle(DRUMFIX_STR("ОТКР. ХЭТ (6.0 kHz)"));
        eqOpenDyn->setSubtitle(DRUMFIX_STR("Срезает резкость при открытии хэта."));
        eqAir->setTitle(DRUMFIX_STR("ВОЗДУХ (12.0 kHz)"));
        eqAir->setSubtitle(DRUMFIX_STR("Добавляет шелковистый блеск и воздух."));
    }
    else // English
    {
        eqBleedInfo->addEntry("BLEED CUT", Colors::neonCyan,
                              "REMOVE SPILL FROM HI-HAT MIC.");
        eqBleedInfo->setFooterText("SURGICAL HPF (<350Hz) AND 220Hz SNARE NOTCH.");
        if (cutKickButton) cutKickButton->setButtonText("CUT KICK (< 350 Hz)");
        if (cutSnareButton) cutSnareButton->setButtonText("CUT SNARE (220 Hz Notch)");

        eqBody->setTitle("BODY (900 Hz)");
        eqBody->setSubtitle("Cuts boxy resonance and mud.");
        eqRing->setTitle("RING (4.0 kHz)");
        eqRing->setSubtitle("Cuts piercing metallic screech.");
        eqStickSoft->setTitle("STICK SOFT");
        eqStickSoft->setSubtitle("Softens harsh stick transient clicks.");
        eqRingTamer->setTitle("RING TAMER");
        eqRingTamer->setSubtitle("Dynamically tames 5.5 kHz ringing.");
        eqOpenDyn->setTitle("OPEN HAT (6.0 kHz)");
        eqOpenDyn->setSubtitle("Smooths out loud open hat crashes.");
        eqAir->setTitle("AIR (12.0 kHz)");
        eqAir->setSubtitle("Adds silky sheen and top-end air.");
    }

    updateTabVisibility();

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
            limitCard->setStep1Texts(DRUMFIX_STR("ШАГ 1: ПРОФИЛИРОВАНИЕ ХЭТА"),
                                     DRUMFIX_STR("Выберите или перетащите WAV-файл хай-хэта для выравнивания ударов"),
                                     DRUMFIX_STR("ВЫБРАТЬ WAV-ФАЙЛ"));
            limitCard->setStep2Title(DRUMFIX_STR("ШАГ 2: РЕЖИМ ЛИМИТЕРА"));
        }
        else
        {
            limitCard->setStep1Texts("STEP 1: HI-HAT TRACK PROFILING",
                                     "Select or drag & drop hi-hat WAV file for per-hit leveling",
                                     "SELECT WAV FILE");
            limitCard->setStep2Title("STEP 2: LIMITER MODE");
        }
    }

    repaint();
}

void HiHatView::updateCompInfo(int styleIdx)
{
    if (!compInfo || !compStyleCard) return;
    compInfo->clearEntries();
    const auto& opt = compStyleCard->getOption(styleIdx);
    if (currentLanguage == 0)
    {
        compInfo->addEntry(DRUMFIX_STR("КОНТРОЛЬ ХЭТА"), Colors::neonCyan, "");
        compInfo->addEntry(opt.nameRu, opt.accentColor, opt.descRu);
        compInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    }
    else
    {
        compInfo->addEntry("HI-HAT CONTROL", Colors::neonCyan, "");
        compInfo->addEntry(opt.nameEn, opt.accentColor, opt.descEn);
        compInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");
    }
}

void HiHatView::updateMetering()
{
    outputCard.setLevels(processor.getOutputPeakL(), processor.getOutputPeakR());
    visualizer.pushSample(processor.getOutputPeakL());

    if (currentTab == 0) // EQ Tab: Real-time dynamic response
    {
        float lowCutHz = processor.getAPVTS().getRawParameterValue("low_cut_freq")->load();
        float bodyVal  = processor.getAPVTS().getRawParameterValue("eq_body")->load();
        float ringVal  = processor.getAPVTS().getRawParameterValue("eq_ring")->load();
        float dynVal   = processor.getAPVTS().getRawParameterValue("eq_open_dyn")->load();
        float airVal   = processor.getAPVTS().getRawParameterValue("bright_gain")->load();
        bool cutKick   = processor.getAPVTS().getRawParameterValue("cut_kick")->load() > 0.5f;
        bool cutSnare  = processor.getAPVTS().getRawParameterValue("cut_snare")->load() > 0.5f;

        visualizer.setSnareNotchActive(cutSnare);

        float effectiveLowCut = cutKick ? std::max(350.0f, lowCutHz) : lowCutHz;
        float bodyDb = -std::clamp(bodyVal * 0.01f, 0.0f, 1.0f) * 6.0f;
        float ringDb = -std::clamp(ringVal * 0.01f, 0.0f, 1.0f) * 6.0f;
        float dynDb  = -std::clamp(dynVal  * 0.01f, 0.0f, 1.0f) * 4.0f;
        float airDb  =  std::clamp(airVal  * 0.01f, 0.0f, 1.0f) * 6.0f;

        visualizer.updateEQBandFreq(0, effectiveLowCut);
        visualizer.updateEQBandGain(1, bodyDb);
        visualizer.updateEQBandGain(2, ringDb);
        visualizer.updateEQBandGain(3, dynDb);
        visualizer.updateEQBandGain(4, airDb);
    }
    else if (currentTab == 1)
    {
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getCompVisualizerBuffer().getSamples(inSamples, outSamples, 512);
        float gr = processor.getCompressor().getGainReductionDb();
        if (compStyleCard)
        {
            compStyleCard->setGainReduction(gr);
            if (auto* p = processor.getAPVTS().getRawParameterValue("comp_style"))
            {
                int curP = (int)std::round(p->load());
                if (curP != compStyleCard->getSelectedStyle())
                {
                    compStyleCard->setSelectedStyle(curP, false);
                    updateCompInfo(curP);
                }
            }
        }
        visualizer.pushCompressorSamples(inSamples, outSamples, 512, gr);
    }
    else if (currentTab == 2) // LIMIT
    {
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getLimiterVisualizerBuffer().getSamples(inSamples, outSamples, 512);
        float gr = processor.getFinalLimiter().getGainReductionDb();
        if (limitCard)
        {
            limitCard->setLevel(gr);
            bool limByp = true;
            if (auto* pb = processor.getAPVTS().getRawParameterValue("limiter_bypass"))
                limByp = (pb->load(std::memory_order_relaxed) > 0.5f);
            int pMode = limByp ? 2 : (int)processor.getFinalLimiter().getMode();
            if (auto* pm = processor.getAPVTS().getRawParameterValue("limiter_mode"))
                pMode = limByp ? 2 : juce::jlimit(0, 2, (int)std::round(pm->load(std::memory_order_relaxed)));
            if (limitCard->getSelectedMode() != pMode)
                limitCard->setSelectedMode(pMode);
            if (processor.getCurrentAudioFilePath() != limitCard->getLoadedFilePath())
                limitCard->setLoadedFile(processor.getCurrentAudioFilePath());
        }
        visualizer.pushLimiterSamples(inSamples, outSamples, 512, gr, 0.0f);
    }
}

void HiHatView::loadAudioFile(const juce::File& file)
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

void HiHatView::paint(juce::Graphics& g)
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

void HiHatView::resized()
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

    if (currentTab == 0) // EQ: 6 faders + Bleed Info card with Cut Kick / Cut Snare buttons
    {
        int spacing = 8;
        int infoW = 166;
        int totalFadersW = leftAreaW - infoW - spacing;
        int numFaders = 6;
        int faderW = (totalFadersW - (numFaders - 1) * spacing) / numFaders;

        int curX = marginX;
        eqBody->setBounds(curX, cardsY, faderW, cardsH);
        curX += faderW + spacing;
        eqRing->setBounds(curX, cardsY, faderW, cardsH);
        curX += faderW + spacing;
        eqStickSoft->setBounds(curX, cardsY, faderW, cardsH);
        curX += faderW + spacing;
        eqRingTamer->setBounds(curX, cardsY, faderW, cardsH);
        curX += faderW + spacing;
        eqOpenDyn->setBounds(curX, cardsY, faderW, cardsH);
        curX += faderW + spacing;
        eqAir->setBounds(curX, cardsY, faderW, cardsH);
        curX += faderW + spacing;

        eqBleedInfo->setBounds(curX, cardsY, infoW, cardsH);

        int btnPadX = 12;
        int btnW = infoW - btnPadX * 2;
        int btnH = 38;
        int btnSpacing = 14;
        int btnStartY = cardsY + 128;

        if (cutKickButton)
            cutKickButton->setBounds(curX + btnPadX, btnStartY, btnW, btnH);
        if (cutSnareButton)
            cutSnareButton->setBounds(curX + btnPadX, btnStartY + btnH + btnSpacing, btnW, btnH);
    }
    else if (currentTab == 1) // COMP: Info + Style Card
    {
        int spacing = 14;
        int infoW = 300;
        compInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int styleX = compInfo->getRight() + spacing;
        int styleW = outputCard.getX() - 14 - styleX;
        if (compStyleCard)
            compStyleCard->setBounds(styleX, cardsY, styleW, cardsH);
    }
    else if (currentTab == 2 && limitCard) // LIMIT
    {
        limitCard->setBounds(marginX, cardsY, outputCard.getX() - marginX - 14, cardsH);
    }
}

} // namespace DrumFixUI
