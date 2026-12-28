#include "RoomView.h"

namespace DrumFixUI
{

RoomView::RoomView(RoomFix::RoomFixAudioProcessor& proc)
    : processor(proc)
{
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);

    outputCard.attachToParameter(processor.getAPVTS(), "level");
    addAndMakeVisible(outputCard);

    // --- START TAB: Source Selection + Room Size Fader ---
    startInfo = std::make_unique<InfoCardComponent>();
    startInfo->setTopAccentColor(Colors::accentYellow);
    startInfo->addEntry("ROOM SOURCE", Colors::neonCyan,
                        DRUMFIX_STR("Выбор источника рума: реальный микрофон помещения или синтез из посыла шины барабанов."));
    startInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    addChildComponent(*startInfo);

    sourceRealMicBtn = std::make_unique<juce::TextButton>(DRUMFIX_STR("РЕАЛЬНЫЙ ТРЕК МИКРОФОНА"));
    sourceRealMicBtn->setLookAndFeel(&sourceBtnLaf);
    sourceRealMicBtn->setClickingTogglesState(false);
    sourceRealMicBtn->onClick = [this]
    {
        if (auto* param = processor.getAPVTS().getParameter("source"))
            param->setValueNotifyingHost(0.0f);
        updateSourceButtons();
    };
    addChildComponent(*sourceRealMicBtn);

    sourceGenRoomBtn = std::make_unique<juce::TextButton>(DRUMFIX_STR("ГЕНЕРАЦИЯ РУМА ИЗ ШИНЫ"));
    sourceGenRoomBtn->setLookAndFeel(&sourceBtnLaf);
    sourceGenRoomBtn->setClickingTogglesState(false);
    sourceGenRoomBtn->onClick = [this]
    {
        if (auto* param = processor.getAPVTS().getParameter("source"))
            param->setValueNotifyingHost(1.0f);
        updateSourceButtons();
    };
    addChildComponent(*sourceGenRoomBtn);

    roomSizeFader = std::make_unique<FaderCardComponent>(DRUMFIX_STR("РАЗМЕР (ПРОСТРАНСТВО)"),
                                                         DRUMFIX_STR("Задержка отражений рума (мс)."),
                                                         Colors::neonCyan);
    roomSizeFader->attachToParameter(processor.getAPVTS(), "roomSize");
    addChildComponent(*roomSizeFader);

    // --- EQ TAB (4 Interactive Faders) ---
    eqHpf = std::make_unique<FaderCardComponent>(DRUMFIX_STR("LOW CUT (HPF)"),
                                                 DRUMFIX_STR("Срез саб-басового гула (20–180 Гц)."),
                                                 Colors::accentOrange);
    eqHpf->attachToParameter(processor.getAPVTS(), "eqHpf");
    addChildComponent(*eqHpf);

