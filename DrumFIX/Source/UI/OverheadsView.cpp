#include "OverheadsView.h"
#include "../PluginProcessor.h"
#include "../Common/InstanceRegistry.h"

namespace DrumFixUI
{

OverheadsView::OverheadsView(OverFix::OverFixAudioProcessor& proc)
    : processor(proc)
{
    addAndMakeVisible(visualizer);
    addAndMakeVisible(banner);

    outputCard.attachToParameter(processor.getAPVTS(), "outputGain");
    outputCard.getSlider().onValueChange = [this]()
    {
        broadcastOverheadsSync("outputGain", (float)outputCard.getSlider().getValue(), "");
    };
    addAndMakeVisible(outputCard);

    // --- START TAB (Cymbal Panning & Stage Configuration) ---
    startInfo = std::make_unique<InfoCardComponent>();
    startInfo->setTopAccentColor(Colors::accentYellow);
    startInfo->addEntry("OVERHEADS", Colors::neonCyan,
                        DRUMFIX_STR("Выбор режима тарелок для индивидуальной настройки панорамы и обработки, либо режим общей стерео дорожки."));
    startInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    addChildComponent(*startInfo);

    const juce::String cymbalLabels[5] = {
        DRUMFIX_STR("СТЕРЕО-ТРЕК (ВСЕ ТАРЕЛКИ)"),
        DRUMFIX_STR("КРЭШ ЛЕВЫЙ (CRASH L)"),
        DRUMFIX_STR("КРЭШ ПРАВЫЙ (CRASH R)"),
        DRUMFIX_STR("РАЙД (RIDE)"),
        DRUMFIX_STR("ЧАЙНА / СПЛЭШ")
    };

    for (int i = 0; i < 5; ++i)
    {
        cymbalButtons[(size_t)i] = std::make_unique<juce::TextButton>(cymbalLabels[i]);
        cymbalButtons[(size_t)i]->setLookAndFeel(&cymbalBtnLaf);
        cymbalButtons[(size_t)i]->setClickingTogglesState(false);
        cymbalButtons[(size_t)i]->onClick = [this, i]()
        {
            setCymbalIndex(i, true);
        };
        addChildComponent(*cymbalButtons[(size_t)i]);
    }

    // Cut Kick & Cut Snare Toggle Buttons
    cutKickButton = std::make_unique<juce::TextButton>(DRUMFIX_STR("СРЕЗ КИКА (<140Hz)"));
    cutKickButton->setLookAndFeel(&cymbalBtnLaf);
    cutKickButton->setClickingTogglesState(true);
    if (auto* p = processor.getAPVTS().getRawParameterValue("cut_kick"))
        cutKickButton->setToggleState(p->load() > 0.5f, juce::dontSendNotification);
    cutKickButton->onClick = [this]()
    {
        if (auto* param = processor.getAPVTS().getParameter("cut_kick"))
            param->setValueNotifyingHost(cutKickButton->getToggleState() ? 1.0f : 0.0f);
    };
    addChildComponent(*cutKickButton);

    cutSnareButton = std::make_unique<juce::TextButton>(DRUMFIX_STR("СРЕЗ СНЕЙРА (<550Hz)"));
    cutSnareButton->setLookAndFeel(&cymbalBtnLaf);
    cutSnareButton->setClickingTogglesState(true);
    if (auto* p = processor.getAPVTS().getRawParameterValue("cut_snare"))
        cutSnareButton->setToggleState(p->load() > 0.5f, juce::dontSendNotification);
    cutSnareButton->onClick = [this]()
    {
        if (auto* param = processor.getAPVTS().getParameter("cut_snare"))
            param->setValueNotifyingHost(cutSnareButton->getToggleState() ? 1.0f : 0.0f);
    };
    addChildComponent(*cutSnareButton);

    overheadSyncButton = std::make_unique<juce::TextButton>();
    overheadSyncButton->setLookAndFeel(&cymbalBtnLaf);
    overheadSyncButton->setClickingTogglesState(false);
    overheadSyncButton->onClick = [this]()
    {
        processor.setOverheadSyncEnabled(!processor.isOverheadSyncEnabled());
        updateSyncButtonText();
    };
    addChildComponent(*overheadSyncButton);
    updateSyncButtonText();

    // --- GATE TAB ---
    gateInfo = std::make_unique<InfoCardComponent>();
    gateInfo->setTopAccentColor(Colors::accentYellow);
    gateInfo->addEntry(DRUMFIX_STR("СУСТЕЙН И ПОДРЕЗКА ХВОСТОВ"), Colors::accentOrange,
                       DRUMFIX_STR("контролирует длину затухания тарелок, устраняя размытый гул железа и наводки комнаты в паузах."));
    gateInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    addChildComponent(*gateInfo);

    tightnessFader = std::make_unique<FaderCardComponent>(DRUMFIX_STR("СУСТЕЙН И ПОДРЕЗКА ХВОСТОВ"), DRUMFIX_STR("ПОДАВЛЕНИЕ ГУЛА"), Colors::accentOrange);
    tightnessFader->attachToParameter(processor.getAPVTS(), "tightness");
    tightnessFader->getSlider().onValueChange = [this]()
    {
        broadcastOverheadsSync("tightness", (float)tightnessFader->getSlider().getValue(), "");
    };
    addChildComponent(*tightnessFader);

    // --- EQ TAB ---
    eqSmooth = std::make_unique<FaderCardComponent>(DRUMFIX_STR("SMOOTH"), DRUMFIX_STR("СМЯГЧЕНИЕ РЕЗОНАНСОВ (3.5–5.5 кГц)"), Colors::accentAmber);
    eqSmooth->attachToParameter(processor.getAPVTS(), "all_smooth");
    eqSmooth->getSlider().onValueChange = [this]()
    {
        float val = (float)eqSmooth->getSlider().getValue();
        visualizer.updateEQBandGain(0, -std::clamp(val * 0.01f, 0.0f, 1.0f) * 6.0f);
        broadcastOverheadsSync("all_smooth", val, "");
    };
    addChildComponent(*eqSmooth);

    eqAir = std::make_unique<FaderCardComponent>(DRUMFIX_STR("AIR"), DRUMFIX_STR("ВОЗДУХ И БЛЕСК (11.5 кГц)"), Colors::accentPurple);
    eqAir->attachToParameter(processor.getAPVTS(), "all_air");
    eqAir->getSlider().onValueChange = [this]()
    {
        float val = (float)eqAir->getSlider().getValue();
        visualizer.updateEQBandGain(1, std::clamp(val * 0.01f, 0.0f, 1.0f) * 4.5f);
        broadcastOverheadsSync("all_air", val, "");
    };
    addChildComponent(*eqAir);

    float initSmooth = (float)eqSmooth->getSlider().getValue();
    float initAir = (float)eqAir->getSlider().getValue();
    std::vector<EQBandNode> eqNodes = {
        { 4500.0f,  -std::clamp(initSmooth * 0.01f, 0.0f, 1.0f) * 6.0f, Colors::accentAmber,  "Smooth" },
        { 11500.0f,  std::clamp(initAir * 0.01f, 0.0f, 1.0f) * 4.5f, Colors::accentPurple, "Air" }
    };
    visualizer.setEQBands(eqNodes);

    visualizer.onEQNodeDragged = [this](int band, float gainDb)
    {
        if (band == 0)
        {
            float norm = std::clamp(-gainDb / 6.0f, 0.0f, 1.0f) * 100.0f;
            eqSmooth->getSlider().setValue(norm);
        }
        else if (band == 1)
        {
            float norm = std::clamp(gainDb / 4.5f, 0.0f, 1.0f) * 100.0f;
            eqAir->getSlider().setValue(norm);
        }
    };

    // --- COMP TAB ---
    compInfo = std::make_unique<InfoCardComponent>();
    addChildComponent(*compInfo);

    std::vector<CompStyleOption> overStyles = {
        { DRUMFIX_STR("ВОЗДУХ"), "AIRY",
          DRUMFIX_STR("Прозрачный контроль железа (Ratio 2:1). Удерживает динамику тарелок, сохраняя открытый верх и естественное пространство оверхедов."),
          "Transparent top-end polish (Ratio 2:1). Tames harsh cymbal wash while preserving wide open highs and acoustic air.",
          Colors::neonCyan },
        { DRUMFIX_STR("СКЛЕЙКА"), "GLUE",
          DRUMFIX_STR("Классический VCA-клей (Ratio 3:1). Собирает тарелки и малый барабан в монолитный стереообраз с плотным студийным сустейном."),
          "Classic VCA bus glue (Ratio 3:1). Binds cymbals and snare bleed into a unified, coherent and punchy stereo drum image.",
          Colors::accentAmber },
        { DRUMFIX_STR("НАКАЧКА"), "PUMP",
          DRUMFIX_STR("Энергичный взрывной кач (Ratio 6:1). Создает агрессивное компрессионное дыхание оверхедов для мощного тяжелого рока."),
          "Energetic explosive pump (Ratio 6:1). Drives aggressive analog compression pump and expands ambient sustain for high-energy rock.",
          Colors::accentRed }
    };

    compStyleCard = std::make_unique<CompStyleCardComponent>(
        DRUMFIX_STR("ДИНАМИКА ОВЕРХЕДОВ"), "OVERHEADS DYNAMICS", overStyles, Colors::accentAmber);

    int initialStyle = 1;
    if (auto* p = processor.getAPVTS().getRawParameterValue("comp_style"))
        initialStyle = (int)std::round(p->load());
    compStyleCard->setSelectedStyle(initialStyle, false);

    compStyleCard->onStyleSelected = [this](int styleIdx)
    {
        if (auto* p = processor.getAPVTS().getParameter("comp_style"))
            p->setValueNotifyingHost(p->convertTo0to1((float)styleIdx));
        broadcastOverheadsSync("comp_style", (float)styleIdx, "");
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
        auto m = (currentMode == 1) ? OverFix::FinalLimiterDSP::Mode::Hard
                                    : OverFix::FinalLimiterDSP::Mode::Smooth;
        processor.getFinalLimiter().setMode(m);
        processor.getFinalLimiter().setBypassed(false);
        if (auto* p = processor.getAPVTS().getParameter("limiter_bypass"))
            p->setValueNotifyingHost(0.0f);
        if (auto* pm = processor.getAPVTS().getParameter("limiter_mode"))
            pm->setValueNotifyingHost((float)currentMode / 2.0f);
        broadcastOverheadsSync("audio_file", (float)currentMode, file.getFullPathName());
    };
    limitCard->onModeChanged = [this](int modeIndex)
    {
        const bool bypass = (modeIndex == 2);
        auto m = (modeIndex == 0) ? OverFix::FinalLimiterDSP::Mode::Smooth
               : (modeIndex == 1) ? OverFix::FinalLimiterDSP::Mode::Hard
                                  : OverFix::FinalLimiterDSP::Mode::Off;
        processor.getFinalLimiter().setMode(m);
        processor.getFinalLimiter().setBypassed(bypass);
        if (auto* p = processor.getAPVTS().getParameter("limiter_bypass"))
            p->setValueNotifyingHost(bypass ? 1.0f : 0.0f);
        if (auto* pm = processor.getAPVTS().getParameter("limiter_mode"))
            pm->setValueNotifyingHost((float)modeIndex / 2.0f);
        broadcastOverheadsSync("limiter_mode", (float)modeIndex, "");
    };
    addChildComponent(*limitCard);

    setTab(0);
    int initialCymbal = 0;
    if (auto* param = processor.getAPVTS().getRawParameterValue("cymbals_mode_index"))
        initialCymbal = juce::jlimit(0, 4, (int)std::round(param->load()));
    setCymbalIndex(initialCymbal, false);
}

OverheadsView::~OverheadsView()
{
    visualizer.stopTimer();
    outputCard.stopTimer();
    if (limitCard)
    {
        limitCard->onFileSelected = nullptr;
        limitCard->onModeChanged = nullptr;
    }
    for (auto& btn : cymbalButtons)
    {
        if (btn)
            btn->setLookAndFeel(nullptr);
    }
    if (cutKickButton)
        cutKickButton->setLookAndFeel(nullptr);
    if (cutSnareButton)
        cutSnareButton->setLookAndFeel(nullptr);
}

void OverheadsView::setTab(int tabIndex)
{
    currentTab = tabIndex;
    if (currentTab == 0)
    {
        if (auto* param = processor.getAPVTS().getRawParameterValue("cymbals_mode_index"))
            currentCymbal = juce::jlimit(0, 4, (int)std::round(param->load()));
        setCymbalIndex(currentCymbal, false);
    }
    updateTabVisibility();
    resized();
    repaint();
}

void OverheadsView::setCymbalIndex(int cymbalIndex, bool notifyHost)
{
    currentCymbal = juce::jlimit(0, 4, cymbalIndex);
    for (int i = 0; i < 5; ++i)
    {
        if (cymbalButtons[(size_t)i])
            cymbalButtons[(size_t)i]->setToggleState(i == currentCymbal, juce::dontSendNotification);
    }

    if (notifyHost)
    {
        if (auto* param = processor.getAPVTS().getParameter("cymbals_mode_index"))
            param->setValueNotifyingHost((float)currentCymbal / 4.0f);
    }

    visualizer.setOverheadsModeIndex(currentCymbal);

    if (currentTab == 0)
    {
        if (currentCymbal == 0)
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("СТАРТ / СТЕРЕО-ТРЕК (ВСЕ ТАРЕЛКИ)") : "START / STEREO TRACK (ALL CYMBALS)");
        else if (currentCymbal == 1)
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("СТАРТ / КРЭШ ЛЕВЫЙ (CRASH L - 50% L)") : "START / CRASH LEFT (50% L)");
        else if (currentCymbal == 2)
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("СТАРТ / КРЭШ ПРАВЫЙ (CRASH R - 50% R)") : "START / CRASH RIGHT (50% R)");
        else if (currentCymbal == 3)
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("СТАРТ / РАЙД (RIDE - 40% L)") : "START / RIDE (40% L)");
        else if (currentCymbal == 4)
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("СТАРТ / ЧАЙНА / СПЛЭШ (65% L)") : "START / CHINA / SPLASH (65% L)");
    }

    resized();
    repaint();
}

