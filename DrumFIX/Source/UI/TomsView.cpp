#include "TomsView.h"
#include "../PluginProcessor.h"
#include "../Common/InstanceRegistry.h"

namespace DrumFixUI
{

TomsView::TomsView(TomFix::TomFixAudioProcessor& proc)
    : processor(proc)
{
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);

    outputCard.attachToParameter(processor.getAPVTS(), "output_gain");
    outputCard.getSlider().onValueChange = [this]()
    {
        broadcastTomSync("output_gain", (float)outputCard.getSlider().getValue(), "");
    };
    addAndMakeVisible(outputCard);

    // --- START TAB (Tom Track Selection & Acoustic Stage Pan) ---
    startInfo = std::make_unique<InfoCardComponent>();
    startInfo->setTopAccentColor(Colors::accentYellow);
    startInfo->addEntry("TOMS", Colors::neonCyan,
                        DRUMFIX_STR("Выбор тома для индивидуальной настройки панорамы и резонанса, либо режим общей стерео дорожки."));
    startInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    addChildComponent(*startInfo);

    const juce::String tomLabels[5] = {
        DRUMFIX_STR("СТЕРЕО-ТРЕК (ВСЕ ТОМА)"),
        DRUMFIX_STR("МАЛЫЙ ТОМ 1 (RACK 1)"),
        DRUMFIX_STR("МАЛЫЙ ТОМ 2 (RACK 2)"),
        DRUMFIX_STR("НАПОЛЬНЫЙ ТОМ 1"),
        DRUMFIX_STR("НАПОЛЬНЫЙ ТОМ 2")
    };

    for (int i = 0; i < 5; ++i)
    {
        tomButtons[(size_t)i] = std::make_unique<juce::TextButton>(tomLabels[i]);
        tomButtons[(size_t)i]->setLookAndFeel(&tomBtnLaf);
        tomButtons[(size_t)i]->setClickingTogglesState(false);
        tomButtons[(size_t)i]->onClick = [this, i]()
        {
            setTomIndex(i, true);
        };
        addChildComponent(*tomButtons[(size_t)i]);
    }

    tomSyncButton = std::make_unique<juce::TextButton>();
    tomSyncButton->setLookAndFeel(&tomBtnLaf);
    tomSyncButton->setClickingTogglesState(false);
    tomSyncButton->onClick = [this]()
    {
        processor.setTomSyncEnabled(!processor.isTomSyncEnabled());
        updateSyncButtonText();
    };
    addChildComponent(*tomSyncButton);
    updateSyncButtonText();

    // --- GATE TAB (includes Gate + Resonance / De-Bleed) ---
    gateInfo = std::make_unique<InfoCardComponent>();
    gateInfo->setTopAccentColor(Colors::accentYellow);
    gateInfo->addEntry(DRUMFIX_STR("ПОРОГ"), Colors::accentOrange,
                       DRUMFIX_STR("задает порог срабатывания гейта: пропускает только акцентированные удары тома."));
    gateInfo->addEntry(DRUMFIX_STR("ОЧИСТКА ШУМА"), Colors::accentGreen,
                       DRUMFIX_STR("убирает паразитный гул и протечки тарелок в паузах, укорачивая затухание тома."));
    gateInfo->addEntry(DRUMFIX_STR("РЕЗОНАНС / ТЮНИНГ"), Colors::neonCyan,
                       DRUMFIX_STR("настраивает частотный фокус детектора на основной тон тома для точного срабатывания."));
    gateInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    addChildComponent(*gateInfo);

    threshFader = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ПОРОГ"), DRUMFIX_STR("УРОВЕНЬ ОТСЕЧКИ"), Colors::accentOrange);
    threshFader->attachToParameter(processor.getAPVTS(), "gate_threshold");
    threshFader->getSlider().onValueChange = [this]()
    {
        broadcastTomSync("gate_threshold", (float)threshFader->getSlider().getValue(), "");
    };
    addChildComponent(*threshFader);

    gateFader = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ОЧИСТКА ШУМА"), DRUMFIX_STR("ПОДРЕЗКА ХВОСТОВ"), Colors::accentGreen);
    gateFader->attachToParameter(processor.getAPVTS(), "gate_tightness");
    gateFader->getSlider().onValueChange = [this]()
    {
        broadcastTomSync("gate_tightness", (float)gateFader->getSlider().getValue(), "");
    };
    addChildComponent(*gateFader);

    debleedFader = std::make_unique<FaderCardComponent>(DRUMFIX_STR("РЕЗОНАНС / ТЮНИНГ"), DRUMFIX_STR("ФОКУС ЧАСТОТЫ"), Colors::neonCyan);
    debleedFader->attachToParameter(processor.getAPVTS(), "gate_tune");
    debleedFader->getSlider().onValueChange = [this]()
    {
        broadcastTomSync("gate_tune", (float)debleedFader->getSlider().getValue(), "");
    };
    addChildComponent(*debleedFader);

    // --- EQ TAB ---
    eqBody = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ТЕЛО (100 Hz)"), DRUMFIX_STR("Фундаментальный тон и глубина."), Colors::accentOrange);
    eqBody->attachToParameter(processor.getAPVTS(), "body");
    addChildComponent(*eqBody);

    eqMud = std::make_unique<FaderCardComponent>(DRUMFIX_STR("МУТЬ (400 Hz)"), DRUMFIX_STR("Вырезать гулкий ящичный призвук."), Colors::accentAmber);
    eqMud->attachToParameter(processor.getAPVTS(), "mud_cut");
    addChildComponent(*eqMud);

    eqAttack = std::make_unique<FaderCardComponent>(DRUMFIX_STR("АТАКА (4.5 kHz)"), DRUMFIX_STR("Четкий щелчок удара палочки."), Colors::accentCyan);
    eqAttack->attachToParameter(processor.getAPVTS(), "attack");
    addChildComponent(*eqAttack);

