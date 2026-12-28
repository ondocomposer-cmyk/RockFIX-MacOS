#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common/Localization.h"

MasterFixAudioProcessorEditor::MasterFixAudioProcessorEditor(MasterFixAudioProcessor& p)
    : AudioProcessorEditor(&p), audioProcessor(p)
{
    // Window dimensions: Standard 1040x780 px matching DrumFIX
    setResizable(true, true);
    setResizeLimits(780, 580, 2080, 1560);
    setSize(1040, 780);

    // 1. Header Component
    header.onPresetChanged = [this](int presetIdx)
    {
        handlePresetChange(presetIdx);
    };
    header.onSavePresetClicked = [this]()
    {
        audioProcessor.flushHistoryPending();
        audioProcessor.saveCustomPresetState();
        audioProcessor.setPreset(6);
        audioProcessor.isUserModified.store(true, std::memory_order_relaxed);
        lastSeenLocalPreset = 6;
        header.setPresetIndex(6);
        if (startView != nullptr) startView->repaint();
        audioProcessor.markHistoryDirty();
    };
    header.onUndoClicked = [this]()
    {
        if (audioProcessor.performUndo())
            syncUIFromProcessorHistory();
    };
    header.onRedoClicked = [this]()
    {
        if (audioProcessor.performRedo())
            syncUIFromProcessorHistory();
    };
    header.setPresetIndex(audioProcessor.getPreset());

    auto& globalHub = AsanovSound::InterPluginGlobalHub::getInstance();
    uint32_t currentHubEpoch = globalHub.getSnapshotEpoch();
    uint32_t procEpoch = audioProcessor.lastSeenGlobalSnapshotEpoch.load(std::memory_order_relaxed);

    if (procEpoch < currentHubEpoch && currentHubEpoch > 0)
    {
        int targetGenre = globalHub.getActiveGenreSnapshot();
        if (targetGenre >= 0 && targetGenre <= 5)
        {
            audioProcessor.setPreset(targetGenre);
            audioProcessor.isUserModified.store(false, std::memory_order_relaxed);
        }
        audioProcessor.lastSeenGlobalSnapshotEpoch.store(currentHubEpoch, std::memory_order_relaxed);
    }

    lastSeenGlobalSnapshotEpoch = currentHubEpoch;
    int currentPreset = audioProcessor.getPreset();
    lastSeenLocalPreset = currentPreset;
    header.setPresetIndex(currentPreset);

    header.onLanguageChanged = [this](int lang)
    {
        AsanovSound::Localization::setLanguage(static_cast<AsanovSound::Language>(lang));
        tabBar.repaint();
        outputCard.repaint();
        if (startView != nullptr) startView->repaint();
        if (mixView != nullptr) mixView->repaint();
        if (reverbView != nullptr) reverbView->repaint();
        if (placeholderView != nullptr) placeholderView->repaint();
        repaint();
    };
    header.onBypassToggled = [this](bool bypassed)
    {
        if (auto* param = audioProcessor.getAPVTS().getParameter("master_bypass"))
            param->setValueNotifyingHost(bypassed ? 1.0f : 0.0f);
    };
    addAndMakeVisible(header);

    // 2. Module Tab Bar
    tabBar.onTabChanged = [this](int tabIndex)
    {
        switchTab(tabIndex);
    };
    addAndMakeVisible(tabBar);

    // 3. Pinned Master Output Card
    outputCard.attachToParameter(audioProcessor.getAPVTS(), "output_gain");
    addAndMakeVisible(outputCard);

    // 4. Initial Module View
    switchTab(audioProcessor.getActiveTab());

    // Command line parameter handling for CI/Automation testing and Standalone UX
    auto cmd = juce::JUCEApplicationBase::getCommandLineParameters();
    if (cmd.contains("--lang=en"))
    {
        header.setLanguage(1);
        AsanovSound::Localization::setLanguage(AsanovSound::Language::English);
        if (startView != nullptr) startView->repaint();
    }
    else if (cmd.contains("--lang=ru"))
    {
        header.setLanguage(0);
        AsanovSound::Localization::setLanguage(AsanovSound::Language::Russian);
        if (startView != nullptr) startView->repaint();
    }

    if (cmd.contains("--scan=scanning"))
    {
        AsanovSound::InterPluginOfflineScanner::getInstance().forceState(AsanovSound::OfflineScannerState::Scanning, 0);
    }
    else if (cmd.contains("--scan=calibrated") || cmd.contains("--scan=done"))
    {
        AsanovSound::InterPluginOfflineScanner::getInstance().forceState(AsanovSound::OfflineScannerState::Done, 12);
    }
    else if (cmd.contains("--scan=trigger"))
    {
        AsanovSound::InterPluginOfflineScanner::getInstance().executeInstantOfflineScan();
    }

    if (cmd.contains("--tab=reverb") || cmd.contains("--tab=2") || cmd.contains("--tab=mix") || cmd.contains("--tab=1"))
    {
        switchTab(1);
    }

    updateUndoRedoButtons();
    startTimerHz(30);

    if (juce::JUCEApplicationBase::isStandaloneApp() && cmd.contains("--snapshot-out="))
    {
        auto outPath = cmd.fromFirstOccurrenceOf("--snapshot-out=", false, false)
                          .upToFirstOccurrenceOf(" ", false, false)
                          .unquoted()
                          .trim();
        if (outPath.isNotEmpty())
        {
            juce::Timer::callAfterDelay(250, [safeThis = juce::Component::SafePointer<MasterFixAudioProcessorEditor>(this), outPath]()
            {
                if (safeThis == nullptr)
                    return;
                safeThis->resized();
                safeThis->repaint();
                auto snap = safeThis->createComponentSnapshot(safeThis->getLocalBounds());
                juce::File f(outPath);
                f.getParentDirectory().createDirectory();
                f.deleteFile();
                if (auto stream = std::unique_ptr<juce::FileOutputStream>(f.createOutputStream()))
                {
                    juce::PNGImageFormat png;
                    png.writeImageToStream(snap, *stream);
                }
                if (auto* app = juce::JUCEApplicationBase::getInstance())
                    app->quit();
            });
        }
    }
}

