#include "LeadCleanCrunchView.h"
#include "../PluginProcessor.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

LeadCleanCrunchView::LeadCleanCrunchView(GuitarFixAudioProcessor& proc)
    : processor(proc)
{
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);

    // Universal Master Output Card (130px) pinned to the right
    outputCard.attachToParameter(processor.getAPVTS(), "output_gain");
    addAndMakeVisible(outputCard);

    createStartComponents();
    createEqComponents();
    createCompComponents();

    setTab(0);
    setLanguage(AsanovSound::Localization::isEnglish() ? 1 : 0);
}

LeadCleanCrunchView::~LeadCleanCrunchView()
{
    visualizer.stopTimer();
    outputCard.stopTimer();

    if (roleCard)
        roleCard->onVocalModeChanged = nullptr;

    if (toneRigCard)
    {
        toneRigCard->onPresetChanged = nullptr;
        toneRigCard->onAmpSimToggled = nullptr;
        toneRigCard->onSourceModeChanged = nullptr;
    }

    roleCard.reset();
    toneRigCard.reset();
    delayCard.reset();
    eqHpf.reset();
    eqBody.reset();
    eqNose.reset();
    eqSing.reset();
    eqSilk.reset();
    compSustain.reset();
    compRelease.reset();
    compInfoCard.reset();
}

void LeadCleanCrunchView::createStartComponents()
{
    roleCard = std::make_unique<LeadCleanVocalRoleCard>();

    roleCard->onVocalModeChanged = [this](int modeIndex)
    {
        if (auto* param = processor.getAPVTS().getParameter("lead_clean_vocal_mode"))
            param->setValueNotifyingHost(param->convertTo0to1((float)modeIndex));
    };

    if (auto* param = processor.getAPVTS().getRawParameterValue("lead_clean_vocal_mode"))
        roleCard->setVocalMode((int)param->load(), false);

    addChildComponent(*roleCard);

    toneRigCard = std::make_unique<LeadCleanToneRigCard>();

    toneRigCard->onPresetChanged = [this](int presetIndex)
    {
        if (auto* param = processor.getAPVTS().getParameter("lead_clean_preset_idx"))
            param->setValueNotifyingHost(param->convertTo0to1((float)presetIndex));
    };
    toneRigCard->onAmpSimToggled = [this](bool enabled)
    {
        processor.setAmpSimOn(GuitarFixAudioProcessor::GuitarMode::LeadCleanCrunch, enabled);
    };
    toneRigCard->onSourceModeChanged = [this](int mode) {
        processor.setSourceMode(GuitarFixAudioProcessor::GuitarMode::LeadCleanCrunch, mode);
    };
    toneRigCard->setSourceMode(processor.getSourceMode(GuitarFixAudioProcessor::GuitarMode::LeadCleanCrunch));

    if (auto* param = processor.getAPVTS().getRawParameterValue("lead_clean_preset_idx"))
        toneRigCard->setPreset((int)param->load(), false);

    addChildComponent(*toneRigCard);

    delayCard = std::make_unique<LeadCleanDelayCardComponent>(Colors::neonCyan);
    delayCard->attachToParameters(processor.getAPVTS(),
                                  "lead_clean_delay_enable",
                                  "lead_clean_delay_mix",
                                  "lead_clean_reverb_send",
                                  "lead_clean_space_duck");
    addChildComponent(*delayCard);
}

