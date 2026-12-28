#include "PluginEditor.h"
#include "Common/Localization.h"

namespace DrumFixContainer
{

DrumFixContainerAudioProcessorEditor::DrumFixContainerAudioProcessorEditor(DrumFixContainerAudioProcessor& p)
    : AudioProcessorEditor(&p)
    , processor(p)
{
    setResizable(true, true);
    setResizeLimits(780, 580, 2080, 1560);
    setSize(1040, 780);

    lastSeenPresetEpoch = AsanovSound::InterPluginLearnHub::getInstance().getPresetEpoch();

    // Instantiate all 7 Unified Module Views
    if (auto* kp = dynamic_cast<KickFixer::KickFixerAudioProcessor*>(processor.getSubProcessor(0)))
        kickView = std::make_unique<DrumFixUI::KickView>(*kp);

    if (auto* sp = dynamic_cast<SnareFix::SnareFixAudioProcessor*>(processor.getSubProcessor(1)))
        snareView = std::make_unique<DrumFixUI::SnareView>(*sp);

    if (auto* tp = dynamic_cast<TomFix::TomFixAudioProcessor*>(processor.getSubProcessor(2)))
        tomsView = std::make_unique<DrumFixUI::TomsView>(*tp);

    if (auto* hp = dynamic_cast<HatFix::HatFixAudioProcessor*>(processor.getSubProcessor(3)))
        hiHatView = std::make_unique<DrumFixUI::HiHatView>(*hp);

    if (auto* op = dynamic_cast<OverFix::OverFixAudioProcessor*>(processor.getSubProcessor(4)))
        overheadsView = std::make_unique<DrumFixUI::OverheadsView>(*op);

    if (auto* rp = dynamic_cast<RoomFix::RoomFixAudioProcessor*>(processor.getSubProcessor(5)))
        roomView = std::make_unique<DrumFixUI::RoomView>(*rp);

    if (auto* bp = dynamic_cast<DrumBusFix::DrumBusFixAudioProcessor*>(processor.getSubProcessor(6)))
    {
        drumBusView = std::make_unique<DrumFixUI::DrumBusView>(*bp);
        drumBusView->onTriggerInputBalance = nullptr;
        drumBusView->onTriggerTracksBalance = nullptr;
    }

    if (kickView)     addChildComponent(*kickView);
    if (snareView)    addChildComponent(*snareView);
    if (tomsView)     addChildComponent(*tomsView);
    if (hiHatView)    addChildComponent(*hiHatView);
    if (overheadsView) addChildComponent(*overheadsView);
    if (roomView)     addChildComponent(*roomView);
    if (drumBusView)  addChildComponent(*drumBusView);

    // Wire Header
    header.onModuleChanged = [this](int slot)
    {
        processor.hasManualModuleSelection.store(true, std::memory_order_relaxed);
        processor.setConfigured(true);
        lastSeenConfigured = true;
        setSubPluginSlot(slot);
        updateWelcomeVisibility();
    };
    header.onPresetChanged = [this](int presetIndex)
    {
        processor.flushHistoryPending();
        if (presetIndex >= 0 && presetIndex <= 5)
        {
            processor.saveCustomPresetState();
            processor.applyGenreSnapshot(presetIndex);
            processor.setCurrentPresetIndex(presetIndex);
            processor.isUserModified.store(false, std::memory_order_relaxed);
            lastSeenLocalPreset = presetIndex;
            syncPresetUI(presetIndex);
            auto& globalHub = AsanovSound::InterPluginGlobalHub::getInstance();
            globalHub.broadcastGenreSnapshot(presetIndex, true);
            lastSeenGlobalSnapshotEpoch = globalHub.getSnapshotEpoch();
            processor.lastSeenGlobalSnapshotEpoch.store(lastSeenGlobalSnapshotEpoch, std::memory_order_relaxed);
        }
        else if (presetIndex == 6)
        {
            processor.restoreCustomPresetState();
            processor.isUserModified.store(true, std::memory_order_relaxed);
            processor.setCurrentPresetIndex(6);
            lastSeenLocalPreset = 6;
            syncPresetUI(6);
            AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(processor.globalHubInstanceId, true, 6);
        }
        processor.markHistoryDirty();
    };
    header.onSavePresetClicked = [this]()
    {
        processor.flushHistoryPending();
        processor.saveCustomPresetState();
        processor.saveCustomPreset();
        processor.setCurrentPresetIndex(6);
        processor.isUserModified.store(true, std::memory_order_relaxed);
        syncPresetUI(6);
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
        if (auto* bpParam = processor.getAPVTS().getParameter("master_bypass"))
            bpParam->setValueNotifyingHost(bypassed ? 1.0f : 0.0f);
    };
    header.onLanguageChanged = [this](int lang)
    {
        updateLanguage(lang);
    };
    header.onScaleChanged = [this](float scale)
    {
        setScaleFactor(scale);
        setSize((int)std::round(1040.0f * scale), (int)std::round(780.0f * scale));
    };
    header.onLearnClicked = [this]()
    {
        processor.setCalibratedTrimDb(0.0f);
    };
    addAndMakeVisible(header);

    // Wire Tab Bar
    tabBar.onTabChanged = [this](int tabIndex)
    {
        processor.setActiveTab(currentSlotIndex, tabIndex);
        if (currentSlotIndex == 0 && kickView) kickView->setTab(tabIndex);
        else if (currentSlotIndex == 1 && snareView) snareView->setTab(tabIndex);
        else if (currentSlotIndex == 2 && tomsView) tomsView->setTab(tabIndex);
        else if (currentSlotIndex == 3 && hiHatView) hiHatView->setTab(tabIndex);
        else if (currentSlotIndex == 4 && overheadsView) overheadsView->setTab(tabIndex);
        else if (currentSlotIndex == 5 && roomView) roomView->setTab(tabIndex);
        else if (currentSlotIndex == 6 && drumBusView) drumBusView->setTab(tabIndex);
    };

    tabBar.onTomChanged = [this](int tomIndex)
    {
        if (tomsView)
            tomsView->setTomIndex(tomIndex);
    };
    addAndMakeVisible(tabBar);

    // Wire First Boot Screen
    firstBoot.onInstrumentSelected = [this](int slot)
    {
        processor.hasManualModuleSelection.store(true, std::memory_order_relaxed);
        processor.setConfigured(true);
        lastSeenConfigured = true;
        setSubPluginSlot(slot);

        auto& learnHub = AsanovSound::InterPluginLearnHub::getInstance();
        int currentPreset = learnHub.getPresetIndex();
        juce::String currentName = learnHub.getActivePresetName();

        if (currentPreset >= 100 && currentName.isNotEmpty())
        {
            processor.loadNamedPreset(currentName);
            header.setPresetIndex(5);
        }
        else if (currentPreset > 0 && currentPreset <= 5)
        {
            processor.applyKitPreset(currentPreset);
            syncPresetUI(currentPreset);
        }
        else
        {
            processor.applyKitPreset(0);
            syncPresetUI(0);
        }

        updateWelcomeVisibility();
    };
    addChildComponent(firstBoot);

    lastSeenConfigured = processor.isConfigured();
    setSubPluginSlot(processor.getActiveSlot());
    updateWelcomeVisibility();

    // Initial Global Hub Genre Snapshot sync
    {
        auto& globalHub = AsanovSound::InterPluginGlobalHub::getInstance();
        uint32_t currentHubEpoch = globalHub.getSnapshotEpoch();

        if (currentHubEpoch > 0)
        {
            int targetGenre = globalHub.getActiveGenreSnapshot();
            if (targetGenre == 6)
            {
                processor.setCurrentPresetIndex(6);
                processor.isUserModified.store(true, std::memory_order_relaxed);
            }
            else if (targetGenre >= 0 && targetGenre <= 5)
            {
                processor.applyGenreSnapshot(targetGenre);
            }
            processor.lastSeenGlobalSnapshotEpoch.store(currentHubEpoch, std::memory_order_relaxed);
        }

        lastSeenGlobalSnapshotEpoch = currentHubEpoch;
        int currentPreset = processor.getCurrentPresetIndex();
        lastSeenLocalPreset = currentPreset;
        syncPresetUI(currentPreset);
    }

    // Check initial language / CLI parameters in standalone mode
    auto cmd = juce::JUCEApplicationBase::getCommandLineParameters();
    if (cmd.contains("--lang=en") || AsanovSound::Localization::isEnglish())
    {
        updateLanguage(1);
    }
    else
    {
        updateLanguage(0);
    }

    if (cmd.contains("--scale=125"))
    {
        header.onScaleChanged(1.25f);
    }

    if (cmd.contains("--boot"))
    {
        processor.setConfigured(false);
        updateWelcomeVisibility();
    }

    if (cmd.contains("--slot=drumbus") || cmd.contains("--slot=6"))
    {
        processor.setConfigured(true);
        lastSeenConfigured = true;
        setSubPluginSlot(6);
    }
    else if (cmd.contains("--slot=overheads") || cmd.contains("--slot=4"))
    {
        processor.setConfigured(true);
        lastSeenConfigured = true;
        setSubPluginSlot(4);
    }
    else if (cmd.contains("--slot=toms") || cmd.contains("--slot=2"))
    {
        processor.setConfigured(true);
        lastSeenConfigured = true;
        setSubPluginSlot(2);
    }
    else if (cmd.contains("--slot=snare") || cmd.contains("--slot=1"))
    {
        processor.setConfigured(true);
        lastSeenConfigured = true;
        setSubPluginSlot(1);
    }
    else if (cmd.contains("--slot=hihat") || cmd.contains("--slot=3"))
    {
        processor.setConfigured(true);
        lastSeenConfigured = true;
        setSubPluginSlot(3);
    }
    else if (cmd.contains("--slot=kick") || cmd.contains("--slot=0"))
    {
        processor.setConfigured(true);
        lastSeenConfigured = true;
        setSubPluginSlot(0);
    }
    else if (cmd.contains("--slot=room") || cmd.contains("--slot=5"))
    {
        processor.setConfigured(true);
        lastSeenConfigured = true;
        setSubPluginSlot(5);
    }

    for (int t = 0; t <= 5; ++t)
    {
        if (cmd.contains("--tab=" + juce::String(t)))
        {
            tabBar.setActiveTab(t);
            if (currentSlotIndex == 0 && kickView) kickView->setTab(t);
            else if (currentSlotIndex == 1 && snareView) snareView->setTab(t);
            else if (currentSlotIndex == 2 && tomsView) tomsView->setTab(t);
            else if (currentSlotIndex == 3 && hiHatView) hiHatView->setTab(t);
            else if (currentSlotIndex == 4 && overheadsView) overheadsView->setTab(t);
            else if (currentSlotIndex == 5 && roomView) roomView->setTab(t);
            else if (currentSlotIndex == 6 && drumBusView) drumBusView->setTab(t);
            break;
        }
    }

    if (cmd.contains("--tab=gate"))
    {
        if (currentSlotIndex == 4 && overheadsView) { tabBar.setActiveTab(1); overheadsView->setTab(1); }
        else if (currentSlotIndex == 2 && tomsView) { tabBar.setActiveTab(1); tomsView->setTab(1); }
        else if (currentSlotIndex == 0 && kickView) { tabBar.setActiveTab(0); kickView->setTab(0); }
        else if (currentSlotIndex == 1 && snareView) { tabBar.setActiveTab(0); snareView->setTab(0); }
    }
    else if (cmd.contains("--tab=start"))
    {
        if (currentSlotIndex == 4 && overheadsView) { tabBar.setActiveTab(0); overheadsView->setTab(0); }
        else if (currentSlotIndex == 2 && tomsView) { tabBar.setActiveTab(0); tomsView->setTab(0); }
        else if (currentSlotIndex == 5 && roomView) { tabBar.setActiveTab(0); roomView->setTab(0); }
    }
    else if (cmd.contains("--tab=eq"))
    {
        if (currentSlotIndex == 3 && hiHatView) { tabBar.setActiveTab(0); hiHatView->setTab(0); }
        else if (currentSlotIndex == 4 && overheadsView) { tabBar.setActiveTab(2); overheadsView->setTab(2); }
        else if (currentSlotIndex == 2 && tomsView) { tabBar.setActiveTab(2); tomsView->setTab(2); }
        else if (currentSlotIndex == 0 && kickView) { tabBar.setActiveTab(1); kickView->setTab(1); }
        else if (currentSlotIndex == 1 && snareView) { tabBar.setActiveTab(1); snareView->setTab(1); }
        else if (currentSlotIndex == 5 && roomView) { tabBar.setActiveTab(1); roomView->setTab(1); }
    }
    else if (cmd.contains("--tab=limit"))
    {
        if (currentSlotIndex == 0 && kickView) { tabBar.setActiveTab(4); kickView->setTab(4); }
        else if (currentSlotIndex == 1 && snareView) { tabBar.setActiveTab(4); snareView->setTab(4); }
        else if (currentSlotIndex == 2 && tomsView) { tabBar.setActiveTab(5); tomsView->setTab(5); }
        else if (currentSlotIndex == 3 && hiHatView) { tabBar.setActiveTab(2); hiHatView->setTab(2); }
        else if (currentSlotIndex == 4 && overheadsView) { tabBar.setActiveTab(4); overheadsView->setTab(4); }
    }

    if (currentSlotIndex == 2 && tomsView)
    {
        if (cmd.contains("--tom=0")) tomsView->setTomIndex(0);
        else if (cmd.contains("--tom=1")) tomsView->setTomIndex(1);
        else if (cmd.contains("--tom=2")) tomsView->setTomIndex(2);
        else if (cmd.contains("--tom=3")) tomsView->setTomIndex(3);
        else if (cmd.contains("--tom=4")) tomsView->setTomIndex(4);
    }
    else if (currentSlotIndex == 4 && overheadsView)
    {
        if (cmd.contains("--cymbal=0")) overheadsView->setCymbalIndex(0);
        else if (cmd.contains("--cymbal=1")) overheadsView->setCymbalIndex(1);
        else if (cmd.contains("--cymbal=2")) overheadsView->setCymbalIndex(2);
        else if (cmd.contains("--cymbal=3")) overheadsView->setCymbalIndex(3);
        else if (cmd.contains("--cymbal=4")) overheadsView->setCymbalIndex(4);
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
            juce::Timer::callAfterDelay(250, [safeThis = juce::Component::SafePointer<DrumFixContainerAudioProcessorEditor>(this), outPath]()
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

DrumFixContainerAudioProcessorEditor::~DrumFixContainerAudioProcessorEditor()
{
    stopTimer();

    firstBoot.onInstrumentSelected = nullptr;
    header.onModuleChanged = nullptr;
    header.onPresetChanged = nullptr;
    header.onSavePresetClicked = nullptr;
    header.onUndoClicked = nullptr;
    header.onRedoClicked = nullptr;
    header.onLanguageChanged = nullptr;
    header.onBypassToggled = nullptr;
    tabBar.onTabChanged = nullptr;

    kickView.reset();
    snareView.reset();
    tomsView.reset();
    hiHatView.reset();
    overheadsView.reset();
    roomView.reset();
    drumBusView.reset();
}

void DrumFixContainerAudioProcessorEditor::updateWelcomeVisibility()
{
    bool showWelcome = !processor.isConfigured();
    firstBoot.setVisible(showWelcome);
    tabBar.setVisible(!showWelcome);

    header.setLearnButtonVisible(false);

    if (kickView)     kickView->setVisible(!showWelcome && currentSlotIndex == 0);
    if (snareView)    snareView->setVisible(!showWelcome && currentSlotIndex == 1);
    if (tomsView)     tomsView->setVisible(!showWelcome && currentSlotIndex == 2);
    if (hiHatView)    hiHatView->setVisible(!showWelcome && currentSlotIndex == 3);
    if (overheadsView) overheadsView->setVisible(!showWelcome && currentSlotIndex == 4);
    if (roomView)     roomView->setVisible(!showWelcome && currentSlotIndex == 5);
    if (drumBusView)  drumBusView->setVisible(!showWelcome && currentSlotIndex == 6);

    resized();
    repaint();
}

void DrumFixContainerAudioProcessorEditor::setSubPluginSlot(int slotIndex)
{
    currentSlotIndex = juce::jlimit(0, 6, slotIndex);
    processor.setActiveSlot(currentSlotIndex, true);
    header.setModuleIndex(currentSlotIndex);

    updateModuleTabs(currentSlotIndex);
    refreshPresetList();
    updateWelcomeVisibility();
}

void DrumFixContainerAudioProcessorEditor::updateModuleTabs(int slotIndex)
{
    tabBar.setShowTomSelector(false);
    int savedTab = processor.getActiveTab(slotIndex);

    switch (slotIndex)
    {
        case 0: // Kick
            tabBar.setInstrument(0, "KICK");
            tabBar.setTabs({ "GATE", "EQ", "SAT", "COMP", "LIMIT" }, savedTab);
            if (kickView) kickView->setTab(savedTab);
            break;
        case 1: // Snare
            tabBar.setInstrument(1, "SNARE");
            tabBar.setTabs({ "GATE", "EQ", "SAT", "COMP", "LIMIT" }, savedTab);
            if (snareView) snareView->setTab(savedTab);
            break;
        case 2: // Toms
            tabBar.setInstrument(2, "TOMS");
            tabBar.setTabs({ "START", "GATE", "EQ", "SAT", "COMP", "LIMIT" }, savedTab);
            if (tomsView) tomsView->setTab(savedTab);
            break;
        case 3: // Hi-Hat
            tabBar.setInstrument(3, "HI-HAT");
            tabBar.setTabs({ "EQ", "COMP", "LIMIT" }, savedTab);
            if (hiHatView) hiHatView->setTab(savedTab);
            break;
        case 4: // Overheads
            tabBar.setInstrument(4, "OVERHEADS");
            tabBar.setTabs({ "START", "GATE", "EQ", "COMP", "LIMIT" }, savedTab);
            if (overheadsView) overheadsView->setTab(savedTab);
            break;
        case 5: // Room
            tabBar.setInstrument(5, "ROOM");
            tabBar.setTabs({ "START", "EQ", "COMP" }, savedTab);
            if (roomView) roomView->setTab(savedTab);
            break;
        case 6: // Drum Bus (No tabs, direct Start / Balance View)
            tabBar.setInstrument(6, "DRUM BUS");
            tabBar.setTabs({}, 0);
            if (drumBusView) drumBusView->setTab(0);
            break;
    }
}

void DrumFixContainerAudioProcessorEditor::updateLanguage(int lang)
{
    AsanovSound::Localization::setLanguage(lang == 0 ? AsanovSound::Language::Russian : AsanovSound::Language::English);
    header.setLanguage(lang);
    tabBar.setLanguage(lang);
    if (kickView) kickView->setLanguage(lang);
    if (snareView) snareView->setLanguage(lang);
    if (tomsView) tomsView->setLanguage(lang);
    if (hiHatView) hiHatView->setLanguage(lang);
    if (overheadsView) overheadsView->setLanguage(lang);
    if (roomView) roomView->setLanguage(lang);
    if (drumBusView) drumBusView->setLanguage(lang);
    refreshPresetList();
    repaint();
}

void DrumFixContainerAudioProcessorEditor::refreshPresetList()
{
    bool isRu = AsanovSound::Localization::isRussian();
    juce::StringArray presets = {
        "Studio Tight",
        "Modern Rock",
        "Punchy Metal",
        "Pop-Punk",
        "Vintage Warm",
        "Acoustic Ballad",
        isRu ? DRUMFIX_STR("ПОЛЬЗОВАТЕЛЬСКИЙ") : "Custom"
    };
    int activePres = processor.getCurrentPresetIndex();
    header.setPresetList(presets, activePres);
}

void DrumFixContainerAudioProcessorEditor::syncPresetUI(int presetIndex)
{
    lastSeenLocalPreset = presetIndex;
    lastSeenPresetEpoch = AsanovSound::InterPluginLearnHub::getInstance().getPresetEpoch();
    header.setPresetIndex(presetIndex);
    if (currentSlotIndex == 0 && kickView) kickView->updateMetering();
    else if (currentSlotIndex == 1 && snareView) snareView->updateMetering();
    else if (currentSlotIndex == 2 && tomsView) tomsView->updateMetering();
    else if (currentSlotIndex == 3 && hiHatView) hiHatView->updateMetering();
    else if (currentSlotIndex == 4 && overheadsView) overheadsView->updateMetering();
    else if (currentSlotIndex == 5 && roomView) roomView->updateMetering();
    else if (currentSlotIndex == 6 && drumBusView) drumBusView->updateMetering();
    repaint();
}

void DrumFixContainerAudioProcessorEditor::updateUndoRedoButtons()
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

void DrumFixContainerAudioProcessorEditor::syncUIFromProcessorHistory()
{
    lastSeenConfigured = processor.isConfigured();
    currentSlotIndex = juce::jlimit(0, 6, processor.getActiveSlot());
    header.setModuleIndex(currentSlotIndex);
    if (auto* bp = processor.getAPVTS().getRawParameterValue("master_bypass"))
        header.setBypassState(bp->load(std::memory_order_relaxed) > 0.5f);
    updateModuleTabs(currentSlotIndex);
    refreshPresetList();
    updateWelcomeVisibility();
    syncPresetUI(processor.getCurrentPresetIndex());
    lastUndoCount = -1;
    lastRedoCount = -1;
    updateUndoRedoButtons();
}

void DrumFixContainerAudioProcessorEditor::timerCallback()
{
    AsanovSound::InterPluginOfflineScanner::getInstance().checkAndPerformScanIfNeeded();
    updateUndoRedoButtons();

    bool configured = processor.isConfigured();
    int activeSlot = processor.getActiveSlot();
    if (configured != lastSeenConfigured || (configured && activeSlot != currentSlotIndex))
    {
        lastSeenConfigured = configured;
        currentSlotIndex = activeSlot;
        header.setModuleIndex(currentSlotIndex);
        updateModuleTabs(currentSlotIndex);
        refreshPresetList();
        updateWelcomeVisibility();
    }

    // 0. Project-wide Global Hub Genre Snapshot Sync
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
                syncPresetUI(targetGenre);
            }
        }
    }

    // 0b. Local Preset Sync (e.g. user modified a parameter -> update to Custom)
    int currentProcPreset = processor.getCurrentPresetIndex();
    if (currentProcPreset != lastSeenLocalPreset)
    {
        lastSeenLocalPreset = currentProcPreset;
        header.setPresetIndex(currentProcPreset);
    }

    if (processor.isConfigured())
    {

        if (currentSlotIndex == 0 && kickView) kickView->updateMetering();
        else if (currentSlotIndex == 1 && snareView) snareView->updateMetering();
        else if (currentSlotIndex == 2 && tomsView) tomsView->updateMetering();
        else if (currentSlotIndex == 3 && hiHatView) hiHatView->updateMetering();
        else if (currentSlotIndex == 4 && overheadsView) overheadsView->updateMetering();
        else if (currentSlotIndex == 5 && roomView) roomView->updateMetering();
        else if (currentSlotIndex == 6 && drumBusView) drumBusView->updateMetering();

        // Push health status to global hub
        globalHub.updateHealthStatus(processor.globalHubInstanceId,
                                     processor.hasMonoRoutingError.load(std::memory_order_relaxed),
                                     processor.hasInputOverload.load(std::memory_order_relaxed),
                                     currentSlotIndex,
                                     false,
                                     processor.isTrackCalibrated.load(std::memory_order_relaxed));
    }
}

void DrumFixContainerAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff121519));

    // Footer Strip (24 px) when configured
    if (processor.isConfigured())
    {
        using namespace DrumFixUI;
        const int footerHeight = 24;
        auto footerRect = juce::Rectangle<int>(0, getHeight() - footerHeight, getWidth(), footerHeight);
        const bool isEn = AsanovSound::Localization::isEnglish();
        const bool monoErr = processor.hasMonoRoutingError.load(std::memory_order_relaxed);
        const bool inClip = processor.hasInputOverload.load(std::memory_order_relaxed);

        if (monoErr)
        {
            // Priority 1: Critical tracking error (Big Red)
            g.setColour(juce::Colour(0xff3d1418));
            g.fillRect(footerRect);
            g.setColour(juce::Colour(0xffff3b30));
            g.drawRect(footerRect, 1);

            g.setFont(getUnifiedFont(11.0f, true));
            g.setColour(juce::Colour(0xffff453a));
            juce::String errTxt = isEn ? "⚠ SWITCH TRACK OUTPUT FROM MONO TO STEREO (○○ / INTERLEAVE)"
                                       : DRUMFIX_STR("⚠ ПЕРЕВЕДИТЕ ВЫВОД МОНО-ДОРОЖКИ В СТЕРЕО (КНОПКА ○○ / INTERLEAVE)");
            g.drawFittedText(errTxt, footerRect, juce::Justification::centred, 1);
        }
        else if (inClip)
        {
            // Priority 2: Input overload (Orange-Red)
            g.setColour(juce::Colour(0xff2a1608));
            g.fillRect(footerRect);
            g.setColour(juce::Colour(0xffff9800));
            g.drawRect(footerRect, 1);

            g.setFont(getUnifiedFont(10.5f, true));
            g.setColour(juce::Colour(0xffffb74d));
            juce::String clipTxt = isEn ? "⚠ INPUT OVERLOAD! Lower clip gain or run GLOBAL LEARN"
                                        : DRUMFIX_STR("⚠ ПЕРЕГРУЗКА ВХОДА! Уменьшите гейн клипа или запустите GLOBAL LEARN");
            g.drawFittedText(clipTxt, footerRect, juce::Justification::centred, 1);
        }
        else
        {
            // Priority 3: Normal mode / Auto-routing notification
            g.setColour(juce::Colour(0xff0e1115));
            g.fillRect(footerRect);
            g.setColour(juce::Colour(0xff222a36));
            g.drawHorizontalLine(footerRect.getY(), 0.0f, (float)getWidth());

            juce::String phaseStatus = processor.getPhaseStatusText(isEn);
            const int rightReserve = phaseStatus.isNotEmpty() ? 240 : 16;

            int64_t nowMs = juce::Time::currentTimeMillis();
            if (nowMs - processor.autoRoutedTimestampMs.load(std::memory_order_relaxed) < 4000
                && processor.lastAutoRoutedTrackName.isNotEmpty())
            {
                g.setColour(Colors::neonCyan);
                g.fillEllipse((float)footerRect.getX() + 16.0f, (float)footerRect.getY() + 8.0f, 8.0f, 8.0f);

                g.setFont(getUnifiedFont(11.0f, true));
                g.setColour(Colors::neonCyan);
                juce::String statusText = isEn
                    ? ("AUTO-ROUTED FROM TRACK \xc2\xab" + processor.lastAutoRoutedTrackName + "\xc2\xbb \xe2\x9e\x94 " + processor.autoRoutedModuleNameEng)
                    : (juce::String::fromUTF8("АВТО-ВЫБОР ПО ДОРОЖКЕ «") + processor.lastAutoRoutedTrackName + juce::String::fromUTF8("» ➔ ") + processor.autoRoutedModuleNameRus);
                g.drawFittedText(statusText, footerRect.withTrimmedLeft(32).withTrimmedRight(rightReserve), juce::Justification::centredLeft, 1);
            }
            else
            {
                g.setColour(Colors::neonCyan);
                g.fillEllipse((float)footerRect.getX() + 16.0f, (float)footerRect.getY() + 8.0f, 8.0f, 8.0f);

                g.setFont(getUnifiedFont(11.0f, true));
                g.setColour(Colors::textMuted);
                juce::String statusText = isEn ? "DRUMFIX ENGINE: ACTIVE // ZERO-LATENCY DSP READY"
                                               : DRUMFIX_STR("DRUMFIX: АКТИВЕН // АЛГОРИТМЫ ОБРАБОТКИ ГОТОВЫ К РАБОТЕ");
                g.drawFittedText(statusText, footerRect.withTrimmedLeft(32).withTrimmedRight(rightReserve), juce::Justification::centredLeft, 1);
            }

            if (phaseStatus.isNotEmpty())
            {
                g.setFont(getUnifiedFont(11.0f, true));
                g.setColour(Colors::neonCyan);
                g.drawFittedText(phaseStatus, footerRect.withTrimmedRight(16), juce::Justification::centredRight, 1);
            }
        }
    }
}