    eqClick = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ПРЕЗЕНС (8.0 kHz)"), DRUMFIX_STR("Яркость и воздух отскока."), Colors::accentPurple);
    eqClick->attachToParameter(processor.getAPVTS(), "click");
    addChildComponent(*eqClick);

    std::vector<EQBandNode> eqNodes = {
        { 100.0f,  0.0f, Colors::accentOrange, "Body" },
        { 400.0f,  0.0f, Colors::accentAmber,  "Mud" },
        { 4500.0f, 0.0f, Colors::accentCyan,   "Attack" },
        { 8000.0f, 0.0f, Colors::accentPurple, "Click" }
    };
    visualizer.setEQBands(eqNodes);

    auto bindEQSlider = [this](FaderCardComponent* card, const juce::String& paramId, int bandIndex, bool invert)
    {
        if (!card) return;
        card->getSlider().onValueChange = [this, card, paramId, bandIndex, invert]()
        {
            float val = (float)card->getSlider().getValue();
            float gainDb = invert ? -val : val;
            visualizer.updateEQBandGain(bandIndex, gainDb);
            broadcastTomSync(paramId, val, "");
        };
    };
    bindEQSlider(eqBody.get(), "body", 0, false);
    bindEQSlider(eqMud.get(), "mud_cut", 1, true);
    bindEQSlider(eqAttack.get(), "attack", 2, false);
    bindEQSlider(eqClick.get(), "click", 3, false);

    // Initialize EQ curve in visualizer immediately from APVTS / sliders
    float initBody = 0.0f, initMud = 0.0f, initAttack = 0.0f, initClick = 0.0f;
    if (auto* p = processor.getAPVTS().getRawParameterValue("body")) initBody = p->load();
    else if (eqBody) initBody = (float)eqBody->getSlider().getValue();

    if (auto* p = processor.getAPVTS().getRawParameterValue("mud_cut")) initMud = p->load();
    else if (eqMud) initMud = (float)eqMud->getSlider().getValue();

    if (auto* p = processor.getAPVTS().getRawParameterValue("attack")) initAttack = p->load();
    else if (eqAttack) initAttack = (float)eqAttack->getSlider().getValue();

    if (auto* p = processor.getAPVTS().getRawParameterValue("click")) initClick = p->load();
    else if (eqClick) initClick = (float)eqClick->getSlider().getValue();

    visualizer.updateEQBandGain(0, initBody);
    visualizer.updateEQBandGain(1, -initMud);
    visualizer.updateEQBandGain(2, initAttack);
    visualizer.updateEQBandGain(3, initClick);

    // --- SAT TAB ---
    satInfo = std::make_unique<InfoCardComponent>();
    satInfo->setTopAccentColor(Colors::accentYellow);
    satInfo->addEntry(DRUMFIX_STR("ТРАНСФОРМАТОРНЫЙ ДРАЙВ"), Colors::accentOrange,
                       DRUMFIX_STR("насыщает аналоговыми гармониками трансформатора, уплотняя атаку и резонанс корпуса тома."));
    satInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    addChildComponent(*satInfo);

    satDrive = std::make_unique<FaderCardComponent>(DRUMFIX_STR("ТРАНСФОРМАТОРНЫЙ ДРАЙВ"), DRUMFIX_STR("НАСЫЩЕНИЕ АТАКИ"), Colors::accentOrange);
    satDrive->attachToParameter(processor.getAPVTS(), "sat_drive");
    satDrive->getSlider().onValueChange = [this]()
    {
        broadcastTomSync("sat_drive", (float)satDrive->getSlider().getValue(), "");
    };
    addChildComponent(*satDrive);

    // --- COMP TAB ---
    compInfo = std::make_unique<InfoCardComponent>();
    compInfo->setTopAccentColor(Colors::accentYellow);
    addChildComponent(*compInfo);

    std::vector<CompStyleOption> tomsStyles = {
        { DRUMFIX_STR("ЖИВОЙ"), "NATURAL",
          DRUMFIX_STR("Бережное выравнивание динамики (Ratio 3:1). Сохраняет естественную акустику пластика, артикуляцию барабанщика и чистоту сбивок."),
          "Gentle dynamics smoothing (Ratio 3:1). Preserves organic shell resonance, drummer nuances and transparent drum fills.",
          Colors::neonCyan },
        { DRUMFIX_STR("ПАНЧ"), "PUNCHY",
          DRUMFIX_STR("Акцентированный удар палочки (Ratio 4:1, атака 25 мс). Подчеркивает щелчок атаки и собирает тело томов в единый собранный фокус."),
          "Defined stick attack (Ratio 4:1, 25 ms attack). Emphasizes front-edge impact and pulls toms upfront with clear attack definition.",
          Colors::neonCyan },
        { DRUMFIX_STR("ГРОМ"), "THUNDER",
          DRUMFIX_STR("Массивный низкий раскат (Ratio 4:1, релиз 130 мс). Максимальный низкочастотный сустейн для напольных томов и эпических стадионных переходов."),
          "Massive booming sustain (Ratio 4:1, 130 ms release). Delivers huge low-end resonance for floor toms and stadium-sized fills.",
          Colors::accentAmber },
        { DRUMFIX_STR("КОРОТКИЙ"), "TIGHT",
          DRUMFIX_STR("Сверхчеткий короткий отклик (Ratio 6:1, быстрый релиз 50 мс). Идеально отсекает лишний гул и обеспечивает безупречную разборчивость быстрых сбивок."),
          "Controlled short response (Ratio 6:1, quick 50 ms release). Eliminates unwanted ringing and clarifies complex high-speed drum patterns.",
          Colors::accentRed }
    };