void OverheadsView::updateTabVisibility()
{
    bool isStart = (currentTab == 0);
    startInfo->setVisible(isStart);
    for (auto& btn : cymbalButtons)
    {
        if (btn)
            btn->setVisible(isStart);
    }
    if (cutKickButton)
        cutKickButton->setVisible(isStart);
    if (cutSnareButton)
        cutSnareButton->setVisible(isStart);
    if (overheadSyncButton)
        overheadSyncButton->setVisible(isStart);

    bool isGate = (currentTab == 1);
    gateInfo->setVisible(isGate);
    tightnessFader->setVisible(isGate);

    bool isEq = (currentTab == 2);
    eqSmooth->setVisible(isEq);
    eqAir->setVisible(isEq);

    bool isComp = (currentTab == 3);
    compInfo->setVisible(isComp);
    if (compStyleCard)
        compStyleCard->setVisible(isComp);

    if (limitCard)
        limitCard->setVisible(currentTab == 4);

    switch (currentTab)
    {
        case 0:
            if (auto* param = processor.getAPVTS().getRawParameterValue("cymbals_mode_index"))
                currentCymbal = juce::jlimit(0, 4, (int)std::round(param->load()));
            setCymbalIndex(currentCymbal, false);
            visualizer.setMode(VisualizerMode::OverheadsStart);
            break;
        case 1:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("ОЧИСТКА ОТ ЛИШНЕГО ШУМА И ДЕБЛИД") : "GATE & DE-BLEED");
            visualizer.setMode(VisualizerMode::Gate);
            break;
        case 2:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("ЭКВАЛИЗАЦИЯ ОВЕРХЕДОВ") : "OVERHEADS EQUALIZER");
            visualizer.setMode(VisualizerMode::Equalizer);
            if (eqSmooth && eqAir)
            {
                float valSmooth = (float)eqSmooth->getSlider().getValue();
                float valAir = (float)eqAir->getSlider().getValue();
                visualizer.updateEQBandGain(0, -std::clamp(valSmooth * 0.01f, 0.0f, 1.0f) * 6.0f);
                visualizer.updateEQBandGain(1, std::clamp(valAir * 0.01f, 0.0f, 1.0f) * 4.5f);
            }
            break;
        case 3:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("КОМПРЕССОР ОВЕРХЕДОВ") : "OVERHEADS COMPRESSOR");
            visualizer.setMode(VisualizerMode::Compressor);
            break;
        case 4:
            banner.setTitle(currentLanguage == 0 ? DRUMFIX_STR("УМНЫЙ ЛИМИТЕР ОВЕРХЕДОВ") : "OVERHEADS SMART LIMITER");
            visualizer.setMode(VisualizerMode::Limiter);
            break;
    }
}

