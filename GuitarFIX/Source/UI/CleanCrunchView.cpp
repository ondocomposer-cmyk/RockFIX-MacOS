#include "CleanCrunchView.h"
#include "../PluginProcessor.h"
#include "../Common/Localization.h"
#include "../Common/CleanCrunchSyncHub.h"

namespace GuitarFixUI
{

CleanCrunchView::CleanCrunchView(GuitarFixAudioProcessor& proc)
    : processor(proc)
{
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);

    // Universal Master Output Card (130px) pinned to the right
    outputCard.attachToParameter(processor.getAPVTS(), "output_gain");
    addAndMakeVisible(outputCard);

    const bool isEn = AsanovSound::Localization::isEnglish();

    // -------------------------------------------------------------------------
    // TAB 0: START (CleanCrunchTrackModeCard + CleanCrunchToneRigCard)
    // -------------------------------------------------------------------------
    trackModeCard = std::make_unique<CleanCrunchTrackModeCard>();
    trackModeCard->onTrackModeChanged = [this](int modeIndex) {
        if (auto* param = processor.getAPVTS().getParameter("clean_mode_index"))
            param->setValueNotifyingHost(param->convertTo0to1((float)modeIndex));
    };
    addChildComponent(*trackModeCard);

    if (auto* param = processor.getAPVTS().getRawParameterValue("clean_mode_index"))
        trackModeCard->setTrackMode((int)param->load(), false);

    toneRigCard = std::make_unique<CleanCrunchToneRigCard>();
    toneRigCard->onPresetChanged = [this](int presetIndex) {
        if (auto* param = processor.getAPVTS().getParameter("clean_preset_index"))
            param->setValueNotifyingHost(param->convertTo0to1((float)presetIndex));
    };
    toneRigCard->onAmpSimToggled = [this](bool enabled) {
        processor.setAmpSimOn(GuitarFixAudioProcessor::GuitarMode::CleanCrunch, enabled);
    };
    toneRigCard->onSourceModeChanged = [this](int mode) {
        processor.setSourceMode(GuitarFixAudioProcessor::GuitarMode::CleanCrunch, mode);
    };
    toneRigCard->setSourceMode(processor.getSourceMode(GuitarFixAudioProcessor::GuitarMode::CleanCrunch));
    addChildComponent(*toneRigCard);

    if (auto* param = processor.getAPVTS().getRawParameterValue("clean_preset_index"))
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
    scDuck->attachToParameter(processor.getAPVTS(), "clean_duck");
    addChildComponent(*scDuck);