    compStyleCard = std::make_unique<CompStyleCardComponent>(
        DRUMFIX_STR("ХАРАКТЕР ТОМОВ"), "TOMS CHARACTER", tomsStyles, Colors::accentYellow);

    int initialStyle = 1;
    if (auto* p = processor.getAPVTS().getRawParameterValue("comp_style"))
        initialStyle = (int)std::round(p->load());
    compStyleCard->setSelectedStyle(initialStyle, false);

    compStyleCard->onStyleSelected = [this](int styleIdx)
    {
        if (auto* p = processor.getAPVTS().getParameter("comp_style"))
            p->setValueNotifyingHost(p->convertTo0to1((float)styleIdx));
        broadcastTomSync("comp_style", (float)styleIdx, "");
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
            currentMode = 0;
            if (limitCard) limitCard->setSelectedMode(0);
        }
        auto m = (currentMode == 1) ? TomFix::FinalLimiterDSP::Mode::Hard
                                    : TomFix::FinalLimiterDSP::Mode::Smooth;
        processor.getFinalLimiter().setMode(m);
        processor.getFinalLimiter().setBypassed(false);
        if (auto* p = processor.getAPVTS().getParameter("limiter_bypass"))
            p->setValueNotifyingHost(0.0f);
        if (auto* pm = processor.getAPVTS().getParameter("limiter_mode"))
            pm->setValueNotifyingHost((float)currentMode / 2.0f);
        broadcastTomSync("audio_file", (float)currentMode, file.getFullPathName());
    };
    limitCard->onModeChanged = [this](int modeIndex)
    {
        const bool bypass = (modeIndex == 2);
        auto m = (modeIndex == 0) ? TomFix::FinalLimiterDSP::Mode::Smooth
               : (modeIndex == 1) ? TomFix::FinalLimiterDSP::Mode::Hard
                                  : TomFix::FinalLimiterDSP::Mode::Off;
        processor.getFinalLimiter().setMode(m);
        processor.getFinalLimiter().setBypassed(bypass);
        if (auto* p = processor.getAPVTS().getParameter("limiter_bypass"))
            p->setValueNotifyingHost(bypass ? 1.0f : 0.0f);
        if (auto* pm = processor.getAPVTS().getParameter("limiter_mode"))
            pm->setValueNotifyingHost((float)modeIndex / 2.0f);
        broadcastTomSync("limiter_mode", (float)modeIndex, "");
    };
    addChildComponent(*limitCard);

    setTab(0);
    int initialTom = 0;
    if (auto* param = processor.getAPVTS().getRawParameterValue("pan_mode"))
        initialTom = juce::jlimit(0, 4, (int)std::round(param->load()));
    setTomIndex(initialTom, false);
}

TomsView::~TomsView()
{
    visualizer.stopTimer();
    outputCard.stopTimer();
    if (limitCard)
    {
        limitCard->onFileSelected = nullptr;
        limitCard->onModeChanged = nullptr;
    }
    for (auto& btn : tomButtons)
    {
        if (btn)
            btn->setLookAndFeel(nullptr);
    }
}

void TomsView::setTab(int tabIndex)
{
    currentTab = tabIndex;
    if (currentTab == 0)
    {
        if (auto* param = processor.getAPVTS().getRawParameterValue("pan_mode"))
            currentTom = juce::jlimit(0, 4, (int)std::round(param->load()));
        setTomIndex(currentTom, false);
    }
    updateTabVisibility();
    resized();
    repaint();
}

void TomsView::setTomIndex(int tomIndex, bool notifyHost)
{
    currentTom = juce::jlimit(0, 4, tomIndex);
    for (int i = 0; i < 5; ++i)
    {
        if (tomButtons[(size_t)i])
            tomButtons[(size_t)i]->setToggleState(i == currentTom, juce::dontSendNotification);
    }

    if (notifyHost)
    {
        if (auto* param = processor.getAPVTS().getParameter("pan_mode"))
            param->setValueNotifyingHost((float)currentTom / 4.0f);
    }

    visualizer.setTomsModeIndex(currentTom);

    if (currentTab == 0)
    {
        if (currentTom == 0)
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("СТАРТ / СТЕРЕО-ТРЕК (ВСЕ ТОМА НА ОДНОЙ ДОРОЖКЕ)") : "START / STEREO TRACK (ALL TOMS)");
        else if (currentTom == 1)
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("СТАРТ / МАЛЫЙ ТОМ 1 (RACK TOM 1 - 45% R)") : "START / RACK TOM 1 (45% R)");
        else if (currentTom == 2)
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("СТАРТ / МАЛЫЙ ТОМ 2 (RACK TOM 2 - 15% R)") : "START / RACK TOM 2 (15% R)");
        else if (currentTom == 3)
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("СТАРТ / НАПОЛЬНЫЙ ТОМ 1 (FLOOR 1 - 25% L)") : "START / FLOOR TOM 1 (25% L)");
        else if (currentTom == 4)
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("СТАРТ / НАПОЛЬНЫЙ ТОМ 2 (FLOOR 2 - 60% L)") : "START / FLOOR TOM 2 (60% L)");
    }
    repaint();
}