void LeadCleanCrunchView::createEqComponents()
{
    const bool isEn = (currentLanguage == 1);

    // 1. LOW CUT (Fixed at 120 Hz under the hood)
    eqHpf = std::make_unique<FaderCardComponent>(
        isEn ? "LOW CUT (120 Hz)" : GUITARFIX_STR("LOW CUT (120 Гц)"),
        isEn ? "Fixed sub low cut for solo clarity" : GUITARFIX_STR("Фиксированный срез саб-низа под соло"),
        Colors::accentAmber);
    eqHpf->attachToParameter(processor.getAPVTS(), "lead_clean_eq_hpf");
    eqHpf->setVisible(false);

    // 2. LEAD BODY (320 Hz, 0..+4.5 dB)
    eqBody = std::make_unique<FaderCardComponent>(
        isEn ? "LEAD BODY (320 Hz)" : GUITARFIX_STR("ТЕЛО СОЛО (320 Гц)"),
        isEn ? "Fat single-note warmth" : GUITARFIX_STR("Плотность одиночных нот"),
        Colors::accentOrange);
    eqBody->attachToParameter(processor.getAPVTS(), "lead_clean_eq_body");
    eqBody->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqBody);

    // 3. NOSE CUT (650 Hz, 0..-4.0 dB)
    eqNose = std::make_unique<FaderCardComponent>(
        isEn ? "NOSE CUT (650 Hz)" : GUITARFIX_STR("ДЕ-НОУЗ (650 Гц)"),
        isEn ? "Cab boxiness cut" : GUITARFIX_STR("Вырез гнусавого гула"),
        Colors::accentPurple);
    eqNose->attachToParameter(processor.getAPVTS(), "lead_clean_eq_nose");
    eqNose->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqNose);

    // 4. VOCAL SING (1.8 kHz, 0..+4.0 dB)
    eqSing = std::make_unique<FaderCardComponent>(
        isEn ? "VOCAL SING (1.8 kHz)" : GUITARFIX_STR("ВОКАЛЬНЫЙ СИНГ (1.8 кГц)"),
        isEn ? "Singing formant bite" : GUITARFIX_STR("Певучая вокальная форманта"),
        Colors::accentCyan);
    eqSing->attachToParameter(processor.getAPVTS(), "lead_clean_eq_sing");
    eqSing->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqSing);

    // 5. AIR / SILK (8.5 kHz, 0..+3.5 dB)
    eqSilk = std::make_unique<FaderCardComponent>(
        isEn ? "AIR / SILK (8.5 kHz)" : GUITARFIX_STR("ШЕЛК / ВОЗДУХ (8.5 кГц)"),
        isEn ? "Smooth top without fizz" : GUITARFIX_STR("Шелковый верх без песка"),
        Colors::neonCyan);
    eqSilk->attachToParameter(processor.getAPVTS(), "lead_clean_eq_silk");
    eqSilk->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqSilk);

    // Setup 4 EQ Visualizer Nodes (320 Hz, 650 Hz, 1.8 kHz, 8.5 kHz) - Low Cut is fixed at 120 Hz under the hood
    std::vector<EQBandNode> bands = {
        { 320.0f,  0.0f, Colors::accentOrange, "320 Hz" },
        { 650.0f,  0.0f, Colors::accentPurple, "650 Hz" },
        { 1800.0f, 0.0f, Colors::accentCyan,   "1.8 kHz" },
        { 8500.0f, 0.0f, Colors::neonCyan,     "8.5 kHz" }
    };
    visualizer.setEQBands(bands);
    visualizer.setLowCutFreq(120.0f);
}

