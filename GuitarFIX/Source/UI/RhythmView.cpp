#include "RhythmView.h"
#include "../PluginProcessor.h"
#include "../Common/Localization.h"
#include "../Common/InterPluginRhythmHub.h"

namespace GuitarFixUI
{

RhythmView::RhythmView(GuitarFixAudioProcessor& proc)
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
    // TAB 0: START (RhythmTrackModeCard + RhythmToneRigCard)
    // -------------------------------------------------------------------------
    trackModeCard = std::make_unique<RhythmTrackModeCard>();
    trackModeCard->onModeChanged = [this](int modeIndex) {
        if (auto* param = processor.getAPVTS().getParameter("rhythm_track_mode"))
            param->setValueNotifyingHost(param->convertTo0to1((float)modeIndex));
    };
    addChildComponent(*trackModeCard);

    if (auto* param = processor.getAPVTS().getRawParameterValue("rhythm_track_mode"))
        trackModeCard->setMode((int)param->load(), false);

    toneRigCard = std::make_unique<RhythmToneRigCard>();
    toneRigCard->onPresetChanged = [this](int presetIndex) {
        if (auto* param = processor.getAPVTS().getParameter("rhy_dist_preset"))
            param->setValueNotifyingHost(param->convertTo0to1((float)presetIndex));
    };
    toneRigCard->onAmpSimToggled = [this](bool enabled) {
        processor.setAmpSimOn(GuitarFixAudioProcessor::GuitarMode::RhyDist, enabled);
    };
    toneRigCard->onSourceModeChanged = [this](int mode) {
        processor.setSourceMode(GuitarFixAudioProcessor::GuitarMode::RhyDist, mode);
    };
    toneRigCard->setSourceMode(processor.getSourceMode(GuitarFixAudioProcessor::GuitarMode::RhyDist));
    addChildComponent(*toneRigCard);

    if (auto* param = processor.getAPVTS().getRawParameterValue("rhy_dist_preset"))
        toneRigCard->setPreset((int)param->load(), false);

    // -------------------------------------------------------------------------
    // TAB 1: SIDECHAIN (Snare Ducker 3.9 kHz Dynamic Pocket)
    // -------------------------------------------------------------------------
    scInfo = std::make_unique<InfoCardComponent>();
    addChildComponent(*scInfo);

    scDuck = std::make_unique<FaderCardComponent>(
        isEn ? "DUCK DEPTH" : GUITARFIX_STR("ГЛУБИНА ПОДАВЛЕНИЯ"),
        "",
        Colors::accentAmber);
    scDuck->attachToParameter(processor.getAPVTS(), "rhythm_duck");
    addChildComponent(*scDuck);

    // -------------------------------------------------------------------------
    // TAB 2: EQ (5 Surgical Bands: Tight, Clarity, Depth, Bite, Harsh)
    // -------------------------------------------------------------------------
    // 1. TIGHT (Dynamic Bell 105 Hz, 0 to -5 dB reduction on Palm Mute)
    eqTight = std::make_unique<FaderCardComponent>(
        isEn ? "TIGHT" : GUITARFIX_STR("КОНТРОЛЬ"),
        isEn ? "Tames palm-mute sub boom (105 Hz) keeping low-end weight"
             : GUITARFIX_STR("Укрощение саб-удара Palm Mute (105 Гц) без потери веса"),
        Colors::accentGreen, true);
    eqTight->attachToParameter(processor.getAPVTS(), "rhythm_eq_tight");
    addChildComponent(*eqTight);

    // 2. CLARITY (Bell 280 Hz, 0 to -4 dB)
    eqClarity = std::make_unique<FaderCardComponent>(
        isEn ? "CLARITY" : GUITARFIX_STR("ОЧИСТКА"),
        isEn ? "Attenuates low-mid mud (250-350 Hz) for dry riffs"
             : GUITARFIX_STR("Ослабление стоячего шлама (250–350 Гц) для сухих риффов"),
        Colors::accentAmber);
    eqClarity->attachToParameter(processor.getAPVTS(), "rhythm_eq_clarity");
    addChildComponent(*eqClarity);

