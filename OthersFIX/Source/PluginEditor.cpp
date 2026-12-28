#include "PluginEditor.h"
#include "Common/Localization.h"

namespace AsanovSound
{

OthersFixAudioProcessorEditor::OthersFixAudioProcessorEditor(OthersFixAudioProcessor& p)
    : AudioProcessorEditor(&p)
    , processor(p)
    , styleView(p.getAPVTS())
    , eqView(p.getAPVTS())
    , compView(p.getAPVTS())
{
    // Window dimensions matching DrumFIX (1040 x 780 px)
    setResizable(true, true);
    setResizeLimits(780, 580, 2080, 1560);
    setSize(1040, 780);

    // Add module views
    addChildComponent(styleView);
    addChildComponent(eqView);
    addChildComponent(compView);

    // Header callbacks
    header.onStylePresetChanged = [this](int presetIdx)
    {
        processor.hasManualModuleSelection.store(true, std::memory_order_relaxed);
        processor.setConfigured(true);
        lastSeenConfigured = true;
        setPreset(presetIdx);
        processor.setPreset(presetIdx, true);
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
            styleView.setPreset(presetIdx);
            eqView.setPreset(presetIdx);
            compView.setPreset(presetIdx);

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
            styleView.setPreset(6);
            eqView.setPreset(6);
            compView.setPreset(6);
            AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(processor.globalHubInstanceId, true, 6);
        }
        processor.markHistoryDirty();
    };

    header.onSavePresetClicked = [this]()
    {
        processor.flushHistoryPending();
        processor.saveCustomPresetState();
        processor.isUserModified.store(true, std::memory_order_relaxed);
        processor.setCurrentPresetIndex(6);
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
        if (auto* param = processor.getAPVTS().getParameter("master_bypass"))
            param->setValueNotifyingHost(bypassed ? 1.0f : 0.0f);
    };

    header.onLanguageChanged = [this](int lang)
    {
        setLanguage(lang);
    };
    addAndMakeVisible(header);

    // TabBar callbacks
    tabBar.onTabChanged = [this](int tabIdx)
    {
        setTab(tabIdx);
    };
    addAndMakeVisible(tabBar);

    // FirstBootScreen callbacks
    firstBoot.onInstrumentSelected = [this](int preset)
    {
        processor.hasManualModuleSelection.store(true, std::memory_order_relaxed);
        processor.setConfigured(true);
        lastSeenConfigured = true;
        setPreset(preset);
        processor.setPreset(preset, true);
        updateWelcomeVisibility();
    };
    addChildComponent(firstBoot);

    // Initial state
    lastSeenConfigured = processor.isConfigured();
    setPreset(processor.getPreset());
    setTab(0);
    setLanguage(0); // Russian by default
    updateWelcomeVisibility();

    // Initial Global Hub Genre Snapshot sync
    {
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
    }

    updateWelcomeVisibility();

    // Check command line arguments for testing
    auto cmd = juce::JUCEApplicationBase::getCommandLineParameters();
    if (cmd.contains("--boot") || cmd.contains("--firstboot"))
    {
        processor.setConfigured(false);
        updateWelcomeVisibility();
    }
    else if (cmd.contains("--preset=0") || cmd.contains("--preset=piano")) header.onStylePresetChanged(0);
    else if (cmd.contains("--preset=1") || cmd.contains("--preset=organ")) header.onStylePresetChanged(1);
    else if (cmd.contains("--preset=2") || cmd.contains("--preset=strings")) header.onStylePresetChanged(2);
    else if (cmd.contains("--preset=3") || cmd.contains("--preset=synth_pad")) header.onStylePresetChanged(3);
    else if (cmd.contains("--preset=4") || cmd.contains("--preset=synth_lead")) header.onStylePresetChanged(4);

    if (cmd.contains("--tab=style") || cmd.contains("--tab=0")) setTab(0);
    else if (cmd.contains("--tab=eq") || cmd.contains("--tab=1")) setTab(1);
    else if (cmd.contains("--tab=comp") || cmd.contains("--tab=2")) setTab(2);

    if (cmd.contains("--lang=en") || cmd.contains("--lang=1")) setLanguage(1);
    else if (cmd.contains("--lang=ru") || cmd.contains("--lang=0")) setLanguage(0);

    updateUndoRedoButtons();
    startTimerHz(30);
}

OthersFixAudioProcessorEditor::~OthersFixAudioProcessorEditor()
{
    stopTimer();
    firstBoot.onInstrumentSelected = nullptr;
    header.onStylePresetChanged = nullptr;
    header.onPresetChanged = nullptr;
    header.onSavePresetClicked = nullptr;
    header.onUndoClicked = nullptr;
    header.onRedoClicked = nullptr;
    header.onLanguageChanged = nullptr;
    header.onBypassToggled = nullptr;
    tabBar.onTabChanged = nullptr;
}