void OverheadsView::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    visualizer.setLanguage(langIndex);
    updateTabVisibility();

    startInfo->clearEntries();
    gateInfo->clearEntries();
    compInfo->clearEntries();

    if (langIndex == 0) // Russian
    {
        startInfo->addEntry("OVERHEADS", Colors::neonCyan,
                           DRUMFIX_STR("Выбор режима тарелок для индивидуальной настройки панорамы и обработки, либо режим общей стерео дорожки."));
        startInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));

        gateInfo->addEntry(DRUMFIX_STR("СУСТЕЙН И ПОДРЕЗКА ХВОСТОВ"), Colors::accentOrange,
                           DRUMFIX_STR("контролирует длину затухания тарелок, устраняя размытый гул железа и наводки комнаты в паузах."));
        gateInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));

        compInfo->addEntry("GLUE", Colors::accentRed,
                          DRUMFIX_STR("склеивает барабаны и тарелки в единый плотный микс."));
        compInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));

        tightnessFader->setTitle(DRUMFIX_STR("СУСТЕЙН И ПОДРЕЗКА ХВОСТОВ"));
        tightnessFader->setSubtitle(DRUMFIX_STR("ПОДАВЛЕНИЕ ГУЛА"));
        eqSmooth->setTitle(DRUMFIX_STR("SMOOTH"));
        eqSmooth->setSubtitle(DRUMFIX_STR("СМЯГЧЕНИЕ РЕЗОНАНСОВ (3.5–5.5 кГц)"));
        eqAir->setTitle(DRUMFIX_STR("AIR"));
        eqAir->setSubtitle(DRUMFIX_STR("ВОЗДУХ И БЛЕСК (11.5 кГц)"));

        if (cutKickButton)
            cutKickButton->setButtonText(DRUMFIX_STR("СРЕЗ КИКА (<140Hz)"));
        if (cutSnareButton)
            cutSnareButton->setButtonText(DRUMFIX_STR("СРЕЗ СНЕЙРА (<550Hz)"));
    }
    else // English
    {
        startInfo->addEntry("OVERHEADS", Colors::neonCyan,
                           "Select cymbal profile for spatial positioning and individual processing, or shared stereo mode.");
        startInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");

        gateInfo->addEntry("SUSTAIN & TAILS", Colors::accentOrange,
                           "controls cymbal decay wash, suppressing prolonged ring and room rumble between hits.");
        gateInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");

        tightnessFader->setTitle("SUSTAIN & TAILS");
        tightnessFader->setSubtitle("ROOM WASH DAMPING");
        eqSmooth->setTitle("SMOOTH");
        eqSmooth->setSubtitle("ANTI-HARSH (3.5–5.5 kHz)");
        eqAir->setTitle("AIR");
        eqAir->setSubtitle("AIR & BRILLIANCE (11.5 kHz)");

        if (cutKickButton)
            cutKickButton->setButtonText("CUT KICK (<140Hz)");
        if (cutSnareButton)
            cutSnareButton->setButtonText("CUT SNARE (<550Hz)");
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
            limitCard->setStep1Texts(DRUMFIX_STR("ШАГ 1: ПРОФИЛИРОВАНИЕ ОВЕРХЕДОВ"),
                                     DRUMFIX_STR("Выберите или перетащите WAV-файл оверхедов для выравнивания ударов"),
                                     DRUMFIX_STR("ВЫБРАТЬ WAV-ФАЙЛ"));
            limitCard->setStep2Title(DRUMFIX_STR("ШАГ 2: РЕЖИМ ЛИМИТЕРА"));
        }
        else
        {
            limitCard->setStep1Texts("STEP 1: OVERHEADS TRACK PROFILING",
                                     "Select or drag & drop overheads WAV file for per-hit leveling",
                                     "SELECT WAV FILE");
            limitCard->setStep2Title("STEP 2: LIMITER MODE");
        }
    }

    const juce::String cymbalLabelsRu[5] = {
        DRUMFIX_STR("СТЕРЕО-ТРЕК (ВСЕ ТАРЕЛКИ)"),
        DRUMFIX_STR("КРЭШ ЛЕВЫЙ (CRASH L)"),
        DRUMFIX_STR("КРЭШ ПРАВЫЙ (CRASH R)"),
        DRUMFIX_STR("РАЙД (RIDE)"),
        DRUMFIX_STR("ЧАЙНА / СПЛЭШ")
    };
    const juce::String cymbalLabelsEn[5] = {
        "STEREO TRACK (ALL CYMBALS)",
        "CRASH LEFT (CRASH L)",
        "CRASH RIGHT (CRASH R)",
        "RIDE",
        "CHINA / SPLASH"
    };

    for (int i = 0; i < 5; ++i)
    {
        if (cymbalButtons[(size_t)i])
            cymbalButtons[(size_t)i]->setButtonText(langIndex == 0 ? cymbalLabelsRu[i] : cymbalLabelsEn[i]);
    }

    updateSyncButtonText();
    setCymbalIndex(currentCymbal, false);
    repaint();
}