void LeadCleanCrunchView::createCompComponents()
{
    const bool isEn = (currentLanguage == 1);

    // 1. SUSTAIN PUMP (0..100%, drives GR up to -8 dB)
    compSustain = std::make_unique<FaderCardComponent>(
        isEn ? "SUSTAIN PUMP" : GUITARFIX_STR("НАКАЧКА СУСТЕЙНА"),
        isEn ? "Sustain leveling (0..-8 dB GR)" : GUITARFIX_STR("Сжатие и сустейн нот"),
        Colors::accentAmber);
    compSustain->attachToParameter(processor.getAPVTS(), "lead_clean_comp_sustain");
    addChildComponent(*compSustain);

    // 2. RELEASE / TAIL (140..450 ms)
    compRelease = std::make_unique<FaderCardComponent>(
        isEn ? "RELEASE / TAIL" : GUITARFIX_STR("СУСТЕЙН / ХВОСТ"),
        isEn ? "Decay time (140–450 ms)" : GUITARFIX_STR("Плавность спада ноты"),
        Colors::accentGreen);
    compRelease->attachToParameter(processor.getAPVTS(), "lead_clean_comp_release");
    addChildComponent(*compRelease);

    // Info Card for Solo Opto Compressor
    class SoloOptoInfoCard : public juce::Component
    {
    public:
        int lang = 0;
        void paint(juce::Graphics& g) override
        {
            auto bounds = getLocalBounds().toFloat().reduced(0.5f);
            const float corner = 8.0f;
            const bool isEn = (lang == 1);

            juce::ColourGradient grad(juce::Colour(0xff181d28), bounds.getX(), bounds.getY(),
                                      juce::Colour(0xff0f121a), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill(grad);
            g.fillRoundedRectangle(bounds, corner);

            g.setColour(juce::Colour(0xff273341));
            g.drawRoundedRectangle(bounds, corner, 1.0f);

            // Accent bar
            g.setColour(Colors::accentAmber);
            g.fillRoundedRectangle(bounds.getX() + 40.0f, bounds.getY() + 14.0f, bounds.getWidth() - 80.0f, 3.0f, 1.5f);

            auto textRect = bounds.reduced(18.0f, 26.0f);

            auto drawSection = [&](const juce::String& title, const juce::String& desc, juce::Colour col)
            {
                auto row = textRect.removeFromTop(44.0f);
                g.setFont(getUnifiedFont(12.0f, true));
                g.setColour(col);
                g.drawText(title, row.removeFromTop(18.0f).toNearestInt(), juce::Justification::left);

                g.setFont(getUnifiedFont(10.5f, false));
                g.setColour(Colors::mintWhite.withAlpha(0.85f));
                g.drawFittedText(desc, row.toNearestInt(), juce::Justification::left, 2, 0.7f);
                textRect.removeFromTop(8.0f);
            };

            drawSection(
                isEn ? "OPTO-LEVELER (LA-2A / CL1B):" : GUITARFIX_STR("OPTO-LEVELER (LA-2A / CL1B):"),
                isEn ? "Smooth 4.0 dB soft-knee optical cell preserves attack & inflates note sustain."
                     : GUITARFIX_STR("Мягкое колено 4.0 дБ сохраняет артикуляцию бенда и надувает сустейн."),
                Colors::accentCyan);

            drawSection(
                isEn ? "SUSTAIN PUMP & AUTO-MAKEUP:" : GUITARFIX_STR("SUSTAIN PUMP И AUTO-MAKEUP:"),
                isEn ? "Drives up to -8 dB GR while automatically pulling quiet notes up into the mix."
                     : GUITARFIX_STR("Сжатие до -8 дБ с автоматической подтяжкой тихих нот и флажолетов."),
                Colors::accentAmber);

            drawSection(
                isEn ? "ZERO SNARE DUCKING:" : GUITARFIX_STR("БЕЗ ДАКИНГА ОТ СНЕЙРА:"),
                isEn ? "Snare collision ducker is bypassed so guitar solos float over the drums without volume dips."
                     : GUITARFIX_STR("Сайдчейн-дакер от рабочего отключен — соло парит над миксом без провалов."),
                Colors::accentGreen);

            // Tip at bottom
            g.setFont(getUnifiedFont(11.0f, true));
            g.setColour(Colors::accentAmber);
            g.drawFittedText(isEn ? "INCREASE SUSTAIN PUMP FOR SINGING BLUES & ROCK SOLOS."
                                  : GUITARFIX_STR("ПРИБАВЛЯЙТЕ НАКАЧКУ СУСТЕЙНА ДЛЯ ПЕВУЧИХ РОК И БЛЮЗ-СОЛО."),
                             textRect.removeFromBottom(28.0f).toNearestInt(), juce::Justification::centred, 2, 0.7f);
        }
    };

    compInfoCard = std::make_unique<SoloOptoInfoCard>();
    addChildComponent(*compInfoCard);
}

void LeadCleanCrunchView::syncVisualizerEQ()
{
    if (eqBody && eqNose && eqSing && eqSilk)
    {
        visualizer.setLowCutFreq(120.0f);

        // 1. LEAD BODY (320 Hz, 0..+4.5 dB)
        float bodyPct = (float)eqBody->getSlider().getValue();
        float gainBody = +(bodyPct * 0.01f) * 4.5f;
        visualizer.updateEQBandGain(0, gainBody);

        // 2. NOSE CUT (650 Hz, 0..-4.0 dB)
        float nosePct = (float)eqNose->getSlider().getValue();
        float gainNose = -(nosePct * 0.01f) * 4.0f;
        visualizer.updateEQBandGain(1, gainNose);

        // 3. VOCAL SING (1.8 kHz, 0..+4.0 dB)
        float singPct = (float)eqSing->getSlider().getValue();
        float gainSing = +(singPct * 0.01f) * 4.0f;
        visualizer.updateEQBandGain(2, gainSing);

        // 4. AIR / SILK (8.5 kHz, 0..+3.5 dB)
        float silkPct = (float)eqSilk->getSlider().getValue();
        float gainSilk = +(silkPct * 0.01f) * 3.5f;
        visualizer.updateEQBandGain(3, gainSilk);
    }
}

void LeadCleanCrunchView::setTab(int tabIndex)
{
    currentTab = std::clamp(tabIndex, 0, 1);

    updateBannerText();

    if (currentTab == 0) // START: Waveform
    {
        visualizer.setMode(VisualizerMode::Waveform);
    }
    else if (currentTab == 1) // EQ: Equalizer curve
    {
        visualizer.setMode(VisualizerMode::Equalizer);
        syncVisualizerEQ();
    }

    resized();
    repaint();
}

void LeadCleanCrunchView::updateBannerText()
{
    const bool isEn = (currentLanguage == 1);

    if (currentTab == 0)
    {
        banner.setTitle(isEn ? "TRACK CONFIGURATION, STUDIO PANNING & SPATIAL EFFECTS"
                             : GUITARFIX_STR("КОНФИГУРАЦИЯ ТРЕКА, СТУДИЙНАЯ ПАНОРАМА, ПРОСТРАНСТВЕННЫЕ ЭФФЕКТЫ"));
    }
    else if (currentTab == 1)
    {
        banner.setTitle(isEn ? "5-BAND SURGICAL LEAD CLEAN / CRUNCH EQUALIZER"
                             : GUITARFIX_STR("5-ПОЛОСНЫЙ ХИРУРГИЧЕСКИЙ ЭКВАЛАЙЗЕР ЧИСТЫЙ / КРАНЧ ЛИД"));
    }
}

void LeadCleanCrunchView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    updateBannerText();
    visualizer.setLanguage(langIndex);

    if (roleCard)
        roleCard->setLanguage(langIndex);
    if (toneRigCard)
        toneRigCard->setLanguage(langIndex);
    if (delayCard)
        delayCard->setLanguage(langIndex);

    const bool isEn = (langIndex == 1);

    if (eqHpf)
    {
        eqHpf->setTitle(isEn ? "LOW CUT (120–170 Hz)" : GUITARFIX_STR("LOW CUT (120–170 Гц)"));
        eqHpf->setSubtitle(isEn ? "Sub low cut for solo clarity" : GUITARFIX_STR("Срез саб-низа под соло"));
    }
    if (eqBody)
    {
        eqBody->setTitle(isEn ? "LEAD BODY (320 Hz)" : GUITARFIX_STR("ТЕЛО СОЛО (320 Гц)"));
        eqBody->setSubtitle(isEn ? "Fat single-note warmth" : GUITARFIX_STR("Плотность одиночных нот"));
    }
    if (eqNose)
    {
        eqNose->setTitle(isEn ? "NOSE CUT (650 Hz)" : GUITARFIX_STR("ДЕ-НОУЗ (650 Гц)"));
        eqNose->setSubtitle(isEn ? "Cab boxiness cut" : GUITARFIX_STR("Вырез гнусавого гула"));
    }
    if (eqSing)
    {
        eqSing->setTitle(isEn ? "VOCAL SING (1.8 kHz)" : GUITARFIX_STR("ВОКАЛЬНЫЙ СИНГ (1.8 кГц)"));
        eqSing->setSubtitle(isEn ? "Singing formant bite" : GUITARFIX_STR("Певучая вокальная форманта"));
    }
    if (eqSilk)
    {
        eqSilk->setTitle(isEn ? "AIR / SILK (8.5 kHz)" : GUITARFIX_STR("ШЕЛК / ВОЗДУХ (8.5 кГц)"));
        eqSilk->setSubtitle(isEn ? "Smooth top without fizz" : GUITARFIX_STR("Шелковый верх без песка"));
    }

    if (compSustain)
    {
        compSustain->setTitle(isEn ? "SUSTAIN PUMP" : GUITARFIX_STR("НАКАЧКА СУСТЕЙНА"));
        compSustain->setSubtitle(isEn ? "Sustain leveling (0..-8 dB GR)" : GUITARFIX_STR("Сжатие и сустейн нот"));
    }
    if (compRelease)
    {
        compRelease->setTitle(isEn ? "RELEASE / TAIL" : GUITARFIX_STR("СУСТЕЙН / ХВОСТ"));
        compRelease->setSubtitle(isEn ? "Decay time (140–450 ms)" : GUITARFIX_STR("Плавность спада ноты"));
    }

    if (compInfoCard)
    {
        auto* card = dynamic_cast<juce::Component*>(compInfoCard.get());
        if (card != nullptr)
        {
            // Trigger repaint on lang change
            struct InfoCardAccessor : public juce::Component { int lang; };
            reinterpret_cast<InfoCardAccessor*>(card)->lang = langIndex;
            card->repaint();
        }
    }

    if (delayCard)
        delayCard->setLanguage(langIndex);

    repaint();
}