    // 3. DEPTH (Bell 1.3 kHz, -3 to +3.5 dB)
    eqDepth = std::make_unique<FaderCardComponent>(
        isEn ? "DEPTH" : GUITARFIX_STR("ПЛАН"),
        isEn ? "Guitar stage depth (1.3 kHz): upfront punch vs recessed space"
             : GUITARFIX_STR("Управление планом (1.3 кГц): ближе к лицу или вглубь"),
        Colors::neonCyan);
    eqDepth->attachToParameter(processor.getAPVTS(), "rhythm_eq_depth");
    addChildComponent(*eqDepth);

    // 4. BITE (Bell 2.8 kHz, 0 to +3 dB)
    eqBite = std::make_unique<FaderCardComponent>(
        isEn ? "BITE" : GUITARFIX_STR("СКРЕЖЕТ"),
        isEn ? "Enhances pick-string attack (2.8 kHz) for predatory bite"
             : GUITARFIX_STR("Контакт медиатора со струной (2.8 кГц) для хищной атаки"),
        Colors::accentRed);
    eqBite->attachToParameter(processor.getAPVTS(), "rhythm_eq_bite");
    addChildComponent(*eqBite);

    // 5. HARSH (Dynamic Notch 4.0 kHz + 7.5 kHz Bell + Adaptive LPF 11.5 -> 9.6 kHz)
    eqHarsh = std::make_unique<FaderCardComponent>(
        isEn ? "HARSH" : GUITARFIX_STR("РЕЗЬ"),
        isEn ? "Tames cab fizz (4 kHz) & harsh top (7.5 kHz)"
             : GUITARFIX_STR("Убирает резь (4 кГц) и песок (7.5 кГц)"),
        Colors::accentPurple, true);
    eqHarsh->attachToParameter(processor.getAPVTS(), "rhy_dist_harsh");
    addChildComponent(*eqHarsh);

    // Configure Visualizer EQ bands (5 Bands: 105 Hz Tight, 280 Hz Clarity, 1.3 kHz Depth, 2.8 kHz Bite, 7.5 kHz Harsh)
    std::vector<EQBandNode> bands = {
        { 105.0f,  0.0f, Colors::accentGreen,  "105 Hz" },
        { 280.0f,  0.0f, Colors::accentAmber,  "280 Hz" },
        { 1300.0f, 0.0f, Colors::neonCyan,     "1.3 kHz" },
        { 2800.0f, 0.0f, Colors::accentRed,    "2.8 kHz" },
        { 7500.0f, 0.0f, Colors::accentPurple, "7.5 kHz" }
    };
    visualizer.setEQBands(bands);
    visualizer.setHighCutFreq(11500.0f); // 11.5 kHz protective high cut (shifts down to 9.6 kHz with HARSH)

    visualizer.onEQNodeDragged = [this](int band, float gainDb)
    {
        switch (band)
        {
            case 0: if (eqTight)   eqTight->getSlider().setValue(-gainDb); break;
            case 1: if (eqClarity) eqClarity->getSlider().setValue(-gainDb); break;
            case 2: if (eqDepth)   eqDepth->getSlider().setValue(gainDb); break;
            case 3: if (eqBite)    eqBite->getSlider().setValue(gainDb); break;
            case 4: if (eqHarsh)   eqHarsh->getSlider().setValue(std::clamp(-gainDb / 3.0f, 0.0f, 1.0f)); break;
        }
    };

    setTab(0);
    setLanguage(AsanovSound::Localization::isEnglish() ? 1 : 0);
}

RhythmView::~RhythmView()
{
    if (wasHarshHovered && onFooterHint)
        onFooterHint({});
    onFooterHint = nullptr;
    visualizer.onEQNodeDragged = nullptr;
    visualizer.stopTimer();
    outputCard.stopTimer();

    if (trackModeCard)
        trackModeCard->onModeChanged = nullptr;
    if (toneRigCard)
    {
        toneRigCard->onPresetChanged = nullptr;
        toneRigCard->onAmpSimToggled = nullptr;
        toneRigCard->onSourceModeChanged = nullptr;
    }

    trackModeCard.reset();
    toneRigCard.reset();
    scInfo.reset();
    scDuck.reset();
    eqClarity.reset();
    eqTight.reset();
    eqDepth.reset();
    eqBite.reset();
    eqHarsh.reset();
}