MasterFixAudioProcessorEditor::~MasterFixAudioProcessorEditor()
{
    stopTimer();
    outputCard.stopTimer();

    header.onModuleChanged = nullptr;
    header.onPresetChanged = nullptr;
    header.onSavePresetClicked = nullptr;
    header.onUndoClicked = nullptr;
    header.onRedoClicked = nullptr;
    header.onLanguageChanged = nullptr;
    header.onBypassToggled = nullptr;
    tabBar.onTabChanged = nullptr;

    startView.reset();
    mixView.reset();
    reverbView.reset();
    placeholderView.reset();
}

void MasterFixAudioProcessorEditor::switchTab(int tabIndex)
{
    if (tabIndex < 0 || tabIndex > 1)
        tabIndex = 0;

    audioProcessor.setActiveTab(tabIndex);
    tabBar.setActiveTab(tabIndex);

    startView.reset();
    mixView.reset();
    reverbView.reset();
    placeholderView.reset();
    isChorusHovered = false;
    isPumpHovered = false;
    isAutoBalanceHovered = false;

    if (tabIndex == 0)
    {
        startView = std::make_unique<MasterFixUI::StartModuleView>(audioProcessor, audioProcessor.getAPVTS());
        startView->onChorusHoverChanged = [this](bool hovered)
        {
            if (isChorusHovered != hovered)
            {
                isChorusHovered = hovered;
                repaint();
            }
        };
        startView->onPumpHoverChanged = [this](bool hovered)
        {
            if (isPumpHovered != hovered)
            {
                isPumpHovered = hovered;
                repaint();
            }
        };
        startView->onAutoBalanceHoverChanged = [this](bool hovered)
        {
            if (isAutoBalanceHovered != hovered)
            {
                isAutoBalanceHovered = hovered;
                repaint();
            }
        };
        addAndMakeVisible(*startView);
    }
    else if (tabIndex == 1)
    {
        mixView = std::make_unique<MasterFixUI::MixModuleView>(audioProcessor);
        addAndMakeVisible(*mixView);
    }

    resized();
}

