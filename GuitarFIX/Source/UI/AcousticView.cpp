#include "AcousticView.h"
#include "../PluginProcessor.h"
#include "../Common/Localization.h"
#include "../Common/InterPluginAcousticHub.h"

namespace GuitarFixUI
{

AcousticView::AcousticView(GuitarFixAudioProcessor& proc)
    : processor(proc)
{
    visualizer.setSidechainSource(SidechainSource::Snare);
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);

    // Universal Master Output Card (130px) pinned to the right
    outputCard.attachToParameter(processor.getAPVTS(), "output_gain");
    addAndMakeVisible(outputCard);

    const bool isEn = AsanovSound::Localization::isEnglish();

    // -------------------------------------------------------------------------
    // TAB 0: START (AcousticTrackModeCard + AcousticToneRigCard + DelayCard)
    // -------------------------------------------------------------------------
    trackModeCard = std::make_unique<AcousticTrackModeCard>();
    trackModeCard->onTrackModeChanged = [this](int modeIndex) {
        if (auto* param = processor.getAPVTS().getParameter("ac_gtr_track_mode"))
            param->setValueNotifyingHost(param->convertTo0to1((float)modeIndex));
    };
    addChildComponent(*trackModeCard);

    if (auto* param = processor.getAPVTS().getRawParameterValue("ac_gtr_track_mode"))
        trackModeCard->setTrackMode((int)param->load(), false);

    toneRigCard = std::make_unique<AcousticToneRigCard>();
    toneRigCard->onPresetChanged = [this](int presetIndex) {
        if (auto* param = processor.getAPVTS().getParameter("ac_gtr_preset_idx"))
            param->setValueNotifyingHost(param->convertTo0to1((float)presetIndex));
    };
    toneRigCard->onAmpSimToggled = [this](bool enabled) {
        processor.setAmpSimOn(GuitarFixAudioProcessor::GuitarMode::AcGtr, enabled);
    };
    toneRigCard->setAmpSimEnabled(processor.isAmpSimOn(GuitarFixAudioProcessor::GuitarMode::AcGtr));
    addChildComponent(*toneRigCard);

    if (auto* param = processor.getAPVTS().getRawParameterValue("ac_gtr_preset_idx"))
        toneRigCard->setPreset((int)param->load(), false);

    // Ping-Pong Delay Macro Card (1/8 L / 1/4 R Space)
    delayCard = std::make_unique<AcousticDelayCardComponent>(Colors::neonCyan);
    delayCard->attachToParameters(processor.getAPVTS(), "ac_gtr_delay_enable", "ac_gtr_delay_mix");
    addChildComponent(*delayCard);

    // -------------------------------------------------------------------------
    // TAB 1: SIDECHAIN (Snare Ducker 3.8 kHz Dynamic Pocket)
    // -------------------------------------------------------------------------
    scInfo = std::make_unique<InfoCardComponent>();
    addChildComponent(*scInfo);

    scDuck = std::make_unique<FaderCardComponent>(
        isEn ? "DUCK DEPTH" : GUITARFIX_STR("ГЛУБИНА ПОДАВЛЕНИЯ"),
        "",
        Colors::accentAmber);
    scDuck->attachToParameter(processor.getAPVTS(), "ac_gtr_duck");
    addChildComponent(*scDuck);