void RhythmView::setTab(int tabIndex)
{
    currentTab = tabIndex;
    if (tabIndex != 2 && wasHarshHovered)
    {
        wasHarshHovered = false;
        if (onFooterHint)
            onFooterHint({});
    }
    updateTabVisibility();
    updateBannerText();
    resized();
}

void RhythmView::updateTabVisibility()
{
    const bool isStart     = (currentTab == 0);
    const bool isSidechain = (currentTab == 1);
    const bool isEq        = (currentTab == 2);

    if (trackModeCard) trackModeCard->setVisible(isStart);
    if (toneRigCard)   toneRigCard->setVisible(isStart);

    if (scInfo) scInfo->setVisible(isSidechain);
    if (scDuck) scDuck->setVisible(isSidechain);

    if (eqClarity) eqClarity->setVisible(isEq);
    if (eqTight)   eqTight->setVisible(isEq);
    if (eqDepth)   eqDepth->setVisible(isEq);
    if (eqBite)    eqBite->setVisible(isEq);
    if (eqHarsh)   eqHarsh->setVisible(isEq);

    if (isSidechain)
        visualizer.setMode(VisualizerMode::Sidechain);
    else if (isEq)
        visualizer.setMode(VisualizerMode::Equalizer);
    else
        visualizer.setMode(VisualizerMode::Waveform);
}

void RhythmView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);
    if (trackModeCard) trackModeCard->setLanguage(langIndex);
    if (toneRigCard)   toneRigCard->setLanguage(langIndex);
    outputCard.repaint();

    updateTexts();
    updateBannerText();
}

void RhythmView::updateTexts()
{
    const bool isEn = (currentLanguage == 1);

    // Tab 0: START
    if (trackModeCard)
        trackModeCard->setLanguage(currentLanguage);
    if (toneRigCard)
        toneRigCard->setLanguage(currentLanguage);

    // Tab 1: SIDECHAIN InfoCard
    if (scInfo)
    {
        scInfo->clearEntries();
        scInfo->addEntry("", Colors::neonCyan,
            isEn ? "Automatic sidechain compressor that ducks guitar at 3.9 kHz precisely on snare hits so the snare sounds clearer without guitar masking it."
                 : GUITARFIX_STR("Это автоматический сайдчейн-компрессор, который приглушает гитару на частоте 3.9 кГц ровно на момент удара малого барабана, чтобы снейр звучал четче, а гитара не «забивала» его."));
        scInfo->setFooterText(
            isEn ? "ADJUST DUCKING DEPTH WHILE LISTENING TO GUITAR AND DRUMS TOGETHER."
                 : GUITARFIX_STR("РЕГУЛИРУЙТЕ ГЛУБИНУ ПОДАВЛЕНИЯ ВО ВРЕМЯ ПРОСЛУШИВАНИЯ ГИТАРЫ И БАРАБАНОВ."));
    }

    if (scDuck)
    {
        scDuck->setTitle(isEn ? "DUCK DEPTH" : GUITARFIX_STR("ГЛУБИНА ПОДАВЛЕНИЯ"));
        scDuck->setSubtitle("");
    }

    // Tab 2: EQ Faders
    if (eqClarity)
    {
        eqClarity->setTitle(isEn ? "CLARITY" : GUITARFIX_STR("ОЧИСТКА"));
        eqClarity->setSubtitle(isEn ? "Attenuates low-mid mud (250-350 Hz) for dry riffs"
                                    : GUITARFIX_STR("Ослабление стоячего шлама (250–350 Гц) для сухих риффов"));
    }
    if (eqTight)
    {
        eqTight->setTitle(isEn ? "TIGHT" : GUITARFIX_STR("КОНТРОЛЬ"));
        eqTight->setSubtitle(isEn ? "Tames palm-mute sub boom (105 Hz) keeping low-end weight"
                                  : GUITARFIX_STR("Укрощение саб-удара Palm Mute (105 Гц) без потери веса"));
    }
    if (eqDepth)
    {
        eqDepth->setTitle(isEn ? "DEPTH" : GUITARFIX_STR("ПЛАН"));
        eqDepth->setSubtitle(isEn ? "Guitar stage depth (1.3 kHz): upfront punch vs recessed space"
                                  : GUITARFIX_STR("Управление планом (1.3 кГц): ближе к лицу или вглубь"));
    }
    if (eqBite)
    {
        eqBite->setTitle(isEn ? "BITE" : GUITARFIX_STR("СКРЕЖЕТ"));
        eqBite->setSubtitle(isEn ? "Enhances pick-string attack (2.8 kHz) for predatory bite"
                                 : GUITARFIX_STR("Контакт медиатора со струной (2.8 кГц) для хищной атаки"));
    }
    if (eqHarsh)
    {
        eqHarsh->setTitle(isEn ? "HARSH" : GUITARFIX_STR("РЕЗЬ"));
        eqHarsh->setSubtitle(isEn ? "Tames cab fizz (4 kHz) & harsh top (7.5 kHz)"
                                  : GUITARFIX_STR("Убирает резь (4 кГц) и песок (7.5 кГц)"));
        eqHarsh->getSlider().setTooltip(isEn ? "HARSH: Dynamically tames cabinet fizz (4.0 kHz) and high-end harshness (7.5 kHz) to clear space for vocals and cymbals"
                                             : GUITARFIX_STR("РЕЗЬ: Динамически убирает сверлящую резь кабинета (4 кГц) и песок (7.5 кГц), освобождая место под вокал и тарелки"));
    }
}