void OverheadsView::updateSyncButtonText()
{
    if (!overheadSyncButton) return;
    bool enabled = processor.isOverheadSyncEnabled();
    if (currentLanguage == 0)
    {
        overheadSyncButton->setButtonText(enabled ? DRUMFIX_STR("СИНХРОНИЗАЦИЯ OVERHEADS: ВКЛ")
                                                  : DRUMFIX_STR("СИНХРОНИЗАЦИЯ OVERHEADS: ВЫКЛ"));
    }
    else
    {
        overheadSyncButton->setButtonText(enabled ? "OVERHEADS SYNC: ON" : "OVERHEADS SYNC: OFF");
    }
    overheadSyncButton->setToggleState(enabled, juce::dontSendNotification);
}

void OverheadsView::updateCompInfo(int styleIdx)
{
    if (!compInfo || !compStyleCard) return;
    compInfo->clearEntries();
    const auto& opt = compStyleCard->getOption(styleIdx);
    if (currentLanguage == 0)
    {
        compInfo->addEntry(DRUMFIX_STR("ДИНАМИКА ОВЕРХЕДОВ"), Colors::accentAmber, "");
        compInfo->addEntry(opt.nameRu, opt.accentColor, opt.descRu);
        compInfo->setFooterText(DRUMFIX_STR("При настройке слушать со всей барабанной установкой, чтобы подобрать нужный звук."));
    }
    else
    {
        compInfo->addEntry("OVERHEADS DYNAMICS", Colors::accentAmber, "");
        compInfo->addEntry(opt.nameEn, opt.accentColor, opt.descEn);
        compInfo->setFooterText("Listen with the full drum kit when dialing in the desired tone.");
    }
}