    // -------------------------------------------------------------------------
    // TAB 2: EQ (5 Studio Acoustic Bands)
    // -------------------------------------------------------------------------
    // 1. BODY WARMTH (Soundboard wood resonance & warmth @ 140 Hz, 0 to +3.5 dB)
    eqBodyWarmth = std::make_unique<FaderCardComponent>(
        isEn ? "BODY WARMTH (140 Hz)" : GUITARFIX_STR("ТЕПЛОТА ДЕКИ (140 Гц)"),
        isEn ? "Soundboard wood resonance & depth 140 Hz" : GUITARFIX_STR("Бархат и глубина массива деки 140 Гц"),
        Colors::accentAmber);
    eqBodyWarmth->attachToParameter(processor.getAPVTS(), "ac_gtr_body_warmth");
    eqBodyWarmth->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqBodyWarmth);

    // 2. BODY NOTCH (Narrow notch @ 190 Hz, 0 to -5.0 dB)
    eqBodyNotch = std::make_unique<FaderCardComponent>(
        isEn ? "BODY NOTCH (190 Hz)" : GUITARFIX_STR("РЕЗОНАНС ДЕКИ (190 Гц)"),
        isEn ? "Dreadnought boom cut @ 190 Hz (0..-5 dB)" : GUITARFIX_STR("Вырез паразитного резонанса 190 Гц"),
        Colors::accentOrange);
    eqBodyNotch->attachToParameter(processor.getAPVTS(), "ac_gtr_body_notch");
    eqBodyNotch->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqBodyNotch);

    // 3. DE-BOX (Woody mud dip @ 420 Hz, 0 to -4.0 dB)
    eqDebox = std::make_unique<FaderCardComponent>(
        isEn ? "DE-BOX (420 Hz)" : GUITARFIX_STR("ДЕ-БОКС (420 Гц)"),
        isEn ? "Woody box dip @ 420 Hz (0..-4 dB)" : GUITARFIX_STR("Устранение картонной мути 420 Гц"),
        Colors::accentPurple);
    eqDebox->attachToParameter(processor.getAPVTS(), "ac_gtr_debox");
    eqDebox->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqDebox);

    // 4. BARK / STRUM (Pick attack @ 3.5 kHz, 0 to +3.5 dB)
    eqStrum = std::make_unique<FaderCardComponent>(
        isEn ? "BARK / STRUM (3.5 kHz)" : GUITARFIX_STR("АТАКА ЧЕСА (3.5 кГц)"),
        isEn ? "Pick contact & snap @ 3.5 kHz" : GUITARFIX_STR("Щелчок медиатора и читаемость 3.5 кГц"),
        Colors::accentCyan);
    eqStrum->attachToParameter(processor.getAPVTS(), "ac_gtr_strum");
    eqStrum->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqStrum);

    // 5. SPARKLE / AIR (High Shelf @ 10.5 kHz, 0 to +4.0 dB)
    eqSparkle = std::make_unique<FaderCardComponent>(
        isEn ? "SPARKLE / AIR (10.5 kHz)" : GUITARFIX_STR("ИСКРИСТОСТЬ (10.5 кГц)"),
        isEn ? "Silvery air shelf @ 10.5 kHz" : GUITARFIX_STR("Серебряный воздух новых струн 10.5 кГц"),
        Colors::neonCyan);
    eqSparkle->attachToParameter(processor.getAPVTS(), "ac_gtr_sparkle");
    eqSparkle->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqSparkle);

    // Setup 5 EQ Visualizer Nodes (140 Hz, 190 Hz, 420 Hz, 3.5 kHz, 10.5 kHz)
    std::vector<EQBandNode> bands = {
        { 140.0f,  0.0f, Colors::accentAmber,  "140 Hz" },
        { 190.0f,  0.0f, Colors::accentOrange, "190 Hz" },
        { 420.0f,  0.0f, Colors::accentPurple, "420 Hz" },
        { 3500.0f, 0.0f, Colors::accentCyan,   "3.5 kHz" },
        { 10500.0f, 0.0f, Colors::neonCyan,    "10.5 kHz" }
    };
    visualizer.setEQBands(bands);
    visualizer.setLowCutFreq(90.0f);
    visualizer.setHighCutFreq(19500.0f);

    visualizer.onEQNodeDragged = [this](int band, float gainDb)
    {
        switch (band)
        {
            case 0: if (eqBodyWarmth) eqBodyWarmth->getSlider().setValue(std::clamp(gainDb / 3.5f * 100.0f, 0.0f, 100.0f)); break;
            case 1: if (eqBodyNotch)  eqBodyNotch->getSlider().setValue(std::clamp(-gainDb / 5.0f * 100.0f, 0.0f, 100.0f)); break;
            case 2: if (eqDebox)      eqDebox->getSlider().setValue(std::clamp(-gainDb / 4.0f * 100.0f, 0.0f, 100.0f)); break;
            case 3: if (eqStrum)      eqStrum->getSlider().setValue(std::clamp(gainDb / 3.5f * 100.0f, 0.0f, 100.0f)); break;
            case 4: if (eqSparkle)    eqSparkle->getSlider().setValue(std::clamp(gainDb / 4.0f * 100.0f, 0.0f, 100.0f)); break;
        }
    };

    setTab(0);
    setLanguage(AsanovSound::Localization::isEnglish() ? 1 : 0);
    lastCheckedHubEpoch = AsanovSound::InterPluginAcousticHub::getInstance().getSyncEpoch();
}