void MasterFixAudioProcessorEditor::updateUndoRedoButtons()
{
    const bool cu = audioProcessor.canUndo();
    const int uc = audioProcessor.getUndoCount();
    const bool cr = audioProcessor.canRedo();
    const int rc = audioProcessor.getRedoCount();
    if (cu != lastCanUndo || uc != lastUndoCount || cr != lastCanRedo || rc != lastRedoCount)
    {
        lastCanUndo = cu;
        lastUndoCount = uc;
        lastCanRedo = cr;
        lastRedoCount = rc;
        header.setUndoRedoState(cu, uc, cr, rc);
    }
}

void MasterFixAudioProcessorEditor::syncUIFromProcessorHistory()
{
    if (auto* bp = audioProcessor.getAPVTS().getRawParameterValue("master_bypass"))
        header.setBypassState(bp->load(std::memory_order_relaxed) > 0.5f);
    const int pres = audioProcessor.getPreset();
    lastSeenLocalPreset = pres;
    header.setPresetIndex(pres);
    switchTab(audioProcessor.getActiveTab());
    outputCard.repaint();
    lastUndoCount = -1;
    lastRedoCount = -1;
    updateUndoRedoButtons();
}

void MasterFixAudioProcessorEditor::timerCallback()
{
    updateUndoRedoButtons();
    auto& globalHub = AsanovSound::InterPluginGlobalHub::getInstance();
    uint32_t hubEpoch = globalHub.getSnapshotEpoch();
    if (hubEpoch != lastSeenGlobalSnapshotEpoch && hubEpoch > 0)
    {
        lastSeenGlobalSnapshotEpoch = hubEpoch;
        audioProcessor.lastSeenGlobalSnapshotEpoch.store(hubEpoch, std::memory_order_relaxed);
        int targetGenre = globalHub.getActiveGenreSnapshot();
        if (targetGenre >= 0 && targetGenre <= 5)
        {
            if (audioProcessor.getPreset() != targetGenre)
            {
                audioProcessor.setPreset(targetGenre);
                audioProcessor.isUserModified.store(false, std::memory_order_relaxed);
                lastSeenLocalPreset = targetGenre;
                header.setPresetIndex(targetGenre);
                if (startView != nullptr) startView->repaint();
            }
        }
    }

    int currentProcPreset = audioProcessor.getPreset();
    if (currentProcPreset != lastSeenLocalPreset)
    {
        lastSeenLocalPreset = currentProcPreset;
        header.setPresetIndex(currentProcPreset);
        if (startView != nullptr) startView->repaint();
    }

    AsanovSound::InterPluginOfflineScanner::getInstance().checkAndPerformScanIfNeeded();
    outputCard.setLevels(audioProcessor.getOutputPeakL(), audioProcessor.getOutputPeakR());
    repaint(0, getHeight() - footerHeight, getWidth(), footerHeight);
}

void MasterFixAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff121519));

    // 24 px Footer Strip at bottom
    auto footerArea = juce::Rectangle<int>(0, getHeight() - footerHeight, getWidth(), footerHeight);
    g.setColour(juce::Colour(0xff101317));
    g.fillRect(footerArea);

    g.setColour(juce::Colour(0xff22272e));
    g.drawHorizontalLine(getHeight() - footerHeight, 0.0f, static_cast<float>(getWidth()));

    const bool isEn = AsanovSound::Localization::isEnglish();

    if (isAutoBalanceHovered)
    {
        g.setFont(MasterFixUI::getUnifiedFont(11.0f, false));
        g.setColour(juce::Colour(0xff00d2ff));
        juce::String tooltip = isEn
            ? "AUTO MASTER: 6-band Auto-EQ, 2-band Dynamic Control, M/S Width Matcher & Analog Warmth + Upward Density"
            : juce::String::fromUTF8("\xD0\x90\xD0\x92\xD0\xA2\xD0\x9E-\xD0\x9C\xD0\x90\xD0\xA1\xD0\xA2\xD0\x95\xD0\xA0: 6-\xD0\xBF\xD0\xBE\xD0\xBB\xD0\xBE\xD1\x81\xD0\xBD\xD1\x8B\xD0\xB9 \xD0\xB0\xD0\xB2\xD1\x82\xD0\xBE-EQ, 2-\xD0\xBF\xD0\xBE\xD0\xBB\xD0\xBE\xD1\x81\xD0\xBD\xD1\x8B\xD0\xB9 \xD0\xB4\xD0\xB8\xD0\xBD\xD0\xB0\xD0\xBC\xD0\xB8\xD1\x87\xD0\xB5\xD1\x81\xD0\xBA\xD0\xB8\xD0\xB9 \xD0\xBA\xD0\xBE\xD0\xBD\xD1\x82\xD1\x80\xD0\xBE\xD0\xBB\xD1\x8C, \xD0\xB0\xD0\xB2\xD1\x82\xD0\xBE-\xD1\x88\xD0\xB8\xD1\x80\xD0\xB8\xD0\xBD\xD0\xB0 M/S \xD0\xB8 \xD0\xB0\xD0\xBD\xD0\xB0\xD0\xBB\xD0\xBE\xD0\xB3\xD0\xBE\xD0\xB2\xD0\xB0\xD1\x8F \xD0\xBF\xD0\xBB\xD0\xBE\xD1\x82\xD0\xBD\xD0\xBE\xD1\x81\xD1\x82\xD1\x8C");
        g.drawFittedText(tooltip, footerArea.reduced(14, 0), juce::Justification::centredLeft, 1, 0.72f);
    }
    else if (isPumpHovered)
    {
        g.setFont(MasterFixUI::getUnifiedFont(11.0f, false));
        g.setColour(juce::Colour(0xff00d2ff));
        juce::String tooltip = isEn
            ? "MASTER PUMP: Genre-calibrated mastering chain (SSL Glue + 4x Clipper + Maximizer). Select OFF for pure peak limiting"
            : juce::String::fromUTF8("\xD0\x9D\xD0\x90\xD0\x9A\xD0\x90\xD0\xA7\xD0\x9A\xD0\x90 \xD0\x9C\xD0\x90\xD0\xA1\xD0\xA2\xD0\x95\xD0\xA0\xD0\x90: \xD0\x96\xD0\xB0\xD0\xBD\xD1\x80\xD0\xBE\xD0\xB2\xD0\xB0\xD1\x8F \xD0\xBC\xD0\xB0\xD1\x81\xD1\x82\xD0\xB5\xD1\x80-\xD1\x86\xD0\xB5\xD0\xBF\xD1\x8C (Glue-\xD0\xBA\xD0\xBE\xD0\xBC\xD0\xBF\xD1\x80\xD0\xB5\xD1\x81\xD1\x81\xD0\xBE\xD1\x80 + 4x \xD0\xBA\xD0\xBB\xD0\xB8\xD0\xBF\xD0\xBF\xD0\xB5\xD1\x80 + \xD0\xBC\xD0\xB0\xD0\xBA\xD1\x81\xD0\xB8\xD0\xBC\xD0\xB0\xD0\xB9\xD0\xB7\xD0\xB5\xD1\x80). \xD0\x92\xD1\x8B\xD0\xB1\xD0\xB5\xD1\x80\xD0\xB8\xD1\x82\xD0\xB5 \xD0\x91\xD0\x95\xD0\x97 \xD0\x9D\xD0\x90\xD0\x9A\xD0\x90\xD0\xA7\xD0\x9A\xD0\x98 \xD0\xB4\xD0\xBB\xD1\x8F \xD1\x87\xD0\xB8\xD1\x81\xD1\x82\xD0\xBE\xD0\xB3\xD0\xBE \xD0\xBB\xD0\xB8\xD0\xBC\xD0\xB8\xD1\x82\xD0\xB5\xD1\x80\xD0\xB0");
        g.drawFittedText(tooltip, footerArea.reduced(14, 0), juce::Justification::centredLeft, 1, 0.72f);
    }
    else if (isChorusHovered)
    {
        // Glowing Footer Tooltip for Auto-Chorus Lift
        g.setFont(MasterFixUI::getUnifiedFont(11.0f, false));
        g.setColour(MasterFixUI::Colors::neonCyan);
        juce::String tooltip = isEn
            ? "AUTO-CHORUS LIFT: Automatically widens stereo (+1 dB Side) and boosts Long Plate (+1.5 dB) when crashes, guitars, and vocals hit together"
            : MASTERFIX_STR("ПОДЪЁМ ПРИПЕВА: Автоматически расширяет стерео (+1 дБ) и добавляет объём (+1.5 дБ), когда одновременно вступают крэши, гитары и вокал");
        g.drawFittedText(tooltip, footerArea.reduced(14, 0), juce::Justification::centredLeft, 1);
    }
    else
    {
        auto health = AsanovSound::InterPluginGlobalHub::getInstance().getSessionHealthSummary();
        if (health.monoErrorCount > 0)
        {
            g.setFont(MasterFixUI::getUnifiedFont(11.0f, true));
            g.setColour(MasterFixUI::Colors::accentRed);
            juce::String alertTxt = isEn
                ? juce::String::formatted("⚠ WARNING: %d track(s) configured in MONO instead of STEREO. Check project bus routing.", health.monoErrorCount)
                : (MASTERFIX_STR("⚠ ВНИМАНИЕ: На ") + juce::String(health.monoErrorCount) + MASTERFIX_STR(" дорожках включено МОНО вместо СТЕРЕО. Проверьте мастер-роутинг."));
            g.drawFittedText(alertTxt, footerArea.reduced(14, 0), juce::Justification::centredLeft, 1);
        }
        else
        {
            g.setFont(MasterFixUI::getUnifiedFont(10.5f, false));
            g.setColour(juce::Colour(0xff687482));
            juce::String status = isEn
                ? "ASANOV-SOUND.RU ECOSYSTEM | 64-BIT PRECISION DSP | ZERO LATENCY"
                : MASTERFIX_STR("ЭКОСИСТЕМА ASANOV-SOUND.RU | 64-БИТНАЯ ОБРАБОТКА DSP | НУЛЕВАЯ ЗАДЕРЖКА");
            g.drawFittedText(status, footerArea.reduced(14, 0), juce::Justification::centredLeft, 1);
        }
    }
}