    // -------------------------------------------------------------------------
    // TAB 2: EQ (5 Clean / Crunch Bands)
    // -------------------------------------------------------------------------
    // 1. HPF TIGHT (100–140 Hz)
    eqTight = std::make_unique<FaderCardComponent>(
        isEn ? "HPF TIGHT (100-140 Hz)" : GUITARFIX_STR("HPF TIGHT (100–140 Гц)"),
        isEn ? "Variable subsonic low-cut 100-140 Hz" : GUITARFIX_STR("Фильтр чистоты низа 100–140 Гц"),
        Colors::accentAmber);
    eqTight->attachToParameter(processor.getAPVTS(), "clean_eq_tight");
    eqTight->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqTight);

    // 2. BODY WARMTH (250 Hz, 0..+4 dB)
    eqBody = std::make_unique<FaderCardComponent>(
        isEn ? "BODY WARMTH (250 Hz)" : GUITARFIX_STR("ТЕПЛОТА ДЕРЕВА (250 Гц)"),
        isEn ? "Wood resonance & lower bout body +0..+4dB" : GUITARFIX_STR("Бархатная глубина деки 250 Гц (+0..+4 дБ)"),
        Colors::accentOrange);
    eqBody->attachToParameter(processor.getAPVTS(), "clean_eq_body");
    eqBody->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqBody);

    // 3. BOX DIP (450 Hz, 0..-4 dB)
    eqBox = std::make_unique<FaderCardComponent>(
        isEn ? "BOX DIP (450 Hz)" : GUITARFIX_STR("ДЕ-БОКС (450 Гц)"),
        isEn ? "Cardboard & nasal box dip -0..-4dB" : GUITARFIX_STR("Вырез картонного гула 450 Гц (-0..-4 дБ)"),
        Colors::accentPurple);
    eqBox->attachToParameter(processor.getAPVTS(), "clean_eq_box");
    eqBox->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqBox);

    // 4. BITE / ATTACK (2.8 kHz, 0..+4 dB)
    eqBite = std::make_unique<FaderCardComponent>(
        isEn ? "BITE / ATTACK (2.8 kHz)" : GUITARFIX_STR("АТАКА / СРЕЗ (2.8 кГц)"),
        isEn ? "Pick contact & singing bite +0..+4dB" : GUITARFIX_STR("Щелчок медиатора и читаемость (+0..+4 дБ)"),
        Colors::accentCyan);
    eqBite->attachToParameter(processor.getAPVTS(), "clean_eq_bite");
    eqBite->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqBite);

    // 5. SPARKLE / AIR (11 kHz, 0..+4 dB)
    eqSparkle = std::make_unique<FaderCardComponent>(
        isEn ? "SPARKLE / AIR (11 kHz)" : GUITARFIX_STR("ИСКРИСТОСТЬ (11 кГц)"),
        isEn ? "Silvery bell chime & air shelf +0..+4dB" : GUITARFIX_STR("Серебряный колокольный верх 11 кГц"),
        Colors::neonCyan);
    eqSparkle->attachToParameter(processor.getAPVTS(), "clean_eq_sparkle");
    eqSparkle->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqSparkle);

    // Setup 4 EQ Visualizer Nodes (250 Hz, 450 Hz, 2.8 kHz, 11 kHz) - Low Cut is fixed at 100 Hz under the hood
    std::vector<EQBandNode> bands = {
        { 250.0f,  0.0f, Colors::accentOrange, "250 Hz" },
        { 450.0f,  0.0f, Colors::accentPurple, "450 Hz" },
        { 2800.0f, 0.0f, Colors::accentCyan,   "2.8 kHz" },
        { 11000.0f, 0.0f, Colors::neonCyan,    "11 kHz" }
    };
    visualizer.setEQBands(bands);
    visualizer.setLowCutFreq(100.0f);
    visualizer.setHighCutFreq(19500.0f);

    visualizer.onEQNodeDragged = [this](int band, float gainDb)
    {
        switch (band)
        {
            case 0: if (eqBody)    eqBody->getSlider().setValue(std::clamp(gainDb / 4.0f * 100.0f, 0.0f, 100.0f)); break;
            case 1: if (eqBox)     eqBox->getSlider().setValue(std::clamp(-gainDb / 4.0f * 100.0f, 0.0f, 100.0f)); break;
            case 2: if (eqBite)    eqBite->getSlider().setValue(std::clamp(gainDb / 4.0f * 100.0f, 0.0f, 100.0f)); break;
            case 3: if (eqSparkle) eqSparkle->getSlider().setValue(std::clamp(gainDb / 4.0f * 100.0f, 0.0f, 100.0f)); break;
        }
    };

    // -------------------------------------------------------------------------
    // TAB 2: COMP (Studio Optical Tube Leveler)
    // -------------------------------------------------------------------------
    compInfo = std::make_unique<InfoCardComponent>();
    addChildComponent(*compInfo);

    compDensity = std::make_unique<FaderCardComponent>(
        isEn ? "DENSITY" : GUITARFIX_STR("ПЛОТНОСТЬ"),
        isEn ? "Opto compression depth & leveling (0% - 100%)"
             : GUITARFIX_STR("Степень оптической компрессии (0% — 100%)"),
        Colors::accentAmber);
    compDensity->attachToParameter(processor.getAPVTS(), "clean_comp_density");
    addChildComponent(*compDensity);

    compRelease = std::make_unique<FaderCardComponent>(
        isEn ? "RELEASE" : GUITARFIX_STR("СУСТЕЙН"),
        isEn ? "Optical recovery time (80 - 160 ms)"
             : GUITARFIX_STR("Время восстановления опто-ячейки (80 — 160 мс)"),
        Colors::accentGreen);
    compRelease->attachToParameter(processor.getAPVTS(), "clean_comp_release");
    addChildComponent(*compRelease);

    setTab(0);
    setLanguage(AsanovSound::Localization::isEnglish() ? 1 : 0);
}