void TomsView::updateTabVisibility()
{
    // Tab 0: START
    bool isStart = (currentTab == 0);
    startInfo->setVisible(isStart);
    for (auto& btn : tomButtons)
    {
        if (btn)
            btn->setVisible(isStart);
    }
    if (tomSyncButton)
        tomSyncButton->setVisible(isStart);

    // Tab 1: GATE
    bool isGate = (currentTab == 1);
    gateInfo->setVisible(isGate);
    threshFader->setVisible(isGate);
    gateFader->setVisible(isGate);
    debleedFader->setVisible(isGate);

    // Tab 2: EQ
    bool isEq = (currentTab == 2);
    eqBody->setVisible(isEq);
    eqMud->setVisible(isEq);
    eqAttack->setVisible(isEq);
    eqClick->setVisible(isEq);

    // Tab 3: SAT
    bool isSat = (currentTab == 3);
    satInfo->setVisible(isSat);
    satDrive->setVisible(isSat);

    // Tab 4: COMP
    bool isComp = (currentTab == 4);
    compInfo->setVisible(isComp);
    compStyleCard->setVisible(isComp);

    // Tab 5: LIMIT
    if (limitCard)
        limitCard->setVisible(currentTab == 5);

    switch (currentTab)
    {
        case 0:
            if (auto* param = processor.getAPVTS().getRawParameterValue("pan_mode"))
                currentTom = juce::jlimit(0, 4, (int)std::round(param->load()));
            setTomIndex(currentTom, false);
            visualizer.setMode(VisualizerMode::TomsStart);
            break;
        case 1:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("ОЧИСТКА ОТ ЛИШНЕГО ШУМА И ДЕБЛИД") : "GATE & DE-BLEED");
            visualizer.setMode(VisualizerMode::Gate);
            break;
        case 2:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("ЭКВАЛИЗАЦИЯ ТОМОВ") : "TOMS EQUALIZER");
            visualizer.setMode(VisualizerMode::Equalizer);
            {
                float b = (eqBody ? (float)eqBody->getSlider().getValue() : 0.0f);
                float m = (eqMud ? (float)eqMud->getSlider().getValue() : 0.0f);
                float a = (eqAttack ? (float)eqAttack->getSlider().getValue() : 0.0f);
                float c = (eqClick ? (float)eqClick->getSlider().getValue() : 0.0f);
                if (auto* p = processor.getAPVTS().getRawParameterValue("body")) b = p->load();
                if (auto* p = processor.getAPVTS().getRawParameterValue("mud_cut")) m = p->load();
                if (auto* p = processor.getAPVTS().getRawParameterValue("attack")) a = p->load();
                if (auto* p = processor.getAPVTS().getRawParameterValue("click")) c = p->load();
                visualizer.updateEQBandGain(0, b);
                visualizer.updateEQBandGain(1, -m);
                visualizer.updateEQBandGain(2, a);
                visualizer.updateEQBandGain(3, c);
            }
            break;
        case 3:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("АНАЛОГОВАЯ САТУРАЦИЯ ТОМОВ") : "TOMS ANALOG SATURATION");
            visualizer.setMode(VisualizerMode::Saturation);
            break;
        case 4:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("КОМПРЕССОР ТОМОВ") : "TOMS COMPRESSOR");
            visualizer.setMode(VisualizerMode::Compressor);
            break;
        case 5:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("УМНЫЙ ЛИМИТЕР ТОМОВ") : "TOMS SMART LIMITER");
            visualizer.setMode(VisualizerMode::Limiter);
            break;
    }
}

