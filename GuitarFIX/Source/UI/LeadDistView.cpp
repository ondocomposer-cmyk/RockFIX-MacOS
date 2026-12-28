#include "LeadDistView.h"
#include "../PluginProcessor.h"
#include "../Common/Localization.h"

namespace GuitarFixUI
{

LeadDistView::LeadDistView(GuitarFixAudioProcessor& proc)
    : processor(proc)
{
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);

    // Universal Master Output Card (130px) pinned to the right
    outputCard.attachToParameter(processor.getAPVTS(), "output_gain");
    addAndMakeVisible(outputCard);

    createStartComponents();
    createEqComponents();

    setTab(0);
    setLanguage(AsanovSound::Localization::isEnglish() ? 1 : 0);
}

LeadDistView::~LeadDistView()
{
    visualizer.onEQNodeDragged = nullptr;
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
    eqAggression.reset();
    eqBright.reset();
}

void LeadDistView::createStartComponents()
{
    // 1. Role Card (ПОЗИЦИЯ СОЛО ГИТАРЫ ОТНОСИТЕЛЬНО ВОКАЛА)
    roleCard = std::make_unique<LeadDistVocalRoleCard>();
    roleCard->onVocalModeChanged = [this](int modeIndex)
    {
        if (auto* param = processor.getAPVTS().getParameter("lead_dist_vocal_mode"))
            param->setValueNotifyingHost(param->convertTo0to1((float)modeIndex));
    };

    if (auto* param = processor.getAPVTS().getRawParameterValue("lead_dist_vocal_mode"))
        roleCard->setVocalMode((int)param->load(), false);

    addChildComponent(*roleCard);

    // 2. Tone Rig Card (ТЕМБР ЭЛЕКТРОГИТАРЫ (СЕТАП ПРЕАМПОВ И МИКРОФОНОВ))
    toneRigCard = std::make_unique<LeadDistToneRigCard>();
    toneRigCard->onPresetChanged = [this](int presetIndex)
    {
        if (auto* param = processor.getAPVTS().getParameter("lead_dist_preset"))
            param->setValueNotifyingHost(param->convertTo0to1((float)presetIndex));
    };
    toneRigCard->onAmpSimToggled = [this](bool enabled)
    {
        processor.setAmpSimOn(GuitarFixAudioProcessor::GuitarMode::LeadDist, enabled);
    };
    toneRigCard->onSourceModeChanged = [this](int mode) {
        processor.setSourceMode(GuitarFixAudioProcessor::GuitarMode::LeadDist, mode);
    };
    toneRigCard->setSourceMode(processor.getSourceMode(GuitarFixAudioProcessor::GuitarMode::LeadDist));

    if (auto* param = processor.getAPVTS().getRawParameterValue("lead_dist_preset"))
        toneRigCard->setPreset((int)param->load(), false);

    addChildComponent(*toneRigCard);

    // 3. Space & Delay Card (ПРОСТРАНСТВО И ДИЛЭЙ)
    delayCard = std::make_unique<LeadCleanDelayCardComponent>(Colors::neonCyan);
    delayCard->setReverbBadge("PLATE");
    delayCard->attachToParameters(processor.getAPVTS(),
                                  "lead_dist_delay_enable",
                                  "lead_dist_space_delay",
                                  "lead_dist_reverb_enable",
                                  "lead_dist_space_duck");
    addChildComponent(*delayCard);
}

