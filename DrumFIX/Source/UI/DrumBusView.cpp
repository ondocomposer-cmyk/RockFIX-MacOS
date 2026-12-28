#include "DrumBusView.h"

namespace DrumFixUI
{

DrumBusView::DrumBusView(DrumBusFix::DrumBusFixAudioProcessor& proc)
    : processor(proc)
{
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);

    outputCard.attachToParameter(processor.getAPVTS(), "output_gain");
    addAndMakeVisible(outputCard);

    // --- START TAB: Smart Balance & Calibration ---
    balanceComp = std::make_unique<DrumBusBalanceComponent>();
    balanceComp->onInputBalanceClicked = [this]()
    {
        if (onTriggerInputBalance)
            onTriggerInputBalance();
    };
    balanceComp->onTracksBalanceClicked = [this]()
    {
        if (onTriggerTracksBalance)
            onTriggerTracksBalance();
    };
    addChildComponent(*balanceComp);

    // --- EQ TAB ---
    eqSub = std::make_unique<FaderCardComponent>(DRUMFIX_STR("САБ / ВЕС (60 Hz)"), DRUMFIX_STR("Фундамент и глубина микса."), Colors::accentOrange);
    addChildComponent(*eqSub);

    eqMid = std::make_unique<FaderCardComponent>(DRUMFIX_STR("МУТЬ (300 Hz)"), DRUMFIX_STR("Прозрачность и читаемость."), Colors::accentAmber);
    addChildComponent(*eqMid);

    eqAir = std::make_unique<FaderCardComponent>(DRUMFIX_STR("БЛЕСК (12 kHz)"), DRUMFIX_STR("Глянец и сияние всей установки."), Colors::accentPurple);
    addChildComponent(*eqAir);

    std::vector<EQBandNode> eqNodes = {
        { 60.0f, 0.0f, Colors::accentOrange, "60Hz" },
        { 300.0f, 0.0f, Colors::accentAmber, "300Hz" },
        { 12000.0f, 0.0f, Colors::accentPurple, "12kHz" }
    };
    visualizer.setEQBands(eqNodes);

    // --- SAT TAB ---
    satInfo = std::make_unique<InfoCardComponent>();
    satInfo->addEntry("TAPE / CONSOLE", Colors::accentOrange,
                      DRUMFIX_STR("аналоговая сатурация консоли и мастер-ленты, склеивающая барабанный микс."));
    satInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    addChildComponent(*satInfo);

    satDrive = std::make_unique<FaderCardComponent>(DRUMFIX_STR("КОНСОЛЬНЫЙ ДРАЙВ"), "", Colors::neonCyan);
    addChildComponent(*satDrive);

    // --- COMP TAB ---
    compInfo = std::make_unique<InfoCardComponent>();
    compInfo->addEntry("VCA BUS GLUE", Colors::accentRed,
                      DRUMFIX_STR("классическая шинная компрессия в стиле легендарных аналоговых консолей."));
    compInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    addChildComponent(*compInfo);

    compGlue = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ШИННАЯ СКЛЕЙКА"), "", Colors::accentRed, true);
    addChildComponent(*compGlue);

    setTab(0);
}

DrumBusView::~DrumBusView()
{
    visualizer.stopTimer();
    outputCard.stopTimer();
}


void DrumBusView::setTab(int tabIndex)
{
    currentTab = tabIndex;
    updateTabVisibility();
    resized();
    repaint();
}

void DrumBusView::updateTabVisibility()
{
    balanceComp->setVisible(currentTab == 0);

    eqSub->setVisible(currentTab == 1);
    eqMid->setVisible(currentTab == 1);
    eqAir->setVisible(currentTab == 1);

    satInfo->setVisible(currentTab == 2);
    satDrive->setVisible(currentTab == 2);

    compInfo->setVisible(currentTab == 3);
    compGlue->setVisible(currentTab == 3);

    switch (currentTab)
    {
        case 0:
            banner.setTitle(DRUMFIX_STR("КАЛИБРОВКА И БАЛАНСИРОВКА ШИНЫ УДАРНЫХ"));
            visualizer.setMode(VisualizerMode::Waveform);
            break;
        case 1:
            banner.setTitle(DRUMFIX_STR("ЭКВАЛИЗАЦИЯ ШИНЫ УДАРНЫХ"));
            visualizer.setMode(VisualizerMode::Equalizer);
            break;
        case 2:
            banner.setTitle(DRUMFIX_STR("САТУРАЦИЯ ШИНЫ УДАРНЫХ"));
            visualizer.setMode(VisualizerMode::Saturation);
            break;
        case 3:
            banner.setTitle(DRUMFIX_STR("КОМПРЕССОР ШИНЫ УДАРНЫХ"));
            visualizer.setMode(VisualizerMode::Compressor);
            break;
        case 4:
            banner.setTitle(DRUMFIX_STR("МАСТЕР-ЛИМИТЕР ШИНЫ"));
            visualizer.setMode(VisualizerMode::Limiter);
            break;
    }
}