void TomsView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);
    updateTabVisibility();

    startInfo->clearEntries();
    gateInfo->clearEntries();
    satInfo->clearEntries();
    compInfo->clearEntries();

    if (langIndex == 0) // Russian
    {
        startInfo->addEntry("TOMS", Colors::neonCyan,
                            DRUMFIX_STR("Выбор тома для индивидуальной настройки панорамы и резонанса, либо режим общей стерео дорожки."));
        startInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));

        gateInfo->addEntry(DRUMFIX_STR("ПОРОГ"), Colors::accentOrange,
                           DRUMFIX_STR("задает порог срабатывания гейта: пропускает только акцентированные удары тома."));
        gateInfo->addEntry(DRUMFIX_STR("ОЧИСТКА ШУМА"), Colors::accentGreen,
                           DRUMFIX_STR("убирает паразитный гул и протечки тарелок в паузах, укорачивая затухание тома."));
        gateInfo->addEntry(DRUMFIX_STR("РЕЗОНАНС / ТЮНИНГ"), Colors::neonCyan,
                           DRUMFIX_STR("настраивает частотный фокус детектора на основной тон тома для точного срабатывания."));
        gateInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));

        satInfo->addEntry(DRUMFIX_STR("ТРАНСФОРМАТОРНЫЙ ДРАЙВ"), Colors::accentOrange,
                           DRUMFIX_STR("насыщает аналоговыми гармониками трансформатора, уплотняя атаку и резонанс корпуса тома."));
        satInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));

        compInfo->addEntry("PUNCH", Colors::accentRed, DRUMFIX_STR("подчеркивает панч первого удара палочки по пластику."));
        compInfo->addEntry("ENERGY", Colors::accentAmber, DRUMFIX_STR("контролирует сустейн и затухание резонанса корпуса тома."));
        compInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));

        threshFader->setTitle(DRUMFIX_STR("ПОРОГ"));
        threshFader->setSubtitle(DRUMFIX_STR("УРОВЕНЬ ОТСЕЧКИ"));
        gateFader->setTitle(DRUMFIX_STR("ОЧИСТКА ШУМА"));
        gateFader->setSubtitle(DRUMFIX_STR("ПОДРЕЗКА ХВОСТОВ"));
        debleedFader->setTitle(DRUMFIX_STR("РЕЗОНАНС / ТЮНИНГ"));
        debleedFader->setSubtitle(DRUMFIX_STR("ФОКУС ЧАСТОТЫ"));
        eqBody->setTitle(DRUMFIX_STR("ТЕЛО (100 Hz)"));
        eqBody->setSubtitle(DRUMFIX_STR("Фундаментальный тон и глубина."));
        eqMud->setTitle(DRUMFIX_STR("МУТЬ (400 Hz)"));
        eqMud->setSubtitle(DRUMFIX_STR("Вырезать гулкий ящичный призвук."));
        eqAttack->setTitle(DRUMFIX_STR("АТАКА (4.5 kHz)"));
        eqAttack->setSubtitle(DRUMFIX_STR("Четкий щелчок удара палочки."));
        eqClick->setTitle(DRUMFIX_STR("ПРЕЗЕНС (8.0 kHz)"));
        eqClick->setSubtitle(DRUMFIX_STR("Яркость и воздух отскока."));
        satDrive->setTitle(DRUMFIX_STR("ТРАНСФОРМАТОРНЫЙ ДРАЙВ"));
        satDrive->setSubtitle(DRUMFIX_STR("НАСЫЩЕНИЕ АТАКИ"));
    }
    else // English
    {
        startInfo->addEntry("TOMS", Colors::neonCyan,
                            "Select tom profile for spatial stage placement and tuning, or shared stereo mode.");
        startInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");

        gateInfo->addEntry("THRESHOLD", Colors::accentOrange,
                           "sets gate trigger threshold: opens only on distinct tom drum hits.");
        gateInfo->addEntry("DE-BLEED", Colors::accentGreen,
                           "removes cymbal spill and background mud during pauses, tightening tom decay.");
        gateInfo->addEntry("RESONANCE / TUNE", Colors::neonCyan,
                           "tunes detector frequency focus to fundamental tom pitch for accurate triggering.");
        gateInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");

        satInfo->addEntry("TRANSFORMER DRIVE", Colors::accentOrange,
                           "saturates transformer iron harmonics, thickening transient attack and shell resonance.");
        satInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");

        threshFader->setTitle("THRESHOLD");
        threshFader->setSubtitle("TRIGGER LEVEL");
        gateFader->setTitle("DE-BLEED");
        gateFader->setSubtitle("TAIL CUT");
        debleedFader->setTitle("RESONANCE / TUNE");
        debleedFader->setSubtitle("DETECTOR FOCUS");
        eqBody->setTitle("BODY (100 Hz)");
        eqBody->setSubtitle("Fundamental low-end punch.");
        eqMud->setTitle("MUD (400 Hz)");
        eqMud->setSubtitle("Cut boxy ring.");
        eqAttack->setTitle("ATTACK (4.5 kHz)");
        eqAttack->setSubtitle("Clear stick attack click.");
        eqClick->setTitle("PRESENCE (8.0 kHz)");
        eqClick->setSubtitle("Air and rebound clarity.");
        satDrive->setTitle("TRANSFORMER DRIVE");
        satDrive->setSubtitle("ATTACK SATURATION");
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
            limitCard->setStep1Texts(DRUMFIX_STR("ШАГ 1: ПРОФИЛИРОВАНИЕ ТОМОВ"),
                                     DRUMFIX_STR("Выберите или перетащите WAV-файл томов для выравнивания ударов"),
                                     DRUMFIX_STR("ВЫБРАТЬ WAV-ФАЙЛ"));
            limitCard->setStep2Title(DRUMFIX_STR("ШАГ 2: РЕЖИМ ЛИМИТЕРА"));
        }
        else
        {
            limitCard->setStep1Texts("STEP 1: TOMS TRACK PROFILING",
                                     "Select or drag & drop toms WAV file for per-hit loudness leveling",
                                     "SELECT WAV FILE");
            limitCard->setStep2Title("STEP 2: LIMITER MODE");
        }
    }

    const juce::String tomLabelsRu[5] = {
        DRUMFIX_STR("СТЕРЕО-ТРЕК (ВСЕ ТОМА)"),
        DRUMFIX_STR("МАЛЫЙ ТОМ 1 (RACK 1)"),
        DRUMFIX_STR("МАЛЫЙ ТОМ 2 (RACK 2)"),
        DRUMFIX_STR("НАПОЛЬНЫЙ ТОМ 1"),
        DRUMFIX_STR("НАПОЛЬНЫЙ ТОМ 2")
    };
    const juce::String tomLabelsEn[5] = {
        "STEREO TRACK (ALL TOMS)",
        "RACK TOM 1 (HIGH)",
        "RACK TOM 2 (MID)",
        "FLOOR TOM 1",
        "FLOOR TOM 2"
    };

    for (int i = 0; i < 5; ++i)
    {
        if (tomButtons[(size_t)i])
            tomButtons[(size_t)i]->setButtonText(langIndex == 0 ? tomLabelsRu[i] : tomLabelsEn[i]);
    }

    updateSyncButtonText();
    setTomIndex(currentTom, false);
    repaint();
}

void TomsView::updateSyncButtonText()
{
    if (!tomSyncButton) return;
    bool enabled = processor.isTomSyncEnabled();
    if (currentLanguage == 0)
    {
        tomSyncButton->setButtonText(enabled ? DRUMFIX_STR("СИНХРОНИЗАЦИЯ ТОМОВ: ВКЛ")
                                             : DRUMFIX_STR("СИНХРОНИЗАЦИЯ ТОМОВ: ВЫКЛ"));
    }
    else
    {
        tomSyncButton->setButtonText(enabled ? "TOMS SYNC: ON" : "TOMS SYNC: OFF");
    }
    tomSyncButton->setToggleState(enabled, juce::dontSendNotification);
}