void LeadCleanCrunchView::updateMetering()
{
    // Update Master Output Card levels
    outputCard.setLevels(processor.getOutputPeakL(), processor.getOutputPeakR());

    // 1. Inter-Plugin Shared Memory Sync Hub polling
    auto& syncHub = AsanovSound::LeadCleanCrunchSyncHub::getInstance();
    if (syncHub.hasUpdate(lastLocalSyncEpoch))
    {
        if (syncHub.getLastSenderId() != processor.getInstanceId())
        {
            auto state = syncHub.getState();
            processor.applyLeadCleanCrunchSyncedState(state);
        }
    }

    // 2. Active Tab Visualizer and UI elements
    if (currentTab == 0) // START
    {
        visualizer.pushSample(processor.getWaveSample());

        if (roleCard)
        {
            if (auto* param = processor.getAPVTS().getRawParameterValue("lead_clean_vocal_mode"))
            {
                int mode = (int)param->load();
                if (roleCard->getVocalMode() != mode)
                    roleCard->setVocalMode(mode, false);
            }
        }
        if (toneRigCard)
        {
            if (auto* param = processor.getAPVTS().getRawParameterValue("lead_clean_preset_idx"))
            {
                int pIdx = (int)param->load();
                if (toneRigCard->getPreset() != pIdx)
                    toneRigCard->setPreset(pIdx, false);
            }
            bool ampOn = processor.isAmpSimOn(GuitarFixAudioProcessor::GuitarMode::LeadCleanCrunch);
            if (toneRigCard->isAmpSimEnabled() != ampOn)
                toneRigCard->setAmpSimEnabled(ampOn);
        }
    }
    else if (currentTab == 1) // EQ
    {
        syncVisualizerEQ();
    }
}