void OverheadsView::broadcastOverheadsSync(const juce::String& paramId, float value, const juce::String& textData)
{
    if (!processor.isOverheadSyncEnabled())
        return;

    static std::atomic<bool> globalOverheadsSyncLock { false };
    if (globalOverheadsSyncLock.exchange(true))
        return;

    OverFix::OverheadsSyncBus::getInstance().broadcastChange(processor.getInstanceId(), paramId, value, textData);

    for (auto* otherContainer : DrumFixContainer::InstanceRegistry::getInstance().getAllInstances())
    {
        if (otherContainer != nullptr)
        {
            if (otherContainer->getActiveSlot() == (int)DrumFixContainer::SubPluginSlot::Overheads)
            {
                if (auto* overSub = dynamic_cast<OverFix::OverFixAudioProcessor*>(otherContainer->getSubProcessor((int)DrumFixContainer::SubPluginSlot::Overheads)))
                {
                    if (overSub != &processor && overSub->isOverheadSyncEnabled())
                    {
                        if (paramId == "comp_style" || paramId == "compPump" || paramId == "compAttack" || paramId == "sparkle" ||
                            paramId == "tightness" || paramId == "all_smooth" || paramId == "all_air" || paramId == "outputGain")
                        {
                            if (auto* p = overSub->getAPVTS().getParameter(paramId))
                                p->setValueNotifyingHost(p->convertTo0to1(value));
                        }
                        else if (paramId == "limiter_mode")
                        {
                            int mode = (int)value;
                            auto targetMode = (mode == 0) ? OverFix::FinalLimiterDSP::Mode::Smooth
                                            : (mode == 1) ? OverFix::FinalLimiterDSP::Mode::Hard
                                            : OverFix::FinalLimiterDSP::Mode::Off;
                            overSub->getFinalLimiter().setMode(targetMode);
                            if (auto* p = overSub->getAPVTS().getParameter("limiter_bypass"))
                                p->setValueNotifyingHost(mode == 2 ? 1.0f : 0.0f);
                            if (auto* p = overSub->getAPVTS().getParameter("limiter_mode"))
                                p->setValueNotifyingHost((float)mode / 2.0f);
                        }
                        else if (paramId == "audio_file")
                        {
                            juce::File f(textData);
                            if (f.existsAsFile())
                            {
                                overSub->setCurrentAudioFilePath(textData);
                                overSub->getFinalLimiter().triggerAudioFileAnalysisAsync(f);
                                int mode = (int)value;
                                auto targetMode = (mode == 0) ? OverFix::FinalLimiterDSP::Mode::Smooth
                                                : (mode == 1) ? OverFix::FinalLimiterDSP::Mode::Hard
                                                : OverFix::FinalLimiterDSP::Mode::Off;
                                overSub->getFinalLimiter().setMode(targetMode);
                                if (auto* p = overSub->getAPVTS().getParameter("limiter_bypass"))
                                    p->setValueNotifyingHost(mode == 2 ? 1.0f : 0.0f);
                                if (auto* p = overSub->getAPVTS().getParameter("limiter_mode"))
                                    p->setValueNotifyingHost((float)mode / 2.0f);
                            }
                        }
                    }
                }
            }
        }
    }

    globalOverheadsSyncLock.store(false);
}