void TomsView::broadcastTomSync(const juce::String& paramId, float value, const juce::String& textData)
{
    if (!processor.isTomSyncEnabled())
        return;

    static std::atomic<bool> globalTomsSyncLock { false };
    if (globalTomsSyncLock.exchange(true))
        return;

    TomFix::TomsSyncBus::getInstance().broadcastChange(processor.getInstanceId(), paramId, value, textData);

    for (auto* otherContainer : DrumFixContainer::InstanceRegistry::getInstance().getAllInstances())
    {
        if (otherContainer != nullptr)
        {
            if (auto* tomSub = dynamic_cast<TomFix::TomFixAudioProcessor*>(otherContainer->getSubProcessor((int)DrumFixContainer::SubPluginSlot::Toms)))
            {
                if (tomSub != &processor && tomSub->isTomSyncEnabled())
                {
                    if (paramId == "sat_drive" || paramId == "comp_punch" || paramId == "comp_energy" || paramId == "comp_style" ||
                        paramId == "gate_threshold" || paramId == "gate_tightness" || paramId == "gate_tune" ||
                        paramId == "body" || paramId == "mud_cut" || paramId == "attack" || paramId == "click" ||
                        paramId == "output_gain")
                    {
                        if (auto* p = tomSub->getAPVTS().getParameter(paramId))
                            p->setValueNotifyingHost(p->convertTo0to1(value));
                    }
                    else if (paramId == "limiter_mode")
                    {
                        int mode = (int)value;
                        auto targetMode = (mode == 0) ? TomFix::FinalLimiterDSP::Mode::Smooth
                                        : (mode == 1) ? TomFix::FinalLimiterDSP::Mode::Hard
                                        : TomFix::FinalLimiterDSP::Mode::Off;
                        tomSub->getFinalLimiter().setMode(targetMode);
                        if (auto* p = tomSub->getAPVTS().getParameter("limiter_bypass"))
                            p->setValueNotifyingHost(mode == 2 ? 1.0f : 0.0f);
                        if (auto* p = tomSub->getAPVTS().getParameter("limiter_mode"))
                            p->setValueNotifyingHost((float)mode / 2.0f);
                    }
                    else if (paramId == "audio_file")
                    {
                        juce::File f(textData);
                        if (f.existsAsFile())
                        {
                            tomSub->setCurrentAudioFilePath(textData);
                            tomSub->getFinalLimiter().triggerAudioFileAnalysisAsync(f);
                            int mode = (int)value;
                            auto targetMode = (mode == 0) ? TomFix::FinalLimiterDSP::Mode::Smooth
                                            : (mode == 1) ? TomFix::FinalLimiterDSP::Mode::Hard
                                            : TomFix::FinalLimiterDSP::Mode::Off;
                            tomSub->getFinalLimiter().setMode(targetMode);
                            if (auto* p = tomSub->getAPVTS().getParameter("limiter_bypass"))
                                p->setValueNotifyingHost(mode == 2 ? 1.0f : 0.0f);
                            if (auto* p = tomSub->getAPVTS().getParameter("limiter_mode"))
                                p->setValueNotifyingHost((float)mode / 2.0f);
                        }
                    }
                }
            }
        }
    }

    globalTomsSyncLock.store(false);
}

void TomsView::loadAudioFile(const juce::File& file)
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