void RhythmView::updateBannerText()
{
    const bool isEn = (currentLanguage == 1);

    if (currentTab == 0)
    {
        banner.setTitle(
            isEn ? "STUDIO RHYTHM PANNING & GUITAR TONE RIG MATRIX"
                 : GUITARFIX_STR("СТУДИЙНАЯ ПАНОРАМА И МАТРИЦА СЕТАПОВ ГИТАРЫ")
        );
    }
    else if (currentTab == 1)
    {
        banner.setTitle(
            isEn ? "SNARE SIDECHAIN DUCKER (INTER-PLUGIN 3.9kHz COLLISION DUCKING)"
                 : GUITARFIX_STR("САЙДЧЕЙН СО СНЕЙРОМ (МЕЖПЛАГИННЫЙ ДАКЕР КОНФЛИКТА 3.9 кГц)")
        );
    }
    else if (currentTab == 2)
    {
        banner.setTitle(
            isEn ? "SURGICAL RHYTHM EQ (75Hz SUB HPF & 11.5kHz HIGH CUT PROTECTIVE FILTERS)"
                 : GUITARFIX_STR("ХИРУРГИЧЕСКИЙ ЭКВАЛАЙЗЕР РИТМ-ГИТАРЫ (ЗАЩИТНЫЕ ФИЛЬТРЫ 75 Гц HPF И 11.5 кГц LPF)")
        );
    }
}