void LeadDistView::createEqComponents()
{
    const bool isEn = (currentLanguage == 1);

    // 1. LOW CUT (Fixed at 120 Hz under the hood)
    eqHpf = std::make_unique<FaderCardComponent>(
        isEn ? "LOW CUT" : GUITARFIX_STR("LOW CUT"),
        isEn ? "Fixed HPF 120 Hz" : GUITARFIX_STR("Фиксированный срез низа 120 Гц"),
        Colors::accentAmber);
    eqHpf->attachToParameter(processor.getAPVTS(), "lead_dist_eq_hpf");
    eqHpf->setVisible(false);

    // 2. BODY / WARMTH (320 Hz, 0..+4.0 dB)
    eqBody = std::make_unique<FaderCardComponent>(
        isEn ? "BODY (320 Hz)" : GUITARFIX_STR("ТЕЛО (320 Гц)"),
        isEn ? "Single-note fatness" : GUITARFIX_STR("Плотность нот соло"),
        Colors::accentOrange);
    eqBody->attachToParameter(processor.getAPVTS(), "lead_dist_eq_body");
    eqBody->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqBody);

    // 3. AGGRESSION / BITE (2.5 kHz, 0..+4.0 dB)
    eqAggression = std::make_unique<FaderCardComponent>(
        isEn ? "BITE (2.5 kHz)" : GUITARFIX_STR("РЫК (2.5 кГц)"),
        isEn ? "Lead string bite" : GUITARFIX_STR("Пробивная атака"),
        Colors::neonCyan);
    eqAggression->attachToParameter(processor.getAPVTS(), "lead_dist_eq_aggression");
    eqAggression->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqAggression);

    // 4. BRIGHT / CUT (5.5 kHz, 0..+4.5 dB)
    eqBright = std::make_unique<FaderCardComponent>(
        isEn ? "AIR (5.5 kHz)" : GUITARFIX_STR("ВОЗДУХ (5.5 кГц)"),
        isEn ? "Harmonic shimmer" : GUITARFIX_STR("Шелковистый блеск"),
        Colors::accentCyan);
    eqBright->attachToParameter(processor.getAPVTS(), "lead_dist_eq_bright");
    eqBright->getSlider().onValueChange = [this]() { syncVisualizerEQ(); };
    addChildComponent(*eqBright);

    // Configure Visualizer EQ curve bands (matching LeadDistEqualizerDSP: 320 Hz, 2.5 kHz, 5.5 kHz + 120 Hz HPF / 10.5 kHz LPF)
    visualizer.setEQBands({
        { 320.0f,  0.0f, Colors::accentOrange, "320 Hz" },
        { 2500.0f, 0.0f, Colors::neonCyan,     "2.5 kHz" },
        { 5500.0f, 0.0f, Colors::accentCyan,   "5.5 kHz" }
    });
    visualizer.setLowCutFreq(120.0f);
    visualizer.setHighCutFreq(10500.0f);

    visualizer.onEQNodeDragged = [this](int bandIndex, float gainDb)
    {
        if (bandIndex == 0 && eqBody)
            eqBody->getSlider().setValue(std::clamp(gainDb, 0.0f, 4.0f), juce::sendNotificationSync);
        else if (bandIndex == 1 && eqAggression)
            eqAggression->getSlider().setValue(std::clamp(gainDb, 0.0f, 4.0f), juce::sendNotificationSync);
        else if (bandIndex == 2 && eqBright)
            eqBright->getSlider().setValue(std::clamp(gainDb, 0.0f, 4.5f), juce::sendNotificationSync);
    };

    syncVisualizerEQ();
}

void LeadDistView::syncVisualizerEQ()
{
    if (eqBody && eqAggression && eqBright)
    {
        visualizer.setLowCutFreq(120.0f);
        visualizer.setHighCutFreq(10500.0f);

        // 1. BODY / WARMTH (320 Hz, 0..+4.0 dB)
        float bodyGain = (float)eqBody->getSlider().getValue();
        visualizer.updateEQBandGain(0, bodyGain);

        // 2. AGGRESSION / BITE (2.5 kHz, 0..+4.0 dB)
        float aggGain = (float)eqAggression->getSlider().getValue();
        visualizer.updateEQBandGain(1, aggGain);

        // 3. BRIGHT / CUT (5.5 kHz, 0..+4.5 dB)
        float brightGain = (float)eqBright->getSlider().getValue();
        visualizer.updateEQBandGain(2, brightGain);
    }
}

void LeadDistView::setTab(int tabIndex)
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

void LeadDistView::updateBannerText()
{
    const bool isEn = (currentLanguage == 1);

    if (currentTab == 0)
    {
        banner.setTitle(isEn ? "TRACK CONFIGURATION, STUDIO PANNING & SPATIAL EFFECTS"
                             : GUITARFIX_STR("КОНФИГУРАЦИЯ ТРЕКА, СТУДИЙНАЯ ПАНОРАМА, ПРОСТРАНСТВЕННЫЕ ЭФФЕКТЫ"));
    }
    else if (currentTab == 1)
    {
        banner.setTitle(isEn ? "3-BAND SURGICAL LEAD DISTORTION EQUALIZER"
                             : GUITARFIX_STR("3-ПОЛОСНЫЙ ХИРУРГИЧЕСКИЙ ЭКВАЛАЙЗЕР ЛИД ДИСТОРШН"));
    }
}