void TomsView::updateMetering()
{
    if (auto* param = processor.getAPVTS().getRawParameterValue("pan_mode"))
    {
        int pTom = juce::jlimit(0, 4, (int)std::round(param->load()));
        if (pTom != currentTom)
            setTomIndex(pTom, false);
    }

    outputCard.setLevels(processor.getOutputPeakL(), processor.getOutputPeakR());
    visualizer.pushSample(processor.getOutputPeakL());

    // Check remote changes from other TomFix instances via TomsSyncBus
    uint64_t lastSeq = lastSyncSeq;
    juce::String sParam, sText;
    float sVal = 0.0f;
    while (TomFix::TomsSyncBus::getInstance().checkUpdate(processor.getInstanceId(), lastSeq, sParam, sVal, sText))
    {
        lastSyncSeq = lastSeq;
        if (!processor.isTomSyncEnabled())
            continue;

        if (sParam == "gate_threshold" && threshFader)
        {
            threshFader->getSlider().setValue(sVal, juce::dontSendNotification);
            visualizer.setThresholdDb(sVal);
        }
        else if (sParam == "gate_tightness" && gateFader)
        {
            gateFader->getSlider().setValue(sVal, juce::dontSendNotification);
        }
        else if (sParam == "gate_tune" && debleedFader)
        {
            debleedFader->getSlider().setValue(sVal, juce::dontSendNotification);
        }
        else if (sParam == "body" && eqBody)
        {
            eqBody->getSlider().setValue(sVal, juce::dontSendNotification);
            visualizer.updateEQBandGain(0, sVal);
        }
        else if (sParam == "mud_cut" && eqMud)
        {
            eqMud->getSlider().setValue(sVal, juce::dontSendNotification);
            visualizer.updateEQBandGain(1, -sVal);
        }
        else if (sParam == "attack" && eqAttack)
        {
            eqAttack->getSlider().setValue(sVal, juce::dontSendNotification);
            visualizer.updateEQBandGain(2, sVal);
        }
        else if (sParam == "click" && eqClick)
        {
            eqClick->getSlider().setValue(sVal, juce::dontSendNotification);
            visualizer.updateEQBandGain(3, sVal);
        }
        else if (sParam == "sat_drive")
        {
            if (satDrive) satDrive->getSlider().setValue(sVal, juce::dontSendNotification);
        }
        else if (sParam == "comp_punch")
        {
            if (auto* p = processor.getAPVTS().getParameter("comp_punch"))
                p->setValueNotifyingHost(p->convertTo0to1(sVal));
        }
        else if (sParam == "comp_energy")
        {
            if (auto* p = processor.getAPVTS().getParameter("comp_energy"))
                p->setValueNotifyingHost(p->convertTo0to1(sVal));
        }
        else if (sParam == "comp_style")
        {
            int sIdx = juce::jlimit(0, 3, (int)std::round(sVal));
            if (auto* p = processor.getAPVTS().getParameter("comp_style"))
                p->setValueNotifyingHost(p->convertTo0to1((float)sIdx));
            if (compStyleCard)
            {
                compStyleCard->syncFromParameter(sIdx);
                updateCompInfo(sIdx);
            }
        }
        else if (sParam == "output_gain")
        {
            outputCard.getSlider().setValue(sVal, juce::dontSendNotification);
        }
        else if (sParam == "limiter_mode")
        {
            int mode = juce::jlimit(0, 2, (int)std::round(sVal));
            if (limitCard)
                limitCard->setSelectedMode(mode);
        }
        else if (sParam == "audio_file")
        {
            int mode = juce::jlimit(0, 2, (int)std::round(sVal));
            if (limitCard)
            {
                limitCard->setLoadedFile(sText);
                limitCard->setSelectedMode(mode);
            }
        }
    }

    // Direct synchronization with processor's comp_style APVTS parameter (automation, host preset, etc.)
    if (compStyleCard && !compStyleCard->isMouseButtonDown())
    {
        if (auto* p = processor.getAPVTS().getRawParameterValue("comp_style"))
        {
            int curParamStyle = juce::jlimit(0, 3, (int)std::round(p->load(std::memory_order_relaxed)));
            if (compStyleCard->getSelectedStyle() != curParamStyle)
            {
                compStyleCard->syncFromParameter(curParamStyle);
                updateCompInfo(curParamStyle);
            }
        }
    }

    if (currentTab == 0) // START
    {
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getLatestOutputSamples(inSamples, outSamples, 512);
        visualizer.pushTomsSamples(outSamples, 512);
    }
    else if (currentTab == 1) // GATE
    {
        float thresh = processor.getGateThreshold();
        if (auto* p = processor.getAPVTS().getRawParameterValue("gate_threshold"))
            thresh = p->load(std::memory_order_relaxed);
        if (threshFader && !threshFader->getSlider().isMouseButtonDown() && std::abs(threshFader->getSlider().getValue() - thresh) > 0.1f)
            threshFader->getSlider().setValue(thresh, juce::dontSendNotification);

        if (gateFader && !gateFader->getSlider().isMouseButtonDown())
        {
            if (auto* p = processor.getAPVTS().getRawParameterValue("gate_tightness"))
            {
                float tight = p->load(std::memory_order_relaxed);
                if (std::abs(gateFader->getSlider().getValue() - tight) > 0.1f)
                    gateFader->getSlider().setValue(tight, juce::dontSendNotification);
            }
        }
        if (debleedFader && !debleedFader->getSlider().isMouseButtonDown())
        {
            if (auto* p = processor.getAPVTS().getRawParameterValue("gate_tune"))
            {
                float tune = p->load(std::memory_order_relaxed);
                if (std::abs(debleedFader->getSlider().getValue() - tune) > 0.5f)
                    debleedFader->getSlider().setValue(tune, juce::dontSendNotification);
            }
        }

        visualizer.setThresholdDb(thresh);
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getLatestGateSamples(inSamples, outSamples, 512);
        float reductionDb = processor.getGateReductionDb();
        if (gateFader) gateFader->setGainReduction(reductionDb);
        visualizer.pushGateSamples(inSamples, 512, processor.getGateEnvelope(), reductionDb);
    }
    else if (currentTab == 2) // EQ
    {
        float valBody = (eqBody ? (float)eqBody->getSlider().getValue() : 0.0f);
        float valMud = (eqMud ? (float)eqMud->getSlider().getValue() : 0.0f);
        float valAttack = (eqAttack ? (float)eqAttack->getSlider().getValue() : 0.0f);
        float valClick = (eqClick ? (float)eqClick->getSlider().getValue() : 0.0f);

        if (auto* p = processor.getAPVTS().getRawParameterValue("body")) valBody = p->load(std::memory_order_relaxed);
        if (auto* p = processor.getAPVTS().getRawParameterValue("mud_cut")) valMud = p->load(std::memory_order_relaxed);
        if (auto* p = processor.getAPVTS().getRawParameterValue("attack")) valAttack = p->load(std::memory_order_relaxed);
        if (auto* p = processor.getAPVTS().getRawParameterValue("click")) valClick = p->load(std::memory_order_relaxed);

        if (eqBody && !eqBody->getSlider().isMouseButtonDown() && std::abs(eqBody->getSlider().getValue() - valBody) > 0.05f)
            eqBody->getSlider().setValue(valBody, juce::dontSendNotification);
        if (eqMud && !eqMud->getSlider().isMouseButtonDown() && std::abs(eqMud->getSlider().getValue() - valMud) > 0.05f)
            eqMud->getSlider().setValue(valMud, juce::dontSendNotification);
        if (eqAttack && !eqAttack->getSlider().isMouseButtonDown() && std::abs(eqAttack->getSlider().getValue() - valAttack) > 0.05f)
            eqAttack->getSlider().setValue(valAttack, juce::dontSendNotification);
        if (eqClick && !eqClick->getSlider().isMouseButtonDown() && std::abs(eqClick->getSlider().getValue() - valClick) > 0.05f)
            eqClick->getSlider().setValue(valClick, juce::dontSendNotification);

        visualizer.updateEQBandGain(0, valBody);
        visualizer.updateEQBandGain(1, -valMud);
        visualizer.updateEQBandGain(2, valAttack);
        visualizer.updateEQBandGain(3, valClick);
    }
    else if (currentTab == 3) // SAT
    {
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getLatestSaturationSamples(inSamples, outSamples, 512);

        float satD = (satDrive ? (float)satDrive->getSlider().getValue() : 0.0f);
        if (auto* p = processor.getAPVTS().getRawParameterValue("sat_drive"))
            satD = p->load(std::memory_order_relaxed);
        if (satDrive && !satDrive->getSlider().isMouseButtonDown() && std::abs(satDrive->getSlider().getValue() - satD) > 0.1f)
            satDrive->getSlider().setValue(satD, juce::dontSendNotification);

        float driveVal = satD * 0.01f;
        float drive = std::max(driveVal, processor.getSatDriveMeter());
        visualizer.pushSaturationSamples(inSamples, outSamples, 512, drive, 0.0f);
    }
    else if (currentTab == 4) // COMP
    {
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getLatestCompressorSamples(inSamples, outSamples, 512);
        float gr = processor.getCompGainReductionDb();
        if (compStyleCard && !compStyleCard->isMouseButtonDown())
        {
            compStyleCard->setGainReduction(gr);
            if (auto* p = processor.getAPVTS().getRawParameterValue("comp_style"))
            {
                int pStyle = juce::jlimit(0, 3, (int)std::round(p->load(std::memory_order_relaxed)));
                if (pStyle != compStyleCard->getSelectedStyle())
                {
                    compStyleCard->syncFromParameter(pStyle);
                    updateCompInfo(pStyle);
                }
            }
        }
        visualizer.pushCompressorSamples(inSamples, outSamples, 512, gr);
    }
    else if (currentTab == 5) // LIMIT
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

    if (!outputCard.getSlider().isMouseButtonDown())
    {
        if (auto* p = processor.getAPVTS().getRawParameterValue("output_gain"))
        {
            float outG = p->load(std::memory_order_relaxed);
            if (std::abs(outputCard.getSlider().getValue() - outG) > 0.1f)
                outputCard.getSlider().setValue(outG, juce::dontSendNotification);
        }
    }
}