AcousticView::~AcousticView()
{
    visualizer.stopTimer();
    outputCard.stopTimer();

    if (trackModeCard)
        trackModeCard->onTrackModeChanged = nullptr;

    if (toneRigCard)
    {
        toneRigCard->onPresetChanged = nullptr;
        toneRigCard->onAmpSimToggled = nullptr;
    }

    trackModeCard.reset();
    toneRigCard.reset();
    delayCard.reset();

    scInfo.reset();
    scDuck.reset();

    eqBodyWarmth.reset();
    eqBodyNotch.reset();
    eqDebox.reset();
    eqStrum.reset();
    eqSparkle.reset();
}

void AcousticView::syncVisualizerEQ()
{
    if (eqBodyWarmth && eqBodyNotch && eqDebox && eqStrum && eqSparkle)
    {
        float warmthPct = (float)eqBodyWarmth->getSlider().getValue();
        float gainWarmth = +(warmthPct * 0.01f) * 3.5f;
        visualizer.updateEQBandGain(0, gainWarmth);

        float notchPct = (float)eqBodyNotch->getSlider().getValue();
        float gainNotch = -(notchPct * 0.01f) * 5.0f;
        visualizer.updateEQBandGain(1, gainNotch);

        float deboxPct = (float)eqDebox->getSlider().getValue();
        float gainDebox = -(deboxPct * 0.01f) * 4.0f;
        visualizer.updateEQBandGain(2, gainDebox);

        float strumPct = (float)eqStrum->getSlider().getValue();
        float gainStrum = +(strumPct * 0.01f) * 3.5f;
        visualizer.updateEQBandGain(3, gainStrum);

        float sparklePct = (float)eqSparkle->getSlider().getValue();
        float gainSparkle = +(sparklePct * 0.01f) * 4.0f;
        visualizer.updateEQBandGain(4, gainSparkle);
    }
}

void AcousticView::setTab(int tabIndex)
{
    currentTab = std::clamp(tabIndex, 0, 2);
    updateTabVisibility();
    updateBannerText();

    if (currentTab == 0) // START: Waveform
    {
        visualizer.setMode(VisualizerMode::Waveform);
    }
    else if (currentTab == 1) // SIDECHAIN: Snare Ducker Telemetry
    {
        visualizer.setMode(VisualizerMode::Sidechain);
    }
    else if (currentTab == 2) // EQ: Equalizer curve
    {
        visualizer.setMode(VisualizerMode::Equalizer);
        syncVisualizerEQ();
    }

    resized();
    repaint();
}