    eqBell1 = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ТЕЛО (100 Hz)"),
                                                   DRUMFIX_STR("Вес бочки в комнате (-6..+6 дБ)."),
                                                   Colors::accentAmber);
    eqBell1->attachToParameter(processor.getAPVTS(), "eqBell1");
    addChildComponent(*eqBell1);

    eqBell3 = std::make_unique<FaderCardComponent>(DRUMFIX_STR("КОРОБКА (700 Hz)"),
                                                   DRUMFIX_STR("Срез коробочного гула (-6..+6 дБ)."),
                                                   Colors::accentCyan);
    eqBell3->attachToParameter(processor.getAPVTS(), "eqBell3");
    addChildComponent(*eqBell3);

    eqLpf = std::make_unique<FaderCardComponent>(DRUMFIX_STR("HIGH CUT (LPF)"),
                                                 DRUMFIX_STR("Спад ядовитого верха (4–18 кГц)."),
                                                 Colors::accentPurple);
    eqLpf->attachToParameter(processor.getAPVTS(), "eqLpf");
    addChildComponent(*eqLpf);

    std::vector<EQBandNode> eqNodes = {
        { 45.0f, 0.0f, Colors::accentOrange, "HPF" },
        { 100.0f, 0.0f, Colors::accentAmber, "100Hz" },
        { 700.0f, 0.0f, Colors::accentCyan, "700Hz" },
        { 10500.0f, 0.0f, Colors::accentPurple, "LPF" }
    };
    visualizer.setEQBands(eqNodes);

    // --- COMP TAB ---
    compInfo = std::make_unique<InfoCardComponent>();
    addChildComponent(*compInfo);

    std::vector<CompStyleOption> roomStyles = {
        { DRUMFIX_STR("ЖИВОЙ ЗАЛ"), "NATURAL",
          DRUMFIX_STR("Естественная акустическая глубина (Ratio 2:1). Бережно выравнивает общую динамику комнаты, сохраняя чистоту и открытый объем помещения."),
          "Natural acoustic ambience (Ratio 2:1). Gently levels room dynamics, maintaining transparent, open space and clean acoustic depth.",
          Colors::neonCyan },
        { DRUMFIX_STR("КЛЕЙ"), "CALM GLUE",
          DRUMFIX_STR("Студийный VCA-клей (Ratio 4:1). Собирает барабанную комнату в плотный монолит с умеренной теплотой и собранным акустическим телом."),
          "Studio VCA room glue (Ratio 4:1). Glues ambient room microphones into a tight, cohesive and warmly controlled acoustic image.",
          Colors::accentAmber },
        { DRUMFIX_STR("ВЗРЫВ 1176"), "HEAVY SMASH",
          DRUMFIX_STR("Легендарный режим All-Buttons (Ratio 16:1). Максимальная компрессионная накачка, взрывной сустейн и агрессивный грязный рок-характер."),
          "Legendary All-Buttons crush (Ratio 16:1). Maximum explosive compression pump, huge sustain tail and aggressive dirty rock grit.",
          Colors::accentRed }
    };

    compStyleCard = std::make_unique<CompStyleCardComponent>(
        DRUMFIX_STR("ХАРАКТЕР КОМНАТЫ"), "ROOM CHARACTER", roomStyles, Colors::accentAmber);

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

    setTab(0);
}

RoomView::~RoomView()
{
    visualizer.stopTimer();
    outputCard.stopTimer();
    if (sourceRealMicBtn) sourceRealMicBtn->setLookAndFeel(nullptr);
    if (sourceGenRoomBtn) sourceGenRoomBtn->setLookAndFeel(nullptr);
}

void RoomView::setTab(int tabIndex)
{
    currentTab = juce::jlimit(0, 2, tabIndex);
    updateTabVisibility();
    resized();
    repaint();
}

void RoomView::updateSourceButtons()
{
    int sMode = 0;
    if (auto* param = processor.getAPVTS().getRawParameterValue("source"))
        sMode = (param->load() > 0.5f) ? 1 : 0;

    if (sourceRealMicBtn)
        sourceRealMicBtn->setToggleState(sMode == 0, juce::dontSendNotification);
    if (sourceGenRoomBtn)
        sourceGenRoomBtn->setToggleState(sMode == 1, juce::dontSendNotification);

    if (currentTab == 0)
    {
        if (sMode == 0)
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("СТАРТ / РЕАЛЬНЫЙ МИКРОФОН ПОМЕЩЕНИЯ") : "START / REAL ROOM MIC TRACK");
        else
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("СТАРТ / СИНТЕЗ РУМА ИЗ ШИНЫ БАРАБАНОВ") : "START / GENERATE ROOM (BUS SEND)");
    }
}

void RoomView::updateTabVisibility()
{
    bool isStart = (currentTab == 0);
    startInfo->setVisible(isStart);
    if (sourceRealMicBtn) sourceRealMicBtn->setVisible(isStart);
    if (sourceGenRoomBtn) sourceGenRoomBtn->setVisible(isStart);
    roomSizeFader->setVisible(isStart);

    bool isEq = (currentTab == 1);
    eqHpf->setVisible(isEq);
    eqBell1->setVisible(isEq);
    eqBell3->setVisible(isEq);
    eqLpf->setVisible(isEq);

    bool isComp = (currentTab == 2);
    compInfo->setVisible(isComp);
    if (compStyleCard)
        compStyleCard->setVisible(isComp);

    switch (currentTab)
    {
        case 0:
            updateSourceButtons();
            visualizer.setMode(VisualizerMode::Waveform);
            break;
        case 1:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("ХИРУРГИЧЕСКИЙ ЭКВАЛАЙЗЕР РУМА") : "ROOM SURGICAL EQUALIZER");
            visualizer.setMode(VisualizerMode::Equalizer);
            break;
        case 2:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("ВЗРЫВНОЙ FET-КОМПРЕССОР РУМА") : "EXPLOSIVE FET ROOM COMPRESSOR");
            visualizer.setMode(VisualizerMode::Compressor);
            break;
    }
}