void TomsView::updateCompInfo(int styleIdx)
{
    if (!compInfo || !compStyleCard) return;
    compInfo->clearEntries();
    const auto& opt = compStyleCard->getOption(styleIdx);
    if (currentLanguage == 0)
    {
        compInfo->addEntry(DRUMFIX_STR("КОМПРЕССИЯ ТОМОВ"), Colors::accentYellow, "");
        compInfo->addEntry(opt.nameRu, opt.accentColor, opt.descRu);
        compInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    }
    else
    {
        compInfo->addEntry("TOMS COMPRESSION", Colors::accentYellow, "");
        compInfo->addEntry(opt.nameEn, opt.accentColor, opt.descEn);
        compInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");
    }
}

void TomsView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg(Colors::bgTop, bounds.getCentreX(), bounds.getY(),
                            Colors::bgBottom, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();
}

void TomsView::resized()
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

    if (currentTab == 0) // START: Info card centered relative to visualizer graph
    {
        int infoW = 380;
        int startX = visualizerCenterX - infoW / 2;
        startInfo->setBounds(startX, cardsY, infoW, cardsH);

        int btnPadX = 14;
        int btnW = infoW - btnPadX * 2;
        int btnH = 26;
        int btnSpacing = 5;
        int btnStartY = cardsY + 70;

        for (int i = 0; i < 5; ++i)
        {
            if (tomButtons[(size_t)i])
                tomButtons[(size_t)i]->setBounds(startX + btnPadX, btnStartY + i * (btnH + btnSpacing), btnW, btnH);
        }

        if (tomSyncButton)
        {
            int syncBtnY = btnStartY + 5 * (btnH + btnSpacing) + 12;
            tomSyncButton->setBounds(startX + btnPadX, syncBtnY, btnW, 30);
        }
    }
    else if (currentTab == 1) // GATE: Info + 3 faders centered relative to graph
    {
        int spacing = 12;
        int infoW = 260;
        int faderW = 140;
        gateInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int faderAreaStart = gateInfo->getRight() + 16;
        int faderAreaEnd = outputCard.getX() - 16;
        int totalW = 3 * faderW + 2 * spacing;
        int startX = faderAreaStart + (faderAreaEnd - faderAreaStart - totalW) / 2;

        threshFader->setBounds(startX, cardsY, faderW, cardsH);
        gateFader->setBounds(startX + (faderW + spacing), cardsY, faderW, cardsH);
        debleedFader->setBounds(startX + 2 * (faderW + spacing), cardsY, faderW, cardsH);
    }
    else if (currentTab == 2) // EQ: 4 faders centered relative to graph
    {
        int faderW = 150;
        int eqSpacing = 10;
        int totalW = 4 * faderW + 3 * eqSpacing;
        int fadersAreaW = outputCard.getX() - marginX - 14;
        int startX = marginX + (fadersAreaW - totalW) / 2;

        eqBody->setBounds(startX + 0 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqMud->setBounds(startX + 1 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqAttack->setBounds(startX + 2 * (faderW + eqSpacing), cardsY, faderW, cardsH);
        eqClick->setBounds(startX + 3 * (faderW + eqSpacing), cardsY, faderW, cardsH);
    }
    else if (currentTab == 3) // SAT: Info + fader centered relative to graph
    {
        int infoW = 288;
        int faderW = 150;
        satInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int satX = visualizerCenterX - faderW / 2;
        satDrive->setBounds(satX, cardsY, faderW, cardsH);
    }
    else if (currentTab == 4) // COMP: Info + Style Card
    {
        int spacing = 14;
        int infoW = 300;
        compInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int styleX = compInfo->getRight() + spacing;
        int styleW = outputCard.getX() - 14 - styleX;
        compStyleCard->setBounds(styleX, cardsY, styleW, cardsH);
    }
    else if (currentTab == 5 && limitCard) // LIMIT
    {
        limitCard->setBounds(marginX, cardsY, outputCard.getX() - marginX - 14, cardsH);
    }
}

} // namespace DrumFixUI