CleanCrunchView::~CleanCrunchView()
{
    visualizer.stopTimer();
    outputCard.stopTimer();

    if (trackModeCard)
        trackModeCard->onTrackModeChanged = nullptr;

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
    eqTight.reset();
    eqBody.reset();
    eqBox.reset();
    eqBite.reset();
    eqSparkle.reset();
    compInfo.reset();
    compDensity.reset();
    compRelease.reset();
}

void CleanCrunchView::syncVisualizerEQ()
{
    if (eqBody && eqBox && eqBite && eqSparkle)
    {
        visualizer.setLowCutFreq(100.0f);

        float bodyPct = (float)eqBody->getSlider().getValue();
        float gainBody = +(bodyPct * 0.01f) * 4.0f;
        visualizer.updateEQBandGain(0, gainBody);

        float boxPct = (float)eqBox->getSlider().getValue();
        float gainBox = -(boxPct * 0.01f) * 4.0f;
        visualizer.updateEQBandGain(1, gainBox);

        float bitePct = (float)eqBite->getSlider().getValue();
        float gainBite = +(bitePct * 0.01f) * 4.0f;
        visualizer.updateEQBandGain(2, gainBite);

        float sparklePct = (float)eqSparkle->getSlider().getValue();
        float gainSparkle = +(sparklePct * 0.01f) * 4.0f;
        visualizer.updateEQBandGain(3, gainSparkle);
    }
}