void AcousticView::updateTabVisibility()
{
    const bool isStart     = (currentTab == 0);
    const bool isSidechain = (currentTab == 1);
    const bool isEq        = (currentTab == 2);

    if (trackModeCard)   trackModeCard->setVisible(isStart);
    if (toneRigCard)     toneRigCard->setVisible(isStart);
    if (delayCard)       delayCard->setVisible(isStart);

    if (scInfo) scInfo->setVisible(isSidechain);
    if (scDuck) scDuck->setVisible(isSidechain);

    if (eqBodyWarmth) eqBodyWarmth->setVisible(isEq);
    if (eqBodyNotch)  eqBodyNotch->setVisible(isEq);
    if (eqDebox)      eqDebox->setVisible(isEq);
    if (eqStrum)      eqStrum->setVisible(isEq);
    if (eqSparkle)    eqSparkle->setVisible(isEq);
}

void AcousticView::updateBannerText()
{
    const bool isEn = (currentLanguage == 1);

    if (currentTab == 0)
    {
        banner.setTitle(isEn ? "ACOUSTIC TRACK CONFIGURATION & STUDIO PANNING"
                             : GUITARFIX_STR("КОНФИГУРАЦИЯ АКУСТИЧЕСКОГО ТРЕКА И СТУДИЙНАЯ ПАНОРАМА"));
    }
    else if (currentTab == 1)
    {
        banner.setTitle(isEn ? "SNARE SIDECHAIN DUCKER (INTER-PLUGIN 3.8kHz COLLISION DUCKING)"
                             : GUITARFIX_STR("САЙДЧЕЙН СО СНЕЙРОМ (МЕЖПЛАГИННЫЙ ДАКЕР КОНФЛИКТА 3.8 кГц)"));
    }
    else if (currentTab == 2)
    {
        banner.setTitle(isEn ? "STUDIO ACOUSTIC GUITAR EQUALIZER & SURGICAL FILTERS"
                             : GUITARFIX_STR("СТУДИЙНЫЙ ЭКВАЛАЙЗЕР АКУСТИЧЕСКОЙ ГИТАРЫ И ЗАЩИТНЫЕ ФИЛЬТРЫ"));
    }
}

void AcousticView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    updateBannerText();
    updateTexts();

    if (trackModeCard)
        trackModeCard->setLanguage(langIndex);
    if (toneRigCard)
        toneRigCard->setLanguage(langIndex);
    if (delayCard)
        delayCard->setLanguage(langIndex);

    repaint();
}

void AcousticView::updateTexts()
{
    const bool isEn = (currentLanguage == 1);

    // Tab 1: SIDECHAIN InfoCard & DUCK Fader
    if (scInfo)
    {
        scInfo->clearEntries();
        scInfo->addEntry("", Colors::neonCyan,
            isEn ? "Automatic sidechain compressor that ducks acoustic guitar at 3.8 kHz precisely on snare hits so the snare sounds clearer without guitar masking it."
                 : GUITARFIX_STR("Это автоматический сайдчейн-компрессор, который приглушает гитару на частоте 3.8 кГц ровно на момент удара малого барабана, чтобы снейр звучал четче, а гитара не «забивала» его."));
        scInfo->setFooterText(
            isEn ? "ADJUST DUCKING DEPTH WHILE LISTENING TO GUITAR AND DRUMS TOGETHER."
                 : GUITARFIX_STR("РЕГУЛИРУЙТЕ ГЛУБИНУ ПОДАВЛЕНИЯ ВО ВРЕМЯ ПРОСЛУШИВАНИЯ ГИТАРЫ И БАРАБАНОВ."));
    }

    if (scDuck)
    {
        scDuck->setTitle(isEn ? "DUCK DEPTH" : GUITARFIX_STR("ГЛУБИНА ПОДАВЛЕНИЯ"));
        scDuck->setSubtitle("");
    }

    // Tab 2: EQ Faders (All 5 bands explicitly showing operating frequency)
    if (eqBodyWarmth)
    {
        eqBodyWarmth->setTitle(isEn ? "BODY WARMTH (140 Hz)" : GUITARFIX_STR("ТЕПЛОТА ДЕКИ (140 Гц)"));
        eqBodyWarmth->setSubtitle(isEn ? "Soundboard wood resonance & depth 140 Hz" : GUITARFIX_STR("Бархат и глубина массива деки 140 Гц"));
    }

    if (eqBodyNotch)
    {
        eqBodyNotch->setTitle(isEn ? "BODY NOTCH (190 Hz)" : GUITARFIX_STR("РЕЗОНАНС ДЕКИ (190 Гц)"));
        eqBodyNotch->setSubtitle(isEn ? "Dreadnought boom cut @ 190 Hz (0..-5 dB)" : GUITARFIX_STR("Вырез паразитного резонанса 190 Гц"));
    }

    if (eqDebox)
    {
        eqDebox->setTitle(isEn ? "DE-BOX (420 Hz)" : GUITARFIX_STR("ДЕ-БОКС (420 Гц)"));
        eqDebox->setSubtitle(isEn ? "Woody box dip @ 420 Hz (0..-4 dB)" : GUITARFIX_STR("Устранение картонной мути 420 Гц"));
    }

    if (eqStrum)
    {
        eqStrum->setTitle(isEn ? "BARK / STRUM (3.5 kHz)" : GUITARFIX_STR("АТАКА ЧЕСА (3.5 кГц)"));
        eqStrum->setSubtitle(isEn ? "Pick contact & snap @ 3.5 kHz" : GUITARFIX_STR("Щелчок медиатора и читаемость 3.5 кГц"));
    }

    if (eqSparkle)
    {
        eqSparkle->setTitle(isEn ? "SPARKLE / AIR (10.5 kHz)" : GUITARFIX_STR("ИСКРИСТОСТЬ (10.5 кГц)"));
        eqSparkle->setSubtitle(isEn ? "Silvery air shelf @ 10.5 kHz" : GUITARFIX_STR("Серебряный воздух новых струн 10.5 кГц"));
    }
}