void RoomView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);

    startInfo->clearEntries();
    compInfo->clearEntries();

    if (langIndex == 0) // Russian
    {
        startInfo->addEntry("ROOM SOURCE", Colors::neonCyan,
                            DRUMFIX_STR("Выбор источника рума: реальный микрофон помещения или синтез из посыла шины барабанов."));
        startInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
        if (sourceRealMicBtn) sourceRealMicBtn->setButtonText(DRUMFIX_STR("РЕАЛЬНЫЙ ТРЕК МИКРОФОНА"));
        if (sourceGenRoomBtn) sourceGenRoomBtn->setButtonText(DRUMFIX_STR("ГЕНЕРАЦИЯ РУМА ИЗ ШИНЫ"));

        roomSizeFader->setTitle(DRUMFIX_STR("РАЗМЕР (ПРОСТРАНСТВО)"));
        roomSizeFader->setSubtitle(DRUMFIX_STR("Задержка отражений рума (мс)."));

        eqHpf->setTitle(DRUMFIX_STR("LOW CUT (HPF)"));
        eqHpf->setSubtitle(DRUMFIX_STR("Срез саб-басового гула (20–180 Гц)."));
        eqBell1->setTitle(DRUMFIX_STR("ТЕЛО (100 Hz)"));
        eqBell1->setSubtitle(DRUMFIX_STR("Вес бочки в комнате (-6..+6 дБ)."));
        eqBell3->setTitle(DRUMFIX_STR("КОРОБКА (700 Hz)"));
        eqBell3->setSubtitle(DRUMFIX_STR("Срез коробочного гула (-6..+6 дБ)."));
        eqLpf->setTitle(DRUMFIX_STR("HIGH CUT (LPF)"));
        eqLpf->setSubtitle(DRUMFIX_STR("Спад ядовитого верха (4–18 кГц)."));
    }
    else // English
    {
        startInfo->addEntry("ROOM SOURCE", Colors::neonCyan,
                           "Select room source mode: live mic track or synthesis from drum bus duplicate.");
        startInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");
        if (sourceRealMicBtn) sourceRealMicBtn->setButtonText("REAL MIC TRACK");
        if (sourceGenRoomBtn) sourceGenRoomBtn->setButtonText("GENERATE ROOM (BUS)");

        roomSizeFader->setTitle("SIZE (SPACE)");
        roomSizeFader->setSubtitle("Room reflections delay (ms).");

        eqHpf->setTitle("LOW CUT (HPF)");
        eqHpf->setSubtitle("Sub-bass rumble cut (20–180 Hz).");
        eqBell1->setTitle("BODY (100 Hz)");
        eqBell1->setSubtitle("Kick room weight (-6..+6 dB).");
        eqBell3->setTitle("BOX DIP (700 Hz)");
        eqBell3->setSubtitle("Boxiness cut (-6..+6 dB).");
        eqLpf->setTitle("HIGH CUT (LPF)");
        eqLpf->setSubtitle("Harsh cymbal roll-off (4–18 kHz).");
    }

    if (compStyleCard)
    {
        compStyleCard->setLanguage(langIndex);
        updateCompInfo(compStyleCard->getSelectedStyle());
    }

    updateTabVisibility();
    repaint();
}

void RoomView::updateCompInfo(int styleIdx)
{
    if (!compInfo || !compStyleCard) return;
    compInfo->clearEntries();
    const auto& opt = compStyleCard->getOption(styleIdx);
    if (currentLanguage == 0)
    {
        compInfo->addEntry(DRUMFIX_STR("ХАРАКТЕР КОМНАТЫ"), Colors::accentAmber, "");
        compInfo->addEntry(opt.nameRu, opt.accentColor, opt.descRu);
        compInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    }
    else
    {
        compInfo->addEntry("ROOM CHARACTER", Colors::accentAmber, "");
        compInfo->addEntry(opt.nameEn, opt.accentColor, opt.descEn);
        compInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");
    }
}