void CleanCrunchView::setTab(int tabIndex)
{
    currentTab = std::clamp(tabIndex, 0, 2);
    updateTabVisibility();
    updateBannerText();

    if (currentTab == 0) // START: Waveform
    {
        visualizer.setMode(VisualizerMode::Waveform);
    }
    else if (currentTab == 1) // SIDECHAIN: Snare Conflict Pocket
    {
        visualizer.setSidechainSource(SidechainSource::Snare);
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

void CleanCrunchView::updateTabVisibility()
{
    const bool isStart     = (currentTab == 0);
    const bool isSidechain = (currentTab == 1);
    const bool isEq        = (currentTab == 2);

    if (trackModeCard) trackModeCard->setVisible(isStart);
    if (toneRigCard)   toneRigCard->setVisible(isStart);

    if (scInfo) scInfo->setVisible(isSidechain);
    if (scDuck) scDuck->setVisible(isSidechain);

    if (eqTight)   eqTight->setVisible(false);
    if (eqBody)    eqBody->setVisible(isEq);
    if (eqBox)     eqBox->setVisible(isEq);
    if (eqBite)    eqBite->setVisible(isEq);
    if (eqSparkle) eqSparkle->setVisible(isEq);

    if (compInfo)    compInfo->setVisible(false);
    if (compDensity) compDensity->setVisible(false);
    if (compRelease) compRelease->setVisible(false);
}

void CleanCrunchView::updateBannerText()
{
    const bool isEn = (currentLanguage == 1);

    if (currentTab == 0)
    {
        banner.setTitle(isEn ? "TRACK CONFIGURATION & STUDIO PANNING"
                             : GUITARFIX_STR("КОНФИГУРАЦИЯ ТРЕКА И СТУДИЙНАЯ ПАНОРАМА"));
    }
    else if (currentTab == 1)
    {
        banner.setTitle(isEn ? "SNARE SIDECHAIN DUCKER (INTER-PLUGIN 3.9kHz COLLISION DUCKING)"
                             : GUITARFIX_STR("САЙДЧЕЙН СНЕЙРА (АВТО-ВЫРЕЗ КОНФЛИКТА 3.9 кГц)"));
    }
    else if (currentTab == 2)
    {
        banner.setTitle(isEn ? "5-BAND SURGICAL CLEAN / CRUNCH EQUALIZER"
                             : GUITARFIX_STR("5-ПОЛОСНЫЙ ХИРУРГИЧЕСКИЙ ЭКВАЛАЙЗЕР ЧИСТЫЙ / КРАНЧ"));
    }
}

void CleanCrunchView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    updateBannerText();
    updateTexts();

    if (trackModeCard)
        trackModeCard->setLanguage(langIndex);
    if (toneRigCard)
        toneRigCard->setLanguage(langIndex);

    repaint();
}

void CleanCrunchView::updateTexts()
{
    const bool isEn = (currentLanguage == 1);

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

    // Tab 1: EQ Faders
    if (eqTight)
    {
        eqTight->setTitle(isEn ? "HPF TIGHT (100-140 Hz)" : GUITARFIX_STR("HPF TIGHT (100–140 Гц)"));
        eqTight->setSubtitle(isEn ? "Variable subsonic low-cut 100-140 Hz" : GUITARFIX_STR("Фильтр чистоты низа 100–140 Гц"));
    }
    if (eqBody)
    {
        eqBody->setTitle(isEn ? "BODY WARMTH (250 Hz)" : GUITARFIX_STR("ТЕПЛОТА ДЕРЕВА (250 Гц)"));
        eqBody->setSubtitle(isEn ? "Wood resonance & lower bout body +0..+4dB" : GUITARFIX_STR("Бархатная глубина деки 250 Гц (+0..+4 дБ)"));
    }
    if (eqBox)
    {
        eqBox->setTitle(isEn ? "BOX DIP (450 Hz)" : GUITARFIX_STR("ДЕ-БОКС (450 Гц)"));
        eqBox->setSubtitle(isEn ? "Cardboard & nasal box dip -0..-4dB" : GUITARFIX_STR("Вырез картонного гула 450 Гц (-0..-4 дБ)"));
    }
    if (eqBite)
    {
        eqBite->setTitle(isEn ? "BITE / ATTACK (2.8 kHz)" : GUITARFIX_STR("АТАКА / СРЕЗ (2.8 кГц)"));
        eqBite->setSubtitle(isEn ? "Pick contact & singing bite +0..+4dB" : GUITARFIX_STR("Щелчок медиатора и читаемость (+0..+4 дБ)"));
    }
    if (eqSparkle)
    {
        eqSparkle->setTitle(isEn ? "SPARKLE / AIR (11 kHz)" : GUITARFIX_STR("ИСКРИСТОСТЬ (11 кГц)"));
        eqSparkle->setSubtitle(isEn ? "Silvery bell chime & air shelf +0..+4dB" : GUITARFIX_STR("Серебряный колокольный верх 11 кГц"));
    }

    // Tab 2: COMP Faders & InfoCard
    if (compInfo)
    {
        compInfo->clearEntries();
        compInfo->addEntry("OPTO-CELL:", Colors::neonCyan,
            isEn ? "Emulates Teletronix LA-2A / Tube-Tech CL1B optical photocell with natural two-stage release curve."
                 : GUITARFIX_STR("Эмуляция оптической ячейки Teletronix LA-2A / Tube-Tech CL1B со студийной двухкаскадной кривой."));
        compInfo->addEntry("TARGET GR:", Colors::accentAmber,
            isEn ? "Optimum compression depth 3-5 dB glues strummed chords and smooths pick dynamics seamlessly."
                 : GUITARFIX_STR("Оптимальный прижим 3–5 дБ склеивает чес аккордов и полирует динамику медиатора без сплющивания."));
        compInfo->addEntry("AUTO-MAKEUP:", Colors::accentGreen,
            isEn ? "Automatic level-matching ensures your guitar never drops in perceived loudness when compressed."
                 : GUITARFIX_STR("Автоматическая компенсация гейна удерживает воспринимаемую громкость гитары на одном уровне."));
        compInfo->setFooterText(
            isEn ? "INCREASE DENSITY FOR THICK STUDIO GLUE; USE FAST RELEASE FOR SPEEDY FUNK STRUMMING."
                 : GUITARFIX_STR("ПРИБАВЛЯЙТЕ ПЛОТНОСТЬ ДЛЯ СТУДИЙНОЙ СКЛЕЙКИ; БЫСТРЫЙ СУСТЕЙН ДЛЯ СКОРОСТНОГО ФАНКОВОГО ЧЕСА."));
    }

    if (compDensity)
    {
        compDensity->setTitle(isEn ? "DENSITY" : GUITARFIX_STR("ПЛОТНОСТЬ"));
        compDensity->setSubtitle(isEn ? "Opto compression depth & leveling (0% - 100%)"
                                      : GUITARFIX_STR("Степень оптической компрессии (0% — 100%)"));
    }

    if (compRelease)
    {
        compRelease->setTitle(isEn ? "RELEASE" : GUITARFIX_STR("СУСТЕЙН"));
        compRelease->setSubtitle(isEn ? "Optical recovery time (80 - 160 ms)"
                                      : GUITARFIX_STR("Время восстановления опто-ячейки (80 — 160 мс)"));
    }
}

void CleanCrunchView::updateMetering()
{
    outputCard.setLevels(processor.getOutputPeakL(), processor.getOutputPeakR());

    // Inter-Plugin Sync Hub Check (30 Hz)
    auto& syncHub = AsanovSound::CleanCrunchSyncHub::getInstance();
    if (syncHub.hasUpdate(lastCheckedHubEpoch))
    {
        if (syncHub.getLastSenderId() != processor.getInstanceId())
        {
            auto state = syncHub.getState();
            processor.applyCleanCrunchSyncedState(state);
        }
    }

    if (currentTab == 0) // START
    {
        visualizer.pushSample(processor.getWaveSample());

        if (trackModeCard)
        {
            if (auto* param = processor.getAPVTS().getRawParameterValue("clean_mode_index"))
            {
                int mode = (int)param->load();
                if (trackModeCard->getTrackMode() != mode)
                    trackModeCard->setTrackMode(mode, false);
            }
        }
        if (toneRigCard)
        {
            if (auto* param = processor.getAPVTS().getRawParameterValue("clean_preset_index"))
            {
                int preset = (int)param->load();
                if (toneRigCard->getPreset() != preset)
                    toneRigCard->setPreset(preset, false);
            }
            bool ampOn = processor.isAmpSimOn(GuitarFixAudioProcessor::GuitarMode::CleanCrunch);
            if (toneRigCard->isAmpSimEnabled() != ampOn)
                toneRigCard->setAmpSimEnabled(ampOn);
        }
    }
    else if (currentTab == 1) // SIDECHAIN
    {
        visualizer.updateSidechain(processor.isCleanSnareConnected(), processor.getCleanSnareDuckerGR(), processor.getWaveSample());
    }
    else if (currentTab == 2) // EQ
    {
        syncVisualizerEQ();
    }
}

void CleanCrunchView::paint(juce::Graphics& g)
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

void CleanCrunchView::resized()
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

    if (currentTab == 0) // TAB 0: START (trackModeCard + toneRigCard)
    {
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
    else if (currentTab == 2) // TAB 2: EQ (4 Bands)
    {
        const int faderW = 160;
        const int eqSpacing = 18;
        const int totalW = 4 * faderW + 3 * eqSpacing;
        const int startX = marginX + std::max(0, (totalAvailableW - totalW) / 2);

        if (eqTight)   eqTight->setBounds(0, 0, 0, 0);
        if (eqBody)    eqBody->setBounds(startX + 0 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        if (eqBox)     eqBox->setBounds(startX + 1 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        if (eqBite)    eqBite->setBounds(startX + 2 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        if (eqSparkle) eqSparkle->setBounds(startX + 3 * (faderW + eqSpacing), cardsY, faderW, cardsH);
    }
}

} // namespace GuitarFixUI