void AcousticView::updateMetering()
{
    outputCard.setLevels(processor.getOutputPeakL(), processor.getOutputPeakR());

    // Inter-Plugin cross-process sync check (30 Hz)
    auto& acHub = AsanovSound::InterPluginAcousticHub::getInstance();
    const uint32_t hubEpoch = acHub.getSyncEpoch();
    if (lastCheckedHubEpoch == 0)
    {
        lastCheckedHubEpoch = hubEpoch;
    }
    else if (hubEpoch != lastCheckedHubEpoch)
    {
        lastCheckedHubEpoch = hubEpoch;
        if (acHub.getLastSenderId() != processor.getInstanceId() && !processor.isSyncingAcoustic())
        {
            processor.applySyncedAcousticParam("ac_gtr_preset_idx", (float)acHub.getAcousticPresetIndex());
            processor.applySyncedAcousticParam("output_gain", acHub.getMasterOutputGain());
            processor.applySyncedAcousticParam("ac_gtr_duck", acHub.getAcousticDuck());
            processor.applySyncedAcousticParam("ac_gtr_body_warmth", acHub.getEqBodyWarmth());
            processor.applySyncedAcousticParam("ac_gtr_body_notch", acHub.getEqBodyNotch());
            processor.applySyncedAcousticParam("ac_gtr_debox", acHub.getEqDebox());
            processor.applySyncedAcousticParam("ac_gtr_strum", acHub.getEqStrum());
            processor.applySyncedAcousticParam("ac_gtr_sparkle", acHub.getEqSparkle());
            processor.applySyncedAcousticParam("ac_gtr_delay_enable", acHub.getDelayEnable());
            processor.applySyncedAcousticParam("ac_gtr_delay_mix", acHub.getDelayMix());
        }
    }

    if (currentTab == 0) // START
    {
        visualizer.pushSample(processor.getWaveSample());

        if (trackModeCard)
        {
            if (auto* param = processor.getAPVTS().getRawParameterValue("ac_gtr_track_mode"))
            {
                int mode = (int)param->load();
                if (trackModeCard->getTrackMode() != mode)
                    trackModeCard->setTrackMode(mode, false);
            }
        }
        if (toneRigCard)
        {
            if (auto* param = processor.getAPVTS().getRawParameterValue("ac_gtr_preset_idx"))
            {
                int preset = (int)param->load();
                if (toneRigCard->getPreset() != preset)
                    toneRigCard->setPreset(preset, false);
            }
            bool ampOn = processor.isAmpSimOn(GuitarFixAudioProcessor::GuitarMode::AcGtr);
            if (toneRigCard->isAmpSimEnabled() != ampOn)
                toneRigCard->setAmpSimEnabled(ampOn);
        }
    }
    else if (currentTab == 1) // SIDECHAIN
    {
        visualizer.updateSidechain(processor.isAcousticSnareConnected(),
                                   processor.getAcousticSnareDuckerGR(),
                                   processor.getWaveSample());
    }
    else if (currentTab == 2) // EQ
    {
        syncVisualizerEQ();
    }
}

