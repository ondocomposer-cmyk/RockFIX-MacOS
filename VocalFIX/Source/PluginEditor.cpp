#include "PluginEditor.h"
#include "Common/Localization.h"
#include <array>

namespace AsanovSound
{

VocalFixAudioProcessorEditor::VocalFixAudioProcessorEditor(VocalFixAudioProcessor& p)
    : AudioProcessorEditor(&p)
    , processor(p)
    , startView(p.getAPVTS())
    , eqView(p.getAPVTS())
    , compView(p.getAPVTS())
    , satView(p.getAPVTS())
    , spaceView(p.getAPVTS())
{
    // Window dimensions matching DrumFIX (1040 x 780 px)
    setResizable(true, true);
    setResizeLimits(780, 580, 2080, 1560);
    setSize(1040, 780);

    // Add module views
    addChildComponent(startView);
    addChildComponent(eqView);
    addChildComponent(compView);
    addChildComponent(satView);
    addChildComponent(spaceView);

    // Header callbacks
    header.onModeChanged = [this](int slot)
    {
        processor.hasManualModuleSelection.store(true, std::memory_order_relaxed);
        processor.setConfigured(true);
        lastSeenConfigured = true;
        setMode(slot, true);
        processor.setCurrentPresetIndex(0);
        updateWelcomeVisibility();
    };

    header.onPresetChanged = [this](int presetIdx)
    {
        processor.flushHistoryPending();
        if (presetIdx >= 0 && presetIdx <= 5)
        {
            processor.saveCustomPresetState();
            processor.applyGenreSnapshot(presetIdx);
            processor.setCurrentPresetIndex(presetIdx);
            processor.isUserModified.store(false, std::memory_order_relaxed);
            lastSeenLocalPreset = presetIdx;
            header.setPresetIndex(presetIdx);
            auto& globalHub = AsanovSound::InterPluginGlobalHub::getInstance();
            globalHub.broadcastGenreSnapshot(presetIdx, true);
            lastSeenGlobalSnapshotEpoch = globalHub.getSnapshotEpoch();
            processor.lastSeenGlobalSnapshotEpoch.store(lastSeenGlobalSnapshotEpoch, std::memory_order_relaxed);
        }
        else if (presetIdx == 6)
        {
            processor.restoreCustomPresetState();
            processor.isUserModified.store(true, std::memory_order_relaxed);
            processor.setCurrentPresetIndex(6);
            lastSeenLocalPreset = 6;
            header.setPresetIndex(6);
            AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(processor.globalHubInstanceId, true, 6);
        }

        startView.syncFromParameters();
        eqView.syncFromParameters();
        compView.syncFromParameters();
        satView.syncFromParameters();
        spaceView.syncFromParameters();
        processor.markHistoryDirty();
    };

    header.onSavePresetClicked = [this]()
    {
        processor.flushHistoryPending();
        processor.saveCustomPresetState();
        processor.setCurrentPresetIndex(6);
        processor.isUserModified.store(true, std::memory_order_relaxed);
        lastSeenLocalPreset = 6;
        header.setPresetIndex(6);
        AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(processor.globalHubInstanceId, true, 6);
        processor.markHistoryDirty();
    };

    header.onUndoClicked = [this]()
    {
        if (processor.performUndo())
            syncUIFromProcessorHistory();
    };

    header.onRedoClicked = [this]()
    {
        if (processor.performRedo())
            syncUIFromProcessorHistory();
    };

    header.onBypassToggled = [this](bool bypassed)
    {
        if (auto* p = processor.getAPVTS().getParameter("master_bypass"))
            p->setValueNotifyingHost(bypassed ? 1.0f : 0.0f);
    };

    header.onLanguageChanged = [this](int lang)
    {
        processor.setLanguage(lang);
        setLanguage(lang);
    };
    addAndMakeVisible(header);

    // TabBar callbacks
    tabBar.onTabChanged = [this](int tabIdx)
    {
        processor.setActiveTab(tabIdx);
        setTab(tabIdx);
    };
    addAndMakeVisible(tabBar);

    eqView.onBrightSandHoverChanged = [this](bool hovered)
    {
        if (isBrightSandHovered != hovered)
        {
            isBrightSandHovered = hovered;
            repaint(0, getHeight() - 24, getWidth(), 24);
        }
    };

    // FirstBootScreen callbacks
    firstBoot.onInstrumentSelected = [this](int slot)
    {
        processor.hasManualModuleSelection.store(true, std::memory_order_relaxed);
        processor.setConfigured(true);
        lastSeenConfigured = true;
        setMode(slot, true);
        processor.setCurrentPresetIndex(0);
        updateWelcomeVisibility();
    };
    addChildComponent(firstBoot);

    lastSeenConfigured = processor.isConfigured();
    // Initial state restored from processor (persisted values preserved, no reset!)
    setMode(processor.getActiveMode(), false);
    setTab(processor.getActiveTab());
    setLanguage(processor.getLanguage());
    header.setBypassState(processor.getBypass());

    auto& globalHub = AsanovSound::InterPluginGlobalHub::getInstance();
    uint32_t currentHubEpoch = globalHub.getSnapshotEpoch();
    uint32_t procEpoch = processor.lastSeenGlobalSnapshotEpoch.load(std::memory_order_relaxed);

    if (currentHubEpoch > 0)
    {
        int targetGenre = globalHub.getActiveGenreSnapshot();
        if (targetGenre >= 0 && targetGenre <= 5)
        {
            processor.applyGenreSnapshot(targetGenre);
            processor.setCurrentPresetIndex(targetGenre);
            processor.isUserModified.store(false, std::memory_order_relaxed);
        }
        processor.lastSeenGlobalSnapshotEpoch.store(currentHubEpoch, std::memory_order_relaxed);
    }

    lastSeenGlobalSnapshotEpoch = currentHubEpoch;
    int currentPreset = processor.getCurrentPresetIndex();
    lastSeenLocalPreset = currentPreset;
    header.setPresetIndex(currentPreset);
    updateWelcomeVisibility();

    // Check command line arguments for testing
    auto cmd = juce::JUCEApplicationBase::getCommandLineParameters();
    if (cmd.contains("--boot") || cmd.contains("--firstboot"))
    {
        processor.setConfigured(false);
        updateWelcomeVisibility();
    }
    else if (cmd.contains("--mode=aggressive") || cmd.contains("--mode=0"))
        header.onModeChanged(0);
    else if (cmd.contains("--mode=melodic") || cmd.contains("--mode=1"))
        header.onModeChanged(1);
    else if (cmd.contains("--mode=backing") || cmd.contains("--mode=2"))
        header.onModeChanged(2);

    if (cmd.contains("--tab=eq") || cmd.contains("--tab=0"))
        setTab(0);
    else if (cmd.contains("--tab=sat") || cmd.contains("--tab=1"))
        setTab(1);

    if (cmd.contains("--preset=1") || cmd.contains("--preset=rock"))
        header.onPresetChanged(1);
    else if (cmd.contains("--preset=2") || cmd.contains("--preset=metal"))
        header.onPresetChanged(2);
    else if (cmd.contains("--preset=3") || cmd.contains("--preset=vintage"))
        header.onPresetChanged(3);
    else if (cmd.contains("--preset=4") || cmd.contains("--preset=tight"))
        header.onPresetChanged(4);

    if (cmd.contains("--lang=en") || cmd.contains("--lang=1"))
        setLanguage(1);
    else if (cmd.contains("--lang=ru") || cmd.contains("--lang=0"))
        setLanguage(0);

    updateUndoRedoButtons();
    startTimerHz(30);
}

VocalFixAudioProcessorEditor::~VocalFixAudioProcessorEditor()
{
    stopTimer();
    firstBoot.onInstrumentSelected = nullptr;
    header.onModeChanged = nullptr;
    header.onPresetChanged = nullptr;
    header.onSavePresetClicked = nullptr;
    header.onUndoClicked = nullptr;
    header.onRedoClicked = nullptr;
    header.onLanguageChanged = nullptr;
    header.onBypassToggled = nullptr;
    tabBar.onTabChanged = nullptr;
    eqView.onBrightSandHoverChanged = nullptr;
}

void VocalFixAudioProcessorEditor::updateWelcomeVisibility()
{
    bool showWelcome = !processor.isConfigured();
    firstBoot.setVisible(showWelcome);
    tabBar.setVisible(!showWelcome);

    startView.setVisible(false);
    compView.setVisible(false);
    spaceView.setVisible(false);

    eqView.setVisible(!showWelcome && currentTab == 0);
    satView.setVisible(!showWelcome && currentTab == 1);

    resized();
    repaint();
}

void VocalFixAudioProcessorEditor::setTab(int tabIndex)
{
    currentTab = std::clamp(tabIndex, 0, 1);
    tabBar.setActiveTab(currentTab);

    bool showWelcome = !processor.isConfigured();
    startView.setVisible(false);
    compView.setVisible(false);
    spaceView.setVisible(false);

    eqView.setVisible(!showWelcome && currentTab == 0);
    satView.setVisible(!showWelcome && currentTab == 1);

    if (currentTab != 0 && isBrightSandHovered)
    {
        isBrightSandHovered = false;
        repaint(0, getHeight() - 24, getWidth(), 24);
    }

    if (!showWelcome)
    {
        if (currentTab == 0) eqView.syncFromParameters();
        else if (currentTab == 1) satView.syncFromParameters();
    }
}

void VocalFixAudioProcessorEditor::setMode(int modeIndex, bool applyDefaults)
{
    currentMode = modeIndex;
    processor.setActiveMode(modeIndex, applyDefaults);
    header.setModeIndex(modeIndex);
    tabBar.setVocalMode(modeIndex);

    startView.setVocalMode(modeIndex);
    eqView.setVocalMode(modeIndex);
    compView.setVocalMode(modeIndex);
    satView.setVocalMode(modeIndex);
    spaceView.setVocalMode(modeIndex);

    startView.syncFromParameters();
    eqView.syncFromParameters();
    compView.syncFromParameters();
    satView.syncFromParameters();
    spaceView.syncFromParameters();

    refreshPresetList();
    repaint();
}

void VocalFixAudioProcessorEditor::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    AsanovSound::Localization::setLanguage(langIndex == 0 ? AsanovSound::Language::Russian : AsanovSound::Language::English);
    header.setLanguage(langIndex);
    tabBar.setLanguage(langIndex);