void OverheadsView::loadAudioFile(const juce::File& file)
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

void OverheadsView::updateMetering()
{
    outputCard.setLevels(processor.getOutputPeakL(), processor.getOutputPeakR());
    visualizer.pushSample(processor.getOutputPeakL());
    visualizer.setSnareBleedDuckingDb(processor.getSnareBleedDuckingDb());

    // Check remote changes from other Overheads instances via OverheadsSyncBus
    uint64_t lastSeq = lastSyncSeq;
    juce::String sParam, sText;
    float sVal = 0.0f;
    while (OverFix::OverheadsSyncBus::getInstance().checkUpdate(processor.getInstanceId(), lastSeq, sParam, sVal, sText))
    {
        lastSyncSeq = lastSeq;
        if (!processor.isOverheadSyncEnabled())
            continue;

        if (sParam == "tightness" && tightnessFader)
        {
            tightnessFader->getSlider().setValue(sVal, juce::dontSendNotification);
        }
        else if (sParam == "all_smooth" && eqSmooth)
        {
            eqSmooth->getSlider().setValue(sVal, juce::dontSendNotification);
            visualizer.updateEQBandGain(0, -std::clamp(sVal * 0.01f, 0.0f, 1.0f) * 6.0f);
        }
        else if (sParam == "all_air" && eqAir)
        {
            eqAir->getSlider().setValue(sVal, juce::dontSendNotification);
            visualizer.updateEQBandGain(1, std::clamp(sVal * 0.01f, 0.0f, 1.0f) * 4.5f);
        }
        else if (sParam == "comp_style")
        {
            int sIdx = juce::jlimit(0, 2, (int)std::round(sVal));
            if (auto* p = processor.getAPVTS().getParameter("comp_style"))
                p->setValueNotifyingHost(p->convertTo0to1((float)sIdx));
            if (compStyleCard)
            {
                compStyleCard->syncFromParameter(sIdx);
                updateCompInfo(sIdx);
            }
        }
        else if (sParam == "compPump" || sParam == "compAttack" || sParam == "sparkle")
        {
            if (auto* p = processor.getAPVTS().getParameter(sParam))
                p->setValueNotifyingHost(p->convertTo0to1(sVal));
        }
        else if (sParam == "outputGain")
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
            int curParamStyle = juce::jlimit(0, 2, (int)std::round(p->load(std::memory_order_relaxed)));
            if (compStyleCard->getSelectedStyle() != curParamStyle)
            {
                compStyleCard->syncFromParameter(curParamStyle);
                updateCompInfo(curParamStyle);
            }
        }
    }

    if (currentTab == 0) // START
    {
        float outL[512] {};
        float outR[512] {};
        processor.getVisualizerBufferOut().getSamples(outL, outR, 512);
        visualizer.pushOverheadsSamples(outL, 512);
    }
    else if (currentTab == 1) // GATE
    {
        float reductionDb = processor.getTightnessReductionDb();
        tightnessFader->setGainReduction(reductionDb);

        float outSamplesL[512] {};
        float outSamplesR[512] {};
        processor.getVisualizerBufferOut().getSamples(outSamplesL, outSamplesR, 512);

        float env = processor.getTightnessEnvelope();
        visualizer.pushGateSamples(outSamplesL, 512, env, reductionDb);
    }
    else if (currentTab == 2) // EQ
    {
        if (eqSmooth && eqAir)
        {
            float valSmooth = (float)eqSmooth->getSlider().getValue();
            float valAir = (float)eqAir->getSlider().getValue();
            visualizer.updateEQBandGain(0, -std::clamp(valSmooth * 0.01f, 0.0f, 1.0f) * 6.0f);
            visualizer.updateEQBandGain(1, std::clamp(valAir * 0.01f, 0.0f, 1.0f) * 4.5f);
        }
    }
    else if (currentTab == 3) // COMP
    {
        float gr = processor.getDSP().getGainReductionDb();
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

        float inSamplesL[512] {};
        float inSamplesR[512] {};
        float outSamplesL[512] {};
        float outSamplesR[512] {};
        processor.getVisualizerBufferIn().getSamples(inSamplesL, inSamplesR, 512);
        processor.getVisualizerBufferOut().getSamples(outSamplesL, outSamplesR, 512);
        visualizer.pushCompressorSamples(inSamplesL, outSamplesL, 512, gr);
    }
    else if (currentTab == 4) // LIMIT
    {
        float inSamples[512] {};
        float outSamples[512] {};
        processor.getLatestFinalLimiterSamples(inSamples, outSamples, 512);
        float gr = processor.getFinalLimiterGR();
        float boost = processor.getFinalLimiter().getTargetGainDb();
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

void OverheadsView::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg(Colors::bgTop, bounds.getCentreX(), bounds.getY(),
                            Colors::bgBottom, bounds.getCentreX(), bounds.getBottom(), false);
    g.setGradientFill(bg);
    g.fillAll();
}