void AcousticView::paint(juce::Graphics& g)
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

void AcousticView::resized()
{
    const int marginX = 14;
    const int visualizerH = 195;
    const int bannerH = 34;

    visualizer.setBounds(marginX, 6, getWidth() - marginX * 2, visualizerH);
    banner.setBounds(marginX, visualizer.getBottom() + 6, getWidth() - marginX * 2, bannerH);

    const int cardsY = banner.getBottom() + 17;
    const int cardsH = getHeight() - cardsY - 8;
    const int outputW = 130;
    outputCard.setBounds(getWidth() - marginX - outputW, cardsY, outputW, cardsH);

    const int totalAvailableW = outputCard.getX() - marginX - 14;

    if (currentTab == 0) // TAB 0: START (TrackModeCard, ToneRigCard, DelayCard, OutputCard)
    {
        const int spacing = 14;
        const int delayW = 160;
        const int availableForThree = outputCard.getX() - marginX - spacing;
        const int trackModeW = 280;
        const int toneRigW = std::max(200, availableForThree - trackModeW - delayW - spacing * 2);

        int curX = marginX;
        if (trackModeCard)
        {
            trackModeCard->setBounds(curX, cardsY, trackModeW, cardsH);
            curX += trackModeW + spacing;
        }

        if (toneRigCard)
        {
            toneRigCard->setBounds(curX, cardsY, toneRigW, cardsH);
            curX += toneRigW + spacing;
        }

        if (delayCard)
        {
            delayCard->setBounds(curX, cardsY, delayW, cardsH);
        }
    }
    else if (currentTab == 1) // TAB 1: SIDECHAIN (InfoCard + Centered DUCK Fader + Output Card)
    {
        const int infoW = 430;
        if (scInfo)
            scInfo->setBounds(marginX, cardsY, infoW, cardsH);

        const int remainingStartX = marginX + infoW + 14;
        const int remainingW = outputCard.getX() - remainingStartX - 14;
        const int faderW = 160;
        const int faderX = remainingStartX + std::max(0, (remainingW - faderW) / 2);

        if (scDuck)
            scDuck->setBounds(faderX, cardsY, faderW, cardsH);
    }
    else if (currentTab == 2) // TAB 2: EQ (5 Studio Acoustic Bands)
    {
        const int faderW = 160;
        const int eqSpacing = 16;
        const int totalW = 5 * faderW + 4 * eqSpacing;
        const int startX = marginX + std::max(0, (totalAvailableW - totalW) / 2);

        if (eqBodyWarmth) eqBodyWarmth->setBounds(startX + 0 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        if (eqBodyNotch)  eqBodyNotch->setBounds(startX + 1 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        if (eqDebox)      eqDebox->setBounds(startX + 2 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        if (eqStrum)      eqStrum->setBounds(startX + 3 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        if (eqSparkle)    eqSparkle->setBounds(startX + 4 * (faderW + eqSpacing), cardsY, faderW, cardsH);
    }
}

} // namespace GuitarFixUI