void DrumBusView::setLanguage(int langIndex)
{
    if (balanceComp)
        balanceComp->setLanguage(langIndex);

    banner.setTitle(langIndex == 0 ? DRUMFIX_STR("КАЛИБРОВКА И БАЛАНСИРОВКА БАРАБАНОВ") : "DRUM BUS BALANCE & CALIBRATION");

    satInfo->clearEntries();
    compInfo->clearEntries();

    if (langIndex == 0) // Russian
    {
        satInfo->addEntry("TAPE / CONSOLE", Colors::accentOrange,
                          DRUMFIX_STR("аналоговая сатурация консоли и мастер-ленты, склеивающая барабанный микс."));
        satInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
        satDrive->setTitle(DRUMFIX_STR("КОНСОЛЬНЫЙ ДРАЙВ"));

        compInfo->addEntry("VCA BUS GLUE", Colors::accentRed,
                          DRUMFIX_STR("классическая шинная компрессия в стиле легендарных аналоговых консолей."));
        compInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
        compGlue->setTitle(DRUMFIX_STR("ШИННАЯ СКЛЕЙКА"));
    }
    else // English
    {
        satInfo->addEntry("TAPE / CONSOLE", Colors::accentOrange,
                          "analog console and master tape saturation gluing drum bus.");
        satInfo->setFooterText("Listen with the full mix when dialing in the desired bus tone.");
        satDrive->setTitle("CONSOLE DRIVE");

        compInfo->addEntry("VCA BUS GLUE", Colors::accentRed,
                          "classic VCA bus compression in the style of legendary British consoles.");
        compInfo->setFooterText("Listen with the full mix when dialing in the desired bus tone.");
        compGlue->setTitle("BUS GLUE");
    }
    repaint();
}

void DrumBusView::updateMetering()
{
    outputCard.setLevels(processor.getOutPeakL(), processor.getOutPeakR());
    visualizer.pushSample(processor.getInPeakL());

    if (balanceComp && currentTab == 0)
    {
        balanceComp->updateTimerTick();
    }

    if (currentTab == 2) // SAT
    {
        std::array<float, 512> busWave {};
        processor.copyVisualizerWaveform(busWave);
        float driveVal = (float)satDrive->getSlider().getValue() * 0.01f;
        float drive = std::max(driveVal, processor.getClipActivity());

        float inSamples[512];
        float outSamples[512];
        for (int i = 0; i < 512; ++i)
        {
            float s = busWave[(size_t)i];
            inSamples[i] = s;
            outSamples[i] = std::tanh(s * (1.0f + drive * 2.5f)) * (1.0f + drive * 0.5f);
        }
        visualizer.pushSaturationSamples(inSamples, outSamples, 512, drive, 0.0f);
    }
    else if (currentTab == 3) // COMP
    {
        std::array<float, 512> busWave {};
        processor.copyVisualizerWaveform(busWave);
        float gr = processor.getGainReductionDb();
        compGlue->setGainReduction(gr);

        float inSamples[512] {};
        float outSamples[512] {};
        float grLin = juce::Decibels::decibelsToGain(-gr);
        for (int i = 0; i < 512; ++i)
        {
            float s = busWave[(size_t)i];
            inSamples[i] = s;
            outSamples[i] = s * grLin;
        }
        visualizer.pushCompressorSamples(inSamples, outSamples, 512, gr);
    }
}

void DrumBusView::paint(juce::Graphics& g)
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

void DrumBusView::resized()
{
    const int marginX = 14;
    const int visualizerH = 195;
    const int bannerH = 34;

    visualizer.setBounds(marginX, 8, getWidth() - marginX * 2, visualizerH);
    banner.setBounds(marginX, visualizer.getBottom() + 8, getWidth() - marginX * 2, bannerH);

    int cardsY = banner.getBottom() + 17; // Half banner thickness (34/2 = 17)
    int cardsH = getHeight() - cardsY - 10;
    int outputW = 150;
    outputCard.setBounds(getWidth() - marginX - outputW, cardsY, outputW, cardsH);

    int leftAreaW = outputCard.getX() - marginX - 12;
    int visualizerCenterX = visualizer.getX() + visualizer.getWidth() / 2;

    if (currentTab == 0) // START: 2 Balance Info Cards centered relative to visualizer graph
    {
        int cardW = 320;
        int spacing = 16;
        int totalW = 2 * cardW + spacing;
        int startX = visualizerCenterX - totalW / 2;
        balanceComp->setBounds(startX, cardsY, totalW, cardsH);
    }
    else if (currentTab == 1) // EQ: 3 faders centered relative to graph
    {
        int faderW = 150;
        int spacing = 14;
        int totalW = 3 * faderW + 2 * spacing;
        int startX = visualizerCenterX - totalW / 2;
        eqSub->setBounds(startX + 0 * (faderW + spacing), cardsY, faderW, cardsH);
        eqMid->setBounds(startX + 1 * (faderW + spacing), cardsY, faderW, cardsH);
        eqAir->setBounds(startX + 2 * (faderW + spacing), cardsY, faderW, cardsH);
    }
    else if (currentTab == 2) // SAT: Info + 1 fader centered relative to graph
    {
        int spacing = 14;
        int infoW = 288;
        int faderW = 150;
        satInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int satX = visualizerCenterX - faderW / 2;
        satDrive->setBounds(satX, cardsY, faderW, cardsH);
    }
    else if (currentTab == 3) // COMP: Info + 1 fader centered relative to graph
    {
        int spacing = 14;
        int infoW = 288;
        int faderW = 150;
        compInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int compX = visualizerCenterX - faderW / 2;
        compGlue->setBounds(compX, cardsY, faderW, cardsH);
    }
}

} // namespace DrumFixUI