void MasterFixAudioProcessorEditor::resized()
{
    // Header across top (Height 54 px)
    header.setBounds(0, 0, getWidth(), headerHeight);

    // TabBar across top (Height 44 px)
    tabBar.setBounds(0, headerHeight, getWidth(), tabBarHeight);

    const int outputCardW = 130;
    const int margin = 8;

    int viewY = headerHeight + tabBarHeight;
    int viewH = getHeight() - viewY - footerHeight;

    // Pinned Output Card on the right
    int outputX = getWidth() - outputCardW - margin;
    int outputY = viewY + margin;
    int outputH = viewH - 2 * margin;
    outputCard.setBounds(outputX, outputY, outputCardW, outputH);

    // Working Module Area
    int workX = margin;
    int workY = viewY + margin;
    int workW = outputX - workX - margin;
    int workH = outputH;

    if (startView != nullptr)
        startView->setBounds(workX, workY, workW, workH);

    if (mixView != nullptr)
        mixView->setBounds(workX, workY, workW, workH);

    if (reverbView != nullptr)
        reverbView->setBounds(workX, workY, workW, workH);

    if (placeholderView != nullptr)
        placeholderView->setBounds(workX, workY, workW, workH);
}

void MasterFixAudioProcessorEditor::handlePresetChange(int targetPreset)
{
    if (targetPreset >= 0 && targetPreset <= 5)
    {
        audioProcessor.setPreset(targetPreset);
        audioProcessor.isUserModified.store(false, std::memory_order_relaxed);
        lastSeenLocalPreset = targetPreset;
        header.setPresetIndex(targetPreset);
        auto& hub = AsanovSound::InterPluginGlobalHub::getInstance();
        hub.broadcastGenreSnapshot(targetPreset, true);
        lastSeenGlobalSnapshotEpoch = hub.getSnapshotEpoch();
        audioProcessor.lastSeenGlobalSnapshotEpoch.store(lastSeenGlobalSnapshotEpoch, std::memory_order_relaxed);
        if (startView != nullptr) startView->repaint();
    }
    else if (targetPreset == 6) // CUSTOM
    {
        audioProcessor.setPreset(6);
        audioProcessor.isUserModified.store(true, std::memory_order_relaxed);
        lastSeenLocalPreset = 6;
        header.setPresetIndex(6);
        if (startView != nullptr) startView->repaint();
    }
}