void RoomView::updateMetering()
{
    outputCard.setLevels(processor.getOutputPeakL(), processor.getOutputPeakR());
    visualizer.pushSample(processor.getOutputPeakL());

    if (currentTab == 0) // START: Live waveform oscilloscope
    {
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getLatestSaturationSamples(inSamples, outSamples, 512);
        visualizer.pushSaturationSamples(inSamples, outSamples, 512, 0.0f, 0.0f);
    }
    else if (currentTab == 1) // EQ: Dynamic live filter curve & nodes
    {
        float hpfVal = processor.getAPVTS().getRawParameterValue("eqHpf")->load();
        float b1Val  = processor.getAPVTS().getRawParameterValue("eqBell1")->load();
        float b3Val  = processor.getAPVTS().getRawParameterValue("eqBell3")->load();
        float lpfVal = processor.getAPVTS().getRawParameterValue("eqLpf")->load();
        float lpfHz = 18000.0f - (lpfVal * 0.01f) * 14000.0f;

        visualizer.updateEQBandFreq(0, hpfVal);
        visualizer.updateEQBandGain(1, b1Val);
        visualizer.updateEQBandGain(2, -b3Val);
        visualizer.updateEQBandFreq(3, lpfHz);
    }
    else if (currentTab == 2) // COMP
    {
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getLatestCompressorSamples(inSamples, outSamples, 512);
        float gr = std::abs(processor.getGainReductionDb());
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
}

void RoomView::paint(juce::Graphics& g)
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

void RoomView::resized()
{
    auto area = getLocalBounds();
    const int marginX = 24;
    const int bannerH = 44;
    const int bannerY = 10;

    banner.setBounds(marginX, bannerY, area.getWidth() - 2 * marginX, bannerH);

    const int contentY = bannerY + bannerH + 12;
    const int visualizerH = 175;
    const int leftAreaW = area.getWidth() - 2 * marginX;

    visualizer.setBounds(marginX, contentY, leftAreaW, visualizerH);

    const int cardsY = contentY + visualizerH + 12;
    const int cardsH = area.getHeight() - cardsY - 14;

    const int outputCardW = 92;
    outputCard.setBounds(area.getWidth() - marginX - outputCardW, cardsY, outputCardW, cardsH);

    const int visualizerCenterX = marginX + leftAreaW / 2;

    if (currentTab == 0) // START: Source card + 1 fader centered
    {
        int spacing = 14;
        int infoW = 380;
        int faderW = 150;
        int totalW = infoW + spacing + faderW;
        int startX = visualizerCenterX - totalW / 2;

        startInfo->setBounds(startX, cardsY, infoW, cardsH);

        int btnPadX = 14;
        int btnW = infoW - btnPadX * 2;
        int btnH = 34;
        int btnSpacing = 8;
        int btnStartY = cardsY + 70;

        if (sourceRealMicBtn)
            sourceRealMicBtn->setBounds(startX + btnPadX, btnStartY, btnW, btnH);
        if (sourceGenRoomBtn)
            sourceGenRoomBtn->setBounds(startX + btnPadX, btnStartY + btnH + btnSpacing, btnW, btnH);

        roomSizeFader->setBounds(startX + infoW + spacing, cardsY, faderW, cardsH);
    }
    else if (currentTab == 1) // EQ: 4 faders centered relative to graph
    {
        int faderW = 150;
        int eqSpacing = 10;
        int totalW = 4 * faderW + 3 * eqSpacing;
        int fadersAreaW = outputCard.getX() - marginX - 14;
        int startX = marginX + (fadersAreaW - totalW) / 2;

        eqHpf->setBounds(startX + 0 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqBell1->setBounds(startX + 1 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqBell3->setBounds(startX + 2 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqLpf->setBounds(startX + 3 * (faderW + eqSpacing), cardsY, faderW, cardsH);
    }
    else if (currentTab == 2) // COMP: Info + Style Card
    {
        int spacing = 14;
        int infoW = 300;
        compInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int styleX = compInfo->getRight() + spacing;
        int styleW = outputCard.getX() - 14 - styleX;
        if (compStyleCard)
            compStyleCard->setBounds(styleX, cardsY, styleW, cardsH);
    }
}

} // namespace DrumFixUI