void DrumFixContainerAudioProcessorEditor::resized()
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

        if (kickView)     kickView->setBounds(0, viewY, getWidth(), viewH);
        if (snareView)    snareView->setBounds(0, viewY, getWidth(), viewH);
        if (tomsView)     tomsView->setBounds(0, viewY, getWidth(), viewH);
        if (hiHatView)    hiHatView->setBounds(0, viewY, getWidth(), viewH);
        if (overheadsView) overheadsView->setBounds(0, viewY, getWidth(), viewH);
        if (roomView)     roomView->setBounds(0, viewY, getWidth(), viewH);
        if (drumBusView)  drumBusView->setBounds(0, viewY, getWidth(), viewH);
    }
}

bool DrumFixContainerAudioProcessorEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& f : files)
    {
        if (f.endsWithIgnoreCase(".wav") || f.endsWithIgnoreCase(".aif") ||
            f.endsWithIgnoreCase(".aiff") || f.endsWithIgnoreCase(".flac"))
        {
            return true;
        }
    }
    return false;
}

void DrumFixContainerAudioProcessorEditor::filesDropped(const juce::StringArray& files, int /*x*/, int /*y*/)
{
    if (!processor.isConfigured())
    {
        for (const auto& f : files)
        {
            juce::File candidate(f);
            auto route = AsanovSound::TrackNameAutoRouter::detectDrumSlot(candidate.getFileNameWithoutExtension());
            if (route.matched)
            {
                processor.hasManualModuleSelection.store(true, std::memory_order_relaxed);
                processor.setConfigured(true);
                lastSeenConfigured = true;
                setSubPluginSlot(route.targetSlot);
                if (route.targetSlot == 4 && route.targetCymbal >= 0)
                {
                    if (auto* op = dynamic_cast<OverFix::OverFixAudioProcessor*>(processor.getSubProcessor(4)))
                    {
                        if (auto* param = op->getAPVTS().getParameter("cymbals_mode_index"))
                            param->setValueNotifyingHost(param->convertTo0to1((float)route.targetCymbal));
                    }
                }
                updateWelcomeVisibility();
                return;
            }
        }
    }

    juce::File targetFile;
    for (const auto& f : files)
    {
        if (f.endsWithIgnoreCase(".wav") || f.endsWithIgnoreCase(".aif") ||
            f.endsWithIgnoreCase(".aiff") || f.endsWithIgnoreCase(".flac"))
        {
            juce::File candidate(f);
            if (candidate.existsAsFile())
            {
                targetFile = candidate;
                break;
            }
        }
    }

    if (!targetFile.existsAsFile())
        return;

    if (currentSlotIndex == 0 && kickView)
    {
        processor.setActiveTab(0, 4);
        tabBar.setActiveTab(4);
        kickView->setTab(4);
        kickView->loadAudioFile(targetFile);
    }
    else if (currentSlotIndex == 1 && snareView)
    {
        processor.setActiveTab(1, 4);
        tabBar.setActiveTab(4);
        snareView->setTab(4);
        snareView->loadAudioFile(targetFile);
    }
    else if (currentSlotIndex == 2 && tomsView)
    {
        processor.setActiveTab(2, 5);
        tabBar.setActiveTab(5);
        tomsView->setTab(5);
        tomsView->loadAudioFile(targetFile);
    }
    else if (currentSlotIndex == 3 && hiHatView)
    {
        processor.setActiveTab(3, 2);
        tabBar.setActiveTab(2);
        hiHatView->setTab(2);
        hiHatView->loadAudioFile(targetFile);
    }
    else if (currentSlotIndex == 4 && overheadsView)
    {
        processor.setActiveTab(4, 4);
        tabBar.setActiveTab(4);
        overheadsView->setTab(4);
        overheadsView->loadAudioFile(targetFile);
    }
}

} // namespace DrumFixContainer