    startView.setLanguage(langIndex);
    eqView.setLanguage(langIndex);
    compView.setLanguage(langIndex);
    satView.setLanguage(langIndex);
    spaceView.setLanguage(langIndex);

    refreshPresetList();
    repaint();
}

void VocalFixAudioProcessorEditor::refreshPresetList()
{
    bool isRu = (currentLanguage == 0);
    juce::StringArray presets = {
        "Studio Tight",
        "Modern Rock",
        "Punchy Metal",
        "Pop-Punk",
        "Vintage Warm",
        "Acoustic Ballad",
        isRu ? VOCALFIX_STR("ПОЛЬЗОВАТЕЛЬСКИЙ") : "Custom"
    };
    header.setPresetList(presets, processor.getCurrentPresetIndex());
}

void VocalFixAudioProcessorEditor::updateUndoRedoButtons()
{
    const bool cu = processor.canUndo();
    const int uc = processor.getUndoCount();
    const bool cr = processor.canRedo();
    const int rc = processor.getRedoCount();
    if (cu != lastCanUndo || uc != lastUndoCount || cr != lastCanRedo || rc != lastRedoCount)
    {
        lastCanUndo = cu;
        lastUndoCount = uc;
        lastCanRedo = cr;
        lastRedoCount = rc;
        header.setUndoRedoState(cu, uc, cr, rc);
    }
}