void LeadDistView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    updateBannerText();
    visualizer.setLanguage(langIndex);

    if (roleCard) roleCard->setLanguage(langIndex);
    if (toneRigCard) toneRigCard->setLanguage(langIndex);
    if (delayCard) delayCard->setLanguage(langIndex);

    const bool isEn = (currentLanguage == 1);
    if (eqHpf)
    {
        eqHpf->setTitle(isEn ? "LOW CUT" : GUITARFIX_STR("LOW CUT"));
        eqHpf->setSubtitle(isEn ? "Fixed HPF 120 Hz" : GUITARFIX_STR("Фиксированный срез низа 120 Гц"));
    }
    if (eqBody)
    {
        eqBody->setTitle(isEn ? "BODY (320 Hz)" : GUITARFIX_STR("ТЕЛО (320 Гц)"));
        eqBody->setSubtitle(isEn ? "Single-note fatness" : GUITARFIX_STR("Плотность нот соло"));
    }
    if (eqAggression)
    {
        eqAggression->setTitle(isEn ? "BITE (2.5 kHz)" : GUITARFIX_STR("РЫК (2.5 кГц)"));
        eqAggression->setSubtitle(isEn ? "Lead string bite" : GUITARFIX_STR("Пробивная атака"));
    }
    if (eqBright)
    {
        eqBright->setTitle(isEn ? "AIR (5.5 kHz)" : GUITARFIX_STR("ВОЗДУХ (5.5 кГц)"));
        eqBright->setSubtitle(isEn ? "Harmonic shimmer" : GUITARFIX_STR("Шелковистый блеск"));
    }

    repaint();
}

void LeadDistView::updateMetering()
{
    // Update Master Output Card levels
    outputCard.setLevels(processor.getOutputPeakL(), processor.getOutputPeakR());

    // 1. Inter-Plugin Shared Memory Sync Hub polling
    auto& syncHub = AsanovSound::LeadDistSyncHub::getInstance();
    uint32_t curEpoch = syncHub.getSyncEpoch();
    if (curEpoch != lastLocalSyncEpoch)
    {
        lastLocalSyncEpoch = curEpoch;
        if (syncHub.getLastSenderId() != processor.getInstanceId())
        {
            auto state = syncHub.getState();
            processor.applyLeadDistSyncedState(state);
        }
    }

    // 2. Active Tab Visualizer and UI elements
    if (currentTab == 0) // START
    {
        visualizer.pushSample(processor.getWaveSample());

        if (roleCard)
        {
            if (auto* param = processor.getAPVTS().getRawParameterValue("lead_dist_vocal_mode"))
            {
                int mode = (int)param->load();
                if (roleCard->getVocalMode() != mode)
                    roleCard->setVocalMode(mode, false);
            }
        }
        if (toneRigCard)
        {
            if (auto* param = processor.getAPVTS().getRawParameterValue("lead_dist_preset"))
            {
                int pIdx = (int)param->load();
                if (toneRigCard->getPreset() != pIdx)
                    toneRigCard->setPreset(pIdx, false);
            }
            bool ampOn = processor.isAmpSimOn(GuitarFixAudioProcessor::GuitarMode::LeadDist);
            if (toneRigCard->isAmpSimEnabled() != ampOn)
                toneRigCard->setAmpSimEnabled(ampOn);
        }
    }
    else if (currentTab == 1) // EQ
    {
        syncVisualizerEQ();
    }
}

void LeadDistView::paint(juce::Graphics& g)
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

void LeadDistView::resized()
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
    if (eqAggression) eqAggression->setVisible(false);
    if (eqBright) eqBright->setVisible(false);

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
    else if (currentTab == 1) // EQ (3 Fader Cards centered)
    {
        const int gap = 16;
        const int cardW = 160;
        const int totalW = 3 * cardW + 2 * gap;
        const int startX = marginX + std::max(0, (availableW - totalW) / 2);

        if (eqHpf) eqHpf->setBounds(0, 0, 0, 0);

        if (eqBody)
        {
            eqBody->setBounds(startX + 0 * (cardW + gap), cardsY, cardW, cardsH);
            eqBody->setVisible(true);
        }
        if (eqAggression)
        {
            eqAggression->setBounds(startX + 1 * (cardW + gap), cardsY, cardW, cardsH);
            eqAggression->setVisible(true);
        }
        if (eqBright)
        {
            eqBright->setBounds(startX + 2 * (cardW + gap), cardsY, cardW, cardsH);
            eqBright->setVisible(true);
        }
    }
}

} // namespace GuitarFixUI