void RhythmView::updateMetering()
{
    outputCard.setLevels(processor.getOutputPeakL(), processor.getOutputPeakR());

    if (currentTab == 0) // START
    {
        visualizer.pushSample(processor.getWaveSample());

        // Cross-process IPC synchronization via InterPluginRhythmHub
        auto& rhythmHub = AsanovSound::InterPluginRhythmHub::getInstance();
        uint32_t hubEpoch = rhythmHub.getRhythmPresetEpoch();
        if (hubEpoch != lastSeenRhythmPresetEpoch && hubEpoch != 0)
        {
            lastSeenRhythmPresetEpoch = hubEpoch;
            int hubPreset = rhythmHub.getRhythmPresetIndex();
            if (auto* param = processor.getAPVTS().getRawParameterValue("rhy_dist_preset"))
            {
                if ((int)std::round(param->load()) != hubPreset)
                {
                    processor.applySyncedRhythmParam("rhy_dist_preset", (float)hubPreset);
                }
            }
        }

        // Sync track mode and preset if changed by APVTS automation/preset recall
        if (auto* param = processor.getAPVTS().getRawParameterValue("rhythm_track_mode"))
        {
            int currentMode = (int)param->load();
            if (trackModeCard && trackModeCard->getMode() != currentMode)
                trackModeCard->setMode(currentMode, false);
        }
        if (auto* param = processor.getAPVTS().getRawParameterValue("rhy_dist_preset"))
        {
            int currentPreset = (int)param->load();
            if (toneRigCard && toneRigCard->getPreset() != currentPreset)
                toneRigCard->setPreset(currentPreset, false);
        }
        if (toneRigCard)
        {
            int sm = processor.getSourceMode(GuitarFixAudioProcessor::GuitarMode::RhyDist);
            if (toneRigCard->getSourceMode() != sm)
                toneRigCard->setSourceMode(sm);
        }
    }
    else if (currentTab == 1) // SIDECHAIN
    {
        visualizer.updateSidechain(processor.isSnareConnected(), processor.getSnareDuckerGR(), processor.getWaveSample());
    }
    else if (currentTab == 2) // EQ
    {
        if (eqClarity && eqTight && eqDepth && eqBite)
        {
            visualizer.updateEQBandGain(0, -(float)eqTight->getSlider().getValue());
            visualizer.updateEQBandGain(1, -(float)eqClarity->getSlider().getValue());
            visualizer.updateEQBandGain(2, (float)eqDepth->getSlider().getValue());
            visualizer.updateEQBandGain(3, (float)eqBite->getSlider().getValue());

            const float tightGr = processor.getRhythmTightReduction();
            eqTight->setGainReduction(tightGr);
        }
        if (eqHarsh)
        {
            const float harshVal = (float)eqHarsh->getSlider().getValue();
            visualizer.updateEQBandGain(4, -3.0f * harshVal);
            visualizer.setHighCutFreq(11500.0f - harshVal * (11500.0f - 9600.0f));
            eqHarsh->setGainReduction(processor.getRhythmHarshReduction());
        }
    }

    const bool hoveredNow = (currentTab == 2 && isVisible() && eqHarsh != nullptr && eqHarsh->isVisible() && eqHarsh->isMouseOver(true));
    if (hoveredNow != wasHarshHovered)
    {
        wasHarshHovered = hoveredNow;
        if (onFooterHint)
        {
            if (hoveredNow)
            {
                const bool isEn = (currentLanguage == 1);
                onFooterHint(isEn ? "HARSH: Dynamically tames cabinet fizz (4.0 kHz) and high-end harshness (7.5 kHz) to clear space for vocals and cymbals"
                                  : GUITARFIX_STR("РЕЗЬ: Динамически убирает сверлящую резь кабинета (4 кГц) и песок (7.5 кГц), освобождая место под вокал и тарелки"));
            }
            else
            {
                onFooterHint({});
            }
        }
    }
}

void RhythmView::paint(juce::Graphics& g)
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

void RhythmView::resized()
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

    if (currentTab == 0) // TAB 0: START (trackModeCard 340px + toneRigCard remaining, OutputCard 130px)
    {
        const int totalAvailableW = outputCard.getX() - marginX - 14;
        const int spacing = 14;
        const int trackModeW = 340;
        const int toneRigW = totalAvailableW - trackModeW - spacing;

        if (trackModeCard)
            trackModeCard->setBounds(marginX, cardsY, trackModeW, cardsH);

        if (toneRigCard)
            toneRigCard->setBounds(marginX + trackModeW + spacing, cardsY, toneRigW, cardsH);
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
    else if (currentTab == 2) // TAB 2: EQ (5 Surgical Bands: Tight, Clarity, Depth, Bite, Harsh)
    {
        const int availableW = outputCard.getX() - marginX - 14;
        const int numFaders = 5;
        const int eqSpacing = (availableW >= 850) ? 14 : 10;
        const int faderW = std::clamp((availableW - (numFaders - 1) * eqSpacing) / numFaders, 110, 160);
        const int totalW = numFaders * faderW + (numFaders - 1) * eqSpacing;
        const int startX = marginX + std::max(0, (availableW - totalW) / 2);

        if (eqTight)   eqTight->setBounds(startX + 0 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        if (eqClarity) eqClarity->setBounds(startX + 1 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        if (eqDepth)   eqDepth->setBounds(startX + 2 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        if (eqBite)    eqBite->setBounds(startX + 3 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        if (eqHarsh)   eqHarsh->setBounds(startX + 4 * (faderW + eqSpacing), cardsY, faderW, cardsH);
    }
}

} // namespace GuitarFixUI