void OthersFixAudioProcessorEditor::updateWelcomeVisibility()
{
    bool showWelcome = !processor.isConfigured();
    firstBoot.setVisible(showWelcome);
    tabBar.setVisible(!showWelcome);

    styleView.setVisible(false);
    eqView.setVisible(!showWelcome);
    compView.setVisible(false);

    resized();
    repaint();
}

void OthersFixAudioProcessorEditor::setTab(int tabIndex)
{
    currentTab = 0;
    tabBar.setActiveTab(0);

    bool showWelcome = !processor.isConfigured();
    styleView.setVisible(false);
    eqView.setVisible(!showWelcome);
    compView.setVisible(false);
}

void OthersFixAudioProcessorEditor::setPreset(int presetIndex)
{
    currentPreset = presetIndex;
    header.setStylePresetIndex(presetIndex);
    tabBar.setStylePreset(presetIndex);

    styleView.setPreset(presetIndex);
    eqView.setPreset(presetIndex);
    compView.setPreset(presetIndex);

    refreshPresetList();
    repaint();
}

void OthersFixAudioProcessorEditor::setLanguage(int langIndex)
{
    currentLanguage = langIndex;
    AsanovSound::Localization::setLanguage(langIndex == 0 ? AsanovSound::Language::Russian : AsanovSound::Language::English);
    header.setLanguage(langIndex);
    tabBar.setLanguage(langIndex);

    styleView.setLanguage(langIndex);
    eqView.setLanguage(langIndex);
    compView.setLanguage(langIndex);

    refreshPresetList();
    repaint();
}

void OthersFixAudioProcessorEditor::refreshPresetList()
{
    bool isRu = (currentLanguage == 0);
    juce::StringArray presets = {
        "Studio Tight",
        "Modern Rock",
        "Punchy Metal",
        "Pop-Punk",
        "Vintage Warm",
        "Acoustic Ballad",
        isRu ? OTHERSFIX_STR("ПОЛЬЗОВАТЕЛЬСКИЙ") : "Custom"
    };
    header.setPresetList(presets, processor.getCurrentPresetIndex());
}

void OthersFixAudioProcessorEditor::updateUndoRedoButtons()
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

void OthersFixAudioProcessorEditor::syncUIFromProcessorHistory()
{
    lastSeenConfigured = processor.isConfigured();
    setPreset(processor.getPreset());
    const int gp = processor.getCurrentPresetIndex();
    lastSeenLocalPreset = gp;
    header.setPresetIndex(gp);
    if (auto* bp = processor.getAPVTS().getRawParameterValue("master_bypass"))
        header.setBypassState(bp->load(std::memory_order_relaxed) > 0.5f);
    updateWelcomeVisibility();
    repaint();
    lastUndoCount = -1;
    lastRedoCount = -1;
    updateUndoRedoButtons();
}

void OthersFixAudioProcessorEditor::timerCallback()
{
    AsanovSound::InterPluginOfflineScanner::getInstance().checkAndPerformScanIfNeeded();
    updateUndoRedoButtons();

    bool configured = processor.isConfigured();
    int activePreset = processor.getPreset();
    if (configured != lastSeenConfigured || (configured && activePreset != currentPreset))
    {
        lastSeenConfigured = configured;
        setPreset(activePreset);
        updateWelcomeVisibility();
    }

    if (processor.getPreset() != currentPreset)
    {
        setPreset(processor.getPreset());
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
                styleView.setPreset(targetGenre);
                eqView.setPreset(targetGenre);
                compView.setPreset(targetGenre);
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

        eqView.pushOscilloscopeSample(sample);
        eqView.updateTelemetryFromParameters();
        eqView.setTelemetry(0.0f, processor.isVocalDuckActive(), processor.isSnareDuckActive());
        eqView.setOutputLevels(peakL, peakR);

        // Push health status to global hub
        globalHub.updateHealthStatus(processor.globalHubInstanceId,
                                     processor.hasMonoRoutingError.load(std::memory_order_relaxed),
                                     processor.hasInputOverload.load(std::memory_order_relaxed),
                                     currentPreset,
                                     false,
                                     processor.isTrackCalibrated.load(std::memory_order_relaxed));

        repaint(0, getHeight() - 24, getWidth(), 24);
    }
}

void OthersFixAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff121519));

    // Footer Strip (24 px) when configured
    // Local Preset Sync (e.g. user moved a fader -> update to Custom)
    int currentProcPreset = processor.getCurrentPresetIndex();
    if (currentProcPreset != lastSeenLocalPreset)
    {
        lastSeenLocalPreset = currentProcPreset;
        header.setPresetIndex(currentProcPreset);
    }

    if (processor.isConfigured())
    {
        const int footerHeight = 24;
        auto footerRect = juce::Rectangle<int>(0, getHeight() - footerHeight, getWidth(), footerHeight);
        const bool isRu = (currentLanguage == 0);
        const bool monoErr = processor.hasMonoRoutingError.load(std::memory_order_relaxed);
        const bool inClip = processor.hasInputOverload.load(std::memory_order_relaxed);

        if (monoErr)
        {
            // Priority 1: Critical tracking error (Big Red)
            g.setColour(juce::Colour(0xff3d1418));
            g.fillRect(footerRect);
            g.setColour(juce::Colour(0xffff3b30));
            g.drawRect(footerRect, 1);

            g.setFont(OthersFixUI::getUnifiedFont(11.0f, true));
            g.setColour(juce::Colour(0xffff453a));
            juce::String errTxt = !isRu ? "⚠ SWITCH TRACK OUTPUT FROM MONO TO STEREO (○○ / INTERLEAVE)"
                                        : OTHERSFIX_STR("⚠ ПЕРЕВЕДИТЕ ВЫВОД МОНО-ДОРОЖКИ В СТЕРЕО (КНОПКА ○○ / INTERLEAVE)");
            g.drawFittedText(errTxt, footerRect, juce::Justification::centred, 1);
        }
        else if (inClip)
        {
            // Priority 2: Input overload (Orange-Red)
            g.setColour(juce::Colour(0xff2a1608));
            g.fillRect(footerRect);
            g.setColour(juce::Colour(0xffff9800));
            g.drawRect(footerRect, 1);

            g.setFont(OthersFixUI::getUnifiedFont(10.5f, true));
            g.setColour(juce::Colour(0xffffb74d));
            juce::String clipTxt = !isRu ? "⚠ INPUT OVERLOAD! Lower clip gain or run GLOBAL LEARN"
                                         : OTHERSFIX_STR("⚠ ПЕРЕГРУЗКА ВХОДА! Уменьшите гейн клипа или запустите GLOBAL LEARN");
            g.drawFittedText(clipTxt, footerRect, juce::Justification::centred, 1);
        }
        else
        {
            // Priority 3: Normal mode
            g.setColour(juce::Colour(0xff0e1115));
            g.fillRect(footerRect);
            g.setColour(juce::Colour(0xff222a36));
            g.drawHorizontalLine(footerRect.getY(), 0.0f, (float)getWidth());

            int64_t nowMs = juce::Time::currentTimeMillis();
            if (nowMs - processor.autoRoutedTimestampMs.load(std::memory_order_relaxed) < 4000
                && processor.lastAutoRoutedTrackName.isNotEmpty())
            {
                g.setColour(OthersFixUI::Colors::neonCyan);
                g.fillEllipse((float)footerRect.getX() + 16.0f, (float)footerRect.getY() + 8.0f, 8.0f, 8.0f);

                g.setFont(OthersFixUI::getUnifiedFont(11.0f, true));
                g.setColour(OthersFixUI::Colors::neonCyan);
                juce::String statusText = !isRu
                    ? ("AUTO-ROUTED FROM TRACK \xc2\xab" + processor.lastAutoRoutedTrackName + "\xc2\xbb \xe2\x9e\x94 " + processor.autoRoutedModuleNameEng)
                    : (juce::String::fromUTF8("АВТО-ВЫБОР ПО ДОРОЖКЕ «") + processor.lastAutoRoutedTrackName + juce::String::fromUTF8("» ➔ ") + processor.autoRoutedModuleNameRus);
                g.drawFittedText(statusText, footerRect.withTrimmedLeft(32).withTrimmedRight(16), juce::Justification::centredLeft, 1);
            }
            else
            {
                g.setColour(OthersFixUI::Colors::neonCyan);
                g.fillEllipse((float)footerRect.getX() + 16.0f, (float)footerRect.getY() + 8.0f, 8.0f, 8.0f);

                g.setFont(OthersFixUI::getUnifiedFont(11.0f, true));
                g.setColour(OthersFixUI::Colors::textMuted);
                juce::String statusText = !isRu ? "OTHERSFIX ENGINE: ACTIVE // ZERO-LATENCY DSP READY"
                                                : OTHERSFIX_STR("OTHERSFIX: АКТИВЕН // АЛГОРИТМЫ ОБРАБОТКИ ГОТОВЫ К РАБОТЕ");
                g.drawFittedText(statusText, footerRect.withTrimmedLeft(32).withTrimmedRight(16), juce::Justification::centredLeft, 1);
            }
        }
    }
}

void OthersFixAudioProcessorEditor::resized()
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

        styleView.setBounds(0, viewY, getWidth(), viewH);
        eqView.setBounds(0, viewY, getWidth(), viewH);
        compView.setBounds(0, viewY, getWidth(), viewH);
    }
}

} // namespace AsanovSound