void OverheadsView::resized()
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

    if (currentTab == 0) // START: startInfo centered relative to visualizer graph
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
            if (cymbalButtons[(size_t)i])
                cymbalButtons[(size_t)i]->setBounds(startX + btnPadX, btnStartY + i * (btnH + btnSpacing), btnW, btnH);
        }

        int cutY = btnStartY + 5 * (btnH + btnSpacing) + 5;
        int cutW = (btnW - 8) / 2;
        int cutH = 27;
        if (cutKickButton)
            cutKickButton->setBounds(startX + btnPadX, cutY, cutW, cutH);
        if (cutSnareButton)
            cutSnareButton->setBounds(startX + btnPadX + cutW + 8, cutY, cutW, cutH);

        if (overheadSyncButton)
        {
            int syncY = cutY + cutH + 8;
            overheadSyncButton->setBounds(startX + btnPadX, syncY, btnW, 30);
        }
    }
    else if (currentTab == 1) // GATE: Info + 1 fader centered relative to graph
    {
        int spacing = 14;
        int infoW = 288;
        int faderW = 150;
        gateInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int totalW = faderW;
        int startX = visualizerCenterX - totalW / 2;
        tightnessFader->setBounds(startX, cardsY, faderW, cardsH);
    }
    else if (currentTab == 2) // EQ: 2 faders centered
    {
        int faderW = 150;
        int spacing = 14;
        int totalW = 2 * faderW + spacing;
        int startX = visualizerCenterX - totalW / 2;

        eqSmooth->setBounds(startX, cardsY, faderW, cardsH);
        eqAir->setBounds(startX + faderW + spacing, cardsY, faderW, cardsH);
    }
    else if (currentTab == 3) // COMP: Info + Style Card
    {
        int spacing = 14;
        int infoW = 300;
        compInfo->setBounds(marginX, cardsY, infoW, cardsH);

        int styleX = compInfo->getRight() + spacing;
        int styleW = outputCard.getX() - 14 - styleX;
        if (compStyleCard)
            compStyleCard->setBounds(styleX, cardsY, styleW, cardsH);
    }
    else if (currentTab == 4 && limitCard) // LIMIT
    {
        limitCard->setBounds(marginX, cardsY, outputCard.getX() - marginX - 14, cardsH);
    }
}

} // namespace DrumFixUI