void LeadCleanCrunchView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg(Colors::bgTop, bounds.getCentreX(), bounds.getY(),
                            Colors::bgBottom, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();

    // Etched decorative accent lines in bottom right corner
    const float cx = bounds.getRight();
    const float cy = bounds.getBottom();
    for (int i = 0; i < 6; ++i)
    {
        float offset = (float)(i * 12 + 10);
        g.setColour(juce::Colour(0x0cffffff));
        g.drawLine(cx - offset - 80.0f, cy, cx, cy - offset - 80.0f, 1.0f);
    }
}

void LeadCleanCrunchView::resized()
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

    const int availableW = getWidth() - marginX * 2 - outputW - 14;

    // Hide all tab components first
    if (roleCard) roleCard->setVisible(false);
    if (toneRigCard) toneRigCard->setVisible(false);
    if (delayCard) delayCard->setVisible(false);
    if (eqHpf) eqHpf->setVisible(false);
    if (eqBody) eqBody->setVisible(false);
    if (eqNose) eqNose->setVisible(false);
    if (eqSing) eqSing->setVisible(false);
    if (eqSilk) eqSilk->setVisible(false);
    if (compSustain) compSustain->setVisible(false);
    if (compRelease) compRelease->setVisible(false);
    if (compInfoCard) compInfoCard->setVisible(false);

    if (currentTab == 0) // START (roleCard + toneRigCard + delayCard + outputCard)
    {
        const int gap = 14;
        const int delayCardW = 150;
        const int roleW = 300;
        const int rigW = availableW - delayCardW - roleW - gap * 2;

        int curX = marginX;
        if (roleCard)
        {
            roleCard->setBounds(curX, cardsY, roleW, cardsH);
            roleCard->setVisible(true);
            curX += roleW + gap;
        }

        if (toneRigCard)
        {
            toneRigCard->setBounds(curX, cardsY, rigW, cardsH);
            toneRigCard->setVisible(true);
            curX += rigW + gap;
        }

        if (delayCard)
        {
            delayCard->setBounds(curX, cardsY, delayCardW, cardsH);
            delayCard->setVisible(true);
        }
    }
    else if (currentTab == 1) // EQ (4 Fader Cards)
    {
        const int gap = 14;
        const int cardW = (availableW - gap * 3) / 4;

        if (eqHpf) eqHpf->setBounds(0, 0, 0, 0);
        if (eqBody)
        {
            eqBody->setBounds(marginX + 0 * (cardW + gap), cardsY, cardW, cardsH);
            eqBody->setVisible(true);
        }
        if (eqNose)
        {
            eqNose->setBounds(marginX + 1 * (cardW + gap), cardsY, cardW, cardsH);
            eqNose->setVisible(true);
        }
        if (eqSing)
        {
            eqSing->setBounds(marginX + 2 * (cardW + gap), cardsY, cardW, cardsH);
            eqSing->setVisible(true);
        }
        if (eqSilk)
        {
            eqSilk->setBounds(marginX + 3 * (cardW + gap), cardsY, cardW, cardsH);
            eqSilk->setVisible(true);
        }
    }
}

} // namespace GuitarFixUI