void VocalFixAudioProcessorEditor::syncUIFromProcessorHistory()
{
    lastSeenConfigured = processor.isConfigured();
    currentMode = processor.getActiveMode();
    header.setModeIndex(currentMode);
    tabBar.setVocalMode(currentMode);

    startView.setVocalMode(currentMode);
    eqView.setVocalMode(currentMode);
    compView.setVocalMode(currentMode);
    satView.setVocalMode(currentMode);
    spaceView.setVocalMode(currentMode);

    startView.syncFromParameters();
    eqView.syncFromParameters();
    compView.syncFromParameters();
    satView.syncFromParameters();
    spaceView.syncFromParameters();

    const int gp = processor.getCurrentPresetIndex();
    lastSeenLocalPreset = gp;
    refreshPresetList();
    header.setPresetIndex(gp);
    header.setBypassState(processor.getBypass());
    setTab(processor.getActiveTab());
    updateWelcomeVisibility();
    repaint();
    lastUndoCount = -1;
    lastRedoCount = -1;
    updateUndoRedoButtons();
}

void VocalFixAudioProcessorEditor::timerCallback()
{
    AsanovSound::InterPluginOfflineScanner::getInstance().checkAndPerformScanIfNeeded();
    updateUndoRedoButtons();

    bool configured = processor.isConfigured();
    int activeMode = processor.getActiveMode();
    if (configured != lastSeenConfigured || (configured && activeMode != currentMode))
    {
        lastSeenConfigured = configured;
        setMode(activeMode, false);
        updateWelcomeVisibility();
    }

    // Project-wide Global Hub Genre Snapshot Sync
    auto& globalHub = AsanovSound::InterPluginGlobalHub::getInstance();
    uint32_t hubEpoch = globalHub.getSnapshotEpoch();
    if (hubEpoch != lastSeenGlobalSnapshotEpoch && hubEpoch > 0)
    {
        lastSeenGlobalSnapshotEpoch = hubEpoch;
        processor.lastSeenGlobalSnapshotEpoch.store(hubEpoch, std::memory_order_relaxed);
        int targetGenre = globalHub.getActiveGenreSnapshot();
        if (targetGenre >= 0 && targetGenre <= 5)
        {
            if (processor.getCurrentPresetIndex() != targetGenre)
            {
                processor.saveCustomPresetState();
                processor.applyGenreSnapshot(targetGenre);
                processor.setCurrentPresetIndex(targetGenre);
                processor.isUserModified.store(false, std::memory_order_relaxed);
                lastSeenLocalPreset = targetGenre;
                header.setPresetIndex(targetGenre);
                startView.syncFromParameters();
                eqView.syncFromParameters();
                compView.syncFromParameters();
                satView.syncFromParameters();
                spaceView.syncFromParameters();
            }
        }
    }

    // Local Preset Sync (e.g. user moved a fader -> update to Custom)
    int currentProcPreset = processor.getCurrentPresetIndex();
    if (currentProcPreset != lastSeenLocalPreset)
    {
        lastSeenLocalPreset = currentProcPreset;
        header.setPresetIndex(currentProcPreset);
    }

    if (processor.isConfigured())
    {
        float sample = processor.getLatestSample();
        float peakL = processor.getPeakL();
        float peakR = processor.getPeakR();

        if (currentTab == 0)
        {
            eqView.pushOscilloscopeSample(sample);
            eqView.updateTelemetryFromParameters();
            eqView.setDeEsserGR(processor.getDeEsserGR());
            eqView.setOutputLevels(peakL, peakR);
        }
        else if (currentTab == 1)
        {
            std::array<float, 512> satIn {};
            std::array<float, 512> satOut {};
            processor.getLatestSaturationSamples(satIn.data(), satOut.data(), satIn.size());
            satView.pushSaturationSamples(satIn.data(), satOut.data(), (int)satIn.size(), processor.getGritDrive(), 0.0f);
            satView.setOutputLevels(peakL, peakR);
        }

        if (currentMode == 2)
        {
            repaint(0, getHeight() - 24, getWidth(), 24);
        }

        // Push health status to global hub
        globalHub.updateHealthStatus(processor.globalHubInstanceId,
                                     processor.hasMonoRoutingError.load(std::memory_order_relaxed),
                                     processor.hasInputOverload.load(std::memory_order_relaxed),
                                     currentMode,
                                     false,
                                     processor.isTrackCalibrated.load(std::memory_order_relaxed));
    }
}

void VocalFixAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff121519));

    // Footer Strip (24 px)
    if (processor.isConfigured())
    {
        auto footerRect = juce::Rectangle<int>(0, getHeight() - 24, getWidth(), 24);
        g.setColour(juce::Colour(0xff0e1115));
        g.fillRect(footerRect);

        // Top subtle divider line
        g.setColour(juce::Colour(0xff222a36));
        g.drawHorizontalLine(footerRect.getY(), 0.0f, (float)getWidth());

        const bool isRu = (currentLanguage == 0);
        using namespace VocalFixUI;

        juce::Colour dotCol = Colors::neonCyan;
        juce::Colour textCol = Colors::mintWhite;
        juce::String statusText;

        if (isBrightSandHovered)
        {
            dotCol = Colors::neonCyan;
            textCol = Colors::mintWhite;
            statusText = isRu
                ? VOCALFIX_STR("ЯРКОСТЬ / ПЕСОК: Поднимает общие высокие (от 6 кГц) и добавляет мягкий гармоник-эксайтер для дорогого зернистого верха")
                : "BRIGHT / SAND: Boosts high shelf (6 kHz+) and drives a smooth harmonic exciter for silky top-end air";
        }
        else if (currentMode == 2)
        {
            const bool isConnected = processor.isLeadConnected();
            const bool isDucking = processor.isBackingDuckingActive();
            dotCol = isDucking ? Colors::accentGreen
                               : (isConnected ? Colors::neonCyan : Colors::textMuted);
            textCol = isConnected ? Colors::mintWhite : Colors::textMuted;

            if (isConnected)
            {
                statusText = isRu
                    ? VOCALFIX_STR("LEAD VOCAL DUCKING: АКТИВЕН (-3.0 dB @ 2.0 kHz | -1.8 dB ОБЩИЙ УРОВЕНЬ)")
                    : "LEAD VOCAL DUCKING: ACTIVE (-3.0 dB @ 2.0 kHz | -1.8 dB LEVEL)";
            }
            else
            {
                statusText = isRu
                    ? VOCALFIX_STR("LEAD VOCAL DUCKING: ОЖИДАНИЕ (СВЯЗЬ С ЛИД-ТРЕКОМ НЕ ОБНАРУЖЕНА)")
                    : "LEAD VOCAL DUCKING: STANDBY (WAITING FOR LEAD VOCAL TRACK)";
            }
        }
        else
        {
            dotCol = Colors::neonCyan;
            textCol = Colors::textMuted;
            statusText = isRu
                ? VOCALFIX_STR("VOCALFIX: АКТИВЕН // АЛГОРИТМЫ ОБРАБОТКИ ГОТОВЫ К РАБОТЕ")
                : "VOCALFIX: ACTIVE // STUDIO VOCAL PROCESSING READY";
        }

        // Indicator dot
        g.setColour(dotCol);
        g.fillEllipse((float)footerRect.getX() + 16.0f, (float)footerRect.getY() + 8.0f, 8.0f, 8.0f);

        g.setFont(getUnifiedFont(11.0f, true));
        g.setColour(textCol);
        g.drawFittedText(statusText, footerRect.withTrimmedLeft(32).withTrimmedRight(16), juce::Justification::centredLeft, 1, 0.7f);
    }
}

void VocalFixAudioProcessorEditor::resized()
{
    header.setBounds(0, 0, getWidth(), headerHeight);

    const int footerHeight = processor.isConfigured() ? 24 : 0;

    if (!processor.isConfigured())
    {
        firstBoot.setBounds(0, headerHeight, getWidth(), getHeight() - headerHeight);
        tabBar.setBounds(0, 0, 0, 0);
    }
    else
    {
        tabBar.setBounds(0, headerHeight, getWidth(), tabBarHeight);
        int viewY = headerHeight + tabBarHeight;
        int viewH = getHeight() - viewY - footerHeight;

        eqView.setBounds(0, viewY, getWidth(), viewH);
        satView.setBounds(0, viewY, getWidth(), viewH);
    }
}

} // namespace AsanovSound
