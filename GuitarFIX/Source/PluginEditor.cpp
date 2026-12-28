#include "PluginEditor.h"
#include "Common/Localization.h"
#include "Common/KitPresetManager.h"
#include "Common/InterPluginLearnHub.h"

GuitarFixAudioProcessorEditor::GuitarFixAudioProcessorEditor(GuitarFixAudioProcessor& p)
    : AudioProcessorEditor(&p)
    , processorRef(p)
{
    setResizable(true, true);
    setResizeLimits(960, 600, 1600, 1050);
    setSize(1100, 700);

    // 1. Header Component
    addAndMakeVisible(header);
    header.onModuleChanged = [this](int slotIndex)
    {
        processorRef.hasManualModuleSelection.store(true, std::memory_order_relaxed);
        processorRef.setWelcomeDismissed(true);
        processorRef.setWizardCompleted(true);
        lastSeenWelcomeDismissed = true;
        setGuitarSlot(slotIndex);
        updateWelcomeVisibility();
    };
    header.onWizardClicked = [this]()
    {
        wizard.startWizard(currentSlotIndex);
        wizard.setVisible(true);
        wizard.toFront(true);
        tabBar.setVisible(false);
        if (bassView)            bassView->setVisible(false);
        if (acousticView)        acousticView->setVisible(false);
        if (rhythmView)          rhythmView->setVisible(false);
        if (cleanCrunchView)     cleanCrunchView->setVisible(false);
        if (leadCleanCrunchView) leadCleanCrunchView->setVisible(false);
        if (leadDistView)        leadDistView->setVisible(false);
        if (placeholderView)     placeholderView->setVisible(false);
        resized();
    };
    header.onPresetChanged = [this](int presetIndex)
    {
        processorRef.flushHistoryPending();
        if (presetIndex >= 0 && presetIndex <= 5)
        {
            processorRef.saveCustomPresetState();
            processorRef.applyGenreSnapshot(presetIndex);
            processorRef.setCurrentPresetIndex(presetIndex);
            processorRef.isUserModified.store(false, std::memory_order_relaxed);
            lastSeenLocalPreset = presetIndex;
            syncPresetUI(presetIndex);
            auto& globalHub = AsanovSound::InterPluginGlobalHub::getInstance();
            globalHub.broadcastGenreSnapshot(presetIndex, true);
            lastSeenGlobalSnapshotEpoch = globalHub.getSnapshotEpoch();
            processorRef.lastSeenGlobalSnapshotEpoch.store(lastSeenGlobalSnapshotEpoch, std::memory_order_relaxed);
        }
        else if (presetIndex == 6)
        {
            if (processorRef.hasSavedCustomPresetState())
            {
                processorRef.restoreCustomPresetState();
            }
            else
            {
                processorRef.saveCustomPresetState();
                processorRef.isUserModified.store(true, std::memory_order_relaxed);
                processorRef.setCurrentPresetIndex(6);
            }
            lastSeenLocalPreset = 6;
            syncPresetUI(6);
            AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(processorRef.globalHubInstanceId, true, 6);
        }
        processorRef.markHistoryDirty();
    };
    header.onSavePresetClicked = [this]()
    {
        processorRef.flushHistoryPending();
        processorRef.saveCustomPresetState();
        processorRef.isUserModified.store(true, std::memory_order_relaxed);
        processorRef.currentPresetIndex.store(6, std::memory_order_relaxed);
        syncPresetUI(6);
        AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(processorRef.globalHubInstanceId, true, 6);
        processorRef.markHistoryDirty();
    };
    header.onUndoClicked = [this]()
    {
        if (processorRef.performUndo())
            syncUIFromProcessorHistory();
    };
    header.onRedoClicked = [this]()
    {
        if (processorRef.performRedo())
            syncUIFromProcessorHistory();
    };
    header.onLanguageChanged = [this](int langIndex)
    {
        updateLanguage(langIndex);
        AsanovSound::InterPluginLearnHub::getInstance().setLanguage(langIndex);
    };
    header.onBypassToggled = [this](bool bypassed)
    {
        if (auto* param = processorRef.getAPVTS().getParameter("master_bypass"))
            param->setValueNotifyingHost(bypassed ? 1.0f : 0.0f);
    };

    // 2. Module TabBar
    addAndMakeVisible(tabBar);
    tabBar.onTabChanged = [this](int tabIndex)
    {
        if (bassView && currentSlotIndex == 0)
            bassView->setTab(tabIndex);
        else if (acousticView && currentSlotIndex == 1)
            acousticView->setTab(tabIndex);
        else if (rhythmView && currentSlotIndex == 2)
            rhythmView->setTab(tabIndex);
        else if (cleanCrunchView && currentSlotIndex == 3)
            cleanCrunchView->setTab(tabIndex);
        else if (leadCleanCrunchView && currentSlotIndex == 4)
            leadCleanCrunchView->setTab(tabIndex);
        else if (leadDistView && currentSlotIndex == 5)
            leadDistView->setTab(tabIndex);
    };

    // 3. Views
    bassView = std::make_unique<GuitarFixUI::BassView>(processorRef);
    bassView->onStyleSelected = [this](int /*styleIdx*/)
    {
        syncPresetUI(5); // CUSTOM
    };
    addChildComponent(*bassView);

    acousticView = std::make_unique<GuitarFixUI::AcousticView>(processorRef);
    addChildComponent(*acousticView);

    rhythmView = std::make_unique<GuitarFixUI::RhythmView>(processorRef);
    rhythmView->onFooterHint = [this](const juce::String& hint)
    {
        if (footerHoverHint != hint)
        {
            footerHoverHint = hint;
            repaint();
        }
    };
    addChildComponent(*rhythmView);

    cleanCrunchView = std::make_unique<GuitarFixUI::CleanCrunchView>(processorRef);
    addChildComponent(*cleanCrunchView);

    leadCleanCrunchView = std::make_unique<GuitarFixUI::LeadCleanCrunchView>(processorRef);
    addChildComponent(*leadCleanCrunchView);

    leadDistView = std::make_unique<GuitarFixUI::LeadDistView>(processorRef);
    addChildComponent(*leadDistView);

    placeholderView = std::make_unique<GuitarFixUI::PlaceholderView>(processorRef);
    addChildComponent(*placeholderView);

    // 4. Setup Wizard (Replaces legacy first boot)
    wizard.onWizardFinished = [this](int slotIndex, int sourceMode, int trackMode, int presetIndex, bool openSidechain)
    {
        processorRef.hasManualModuleSelection.store(true, std::memory_order_relaxed);
        processorRef.setWelcomeDismissed(true);
        processorRef.setWizardCompleted(true);
        lastSeenWelcomeDismissed = true;
        (void)openSidechain;

        wizard.setVisible(false);
        firstBoot.setVisible(false);

        setGuitarSlot(slotIndex);

        auto mode = static_cast<GuitarFixAudioProcessor::GuitarMode>(slotIndex);
        if (slotIndex >= 2 && slotIndex <= 5)
            processorRef.setSourceMode(mode, sourceMode);
        else if (slotIndex == 1)
            processorRef.setAmpSimOn(mode, sourceMode != 2);

        if (slotIndex == 1) // Acoustic
        {
            if (auto* p = processorRef.getAPVTS().getParameter("ac_gtr_track_mode"))
                p->setValueNotifyingHost(p->convertTo0to1((float)trackMode));
        }
        else if (slotIndex == 2) // Rhythm
        {
            if (auto* p = processorRef.getAPVTS().getParameter("rhythm_track_mode"))
                p->setValueNotifyingHost(p->convertTo0to1((float)trackMode));
        }
        else if (slotIndex == 3) // Clean
        {
            if (auto* p = processorRef.getAPVTS().getParameter("clean_mode_index"))
                p->setValueNotifyingHost(p->convertTo0to1((float)trackMode));
        }
        else if (slotIndex == 4) // Lead Clean
        {
            if (auto* p = processorRef.getAPVTS().getParameter("lead_clean_vocal_mode"))
                p->setValueNotifyingHost(p->convertTo0to1((float)trackMode));
        }
        else if (slotIndex == 5) // Lead Dist
        {
            if (auto* p = processorRef.getAPVTS().getParameter("lead_dist_vocal_mode"))
                p->setValueNotifyingHost(p->convertTo0to1((float)trackMode));
        }

        if (sourceMode != 2)
        {
            if (slotIndex == 1)
            {
                if (auto* p = processorRef.getAPVTS().getParameter("ac_gtr_preset_idx"))
                    p->setValueNotifyingHost(p->convertTo0to1((float)presetIndex));
            }
            else if (slotIndex == 2)
            {
                if (auto* p = processorRef.getAPVTS().getParameter("rhy_dist_preset"))
                    p->setValueNotifyingHost(p->convertTo0to1((float)presetIndex));
            }
            else if (slotIndex == 3)
            {
                if (auto* p = processorRef.getAPVTS().getParameter("clean_preset_index"))
                    p->setValueNotifyingHost(p->convertTo0to1((float)presetIndex));
            }
            else if (slotIndex == 4)
            {
                if (auto* p = processorRef.getAPVTS().getParameter("lead_clean_preset_idx"))
                    p->setValueNotifyingHost(p->convertTo0to1((float)presetIndex));
            }
            else if (slotIndex == 5)
            {
                if (auto* p = processorRef.getAPVTS().getParameter("lead_dist_preset"))
                    p->setValueNotifyingHost(p->convertTo0to1((float)presetIndex));
            }
        }

        // Always activate START tab (tab 0 for guitar modules, or tab 0 SIDECHAIN for bass)
        tabBar.setActiveTab(0);
        if (slotIndex == 0 && bassView)                 bassView->setTab(0);
        else if (slotIndex == 1 && acousticView)        acousticView->setTab(0);
        else if (slotIndex == 2 && rhythmView)          rhythmView->setTab(0);
        else if (slotIndex == 3 && cleanCrunchView)     cleanCrunchView->setTab(0);
        else if (slotIndex == 4 && leadCleanCrunchView) leadCleanCrunchView->setTab(0);
        else if (slotIndex == 5 && leadDistView)        leadDistView->setTab(0);

        updateWelcomeVisibility();
    };

    wizard.onWizardSkipped = [this]()
    {
        processorRef.setWizardCompleted(true);
        processorRef.setWelcomeDismissed(true);
        lastSeenWelcomeDismissed = true;
        wizard.setVisible(false);
        firstBoot.setVisible(false);
        updateWelcomeVisibility();
    };
    addChildComponent(wizard);

    refreshPresetList();

    // Check shared language
    int initialLang = AsanovSound::InterPluginLearnHub::getInstance().getLanguage();
    header.setLanguage(initialLang);
    updateLanguage(initialLang);

    // Check initial Global Hub Genre Snapshot
    {
        auto& globalHub = AsanovSound::InterPluginGlobalHub::getInstance();
        uint32_t currentHubEpoch = globalHub.getSnapshotEpoch();
        uint32_t procEpoch = processorRef.lastSeenGlobalSnapshotEpoch.load(std::memory_order_relaxed);

        if (currentHubEpoch > 0)
        {
            int targetGenre = globalHub.getActiveGenreSnapshot();
            if (targetGenre >= 0 && targetGenre <= 5)
            {
                processorRef.applyGenreSnapshot(targetGenre);
                processorRef.setCurrentPresetIndex(targetGenre);
                processorRef.isUserModified.store(false, std::memory_order_relaxed);
            }
            processorRef.lastSeenGlobalSnapshotEpoch.store(currentHubEpoch, std::memory_order_relaxed);
        }

        lastSeenGlobalSnapshotEpoch = currentHubEpoch;
        int currentPreset = processorRef.getCurrentPresetIndex();
        lastSeenLocalPreset = currentPreset;
        syncPresetUI(currentPreset);
    }

    // Restore active guitar slot
    lastSeenWelcomeDismissed = processorRef.isWelcomeDismissed();
    int activeSlot = processorRef.getActiveMode();
    setGuitarSlot(activeSlot);
    updateWelcomeVisibility();

    // Check CLI parameters in standalone mode for testing
    auto cmd = juce::JUCEApplicationBase::getCommandLineParameters();
    if (cmd.contains("--boot") || cmd.contains("--welcome") || cmd.contains("--wizard"))
    {
        processorRef.setWelcomeDismissed(false);
        processorRef.setWizardCompleted(false);
        updateWelcomeVisibility();
    }
    else if (cmd.contains("--lang=en"))
    {
        header.setLanguage(1);
        updateLanguage(1);
    }
    else if (cmd.contains("--lang=ru"))
    {
        header.setLanguage(0);
        updateLanguage(0);
    }

    if (cmd.contains("--slot=bass") || cmd.contains("--slot=0"))
    {
        processorRef.setWizardCompleted(true);
        processorRef.setWelcomeDismissed(true);
        updateWelcomeVisibility();
        setGuitarSlot(0);
    }
    else if (cmd.contains("--slot=acgtr") || cmd.contains("--slot=1"))
    {
        processorRef.setWizardCompleted(true);
        processorRef.setWelcomeDismissed(true);
        updateWelcomeVisibility();
        setGuitarSlot(1);
    }
    else if (cmd.contains("--slot=rhydist") || cmd.contains("--slot=2"))
    {
        processorRef.setWizardCompleted(true);
        processorRef.setWelcomeDismissed(true);
        updateWelcomeVisibility();
        setGuitarSlot(2);
    }
    else if (cmd.contains("--slot=cleancrunch") || cmd.contains("--slot=clean") || cmd.contains("--slot=cleanrhythm") || cmd.contains("--slot=3"))
    {
        processorRef.setWizardCompleted(true);
        processorRef.setWelcomeDismissed(true);
        updateWelcomeVisibility();
        setGuitarSlot(3);
    }
    else if (cmd.contains("--slot=leadclean") || cmd.contains("--slot=leadcleancrunch") || cmd.contains("--slot=cleanlead") || cmd.contains("--slot=4"))
    {
        processorRef.setWizardCompleted(true);
        processorRef.setWelcomeDismissed(true);
        updateWelcomeVisibility();
        setGuitarSlot(4);
    }
    else if (cmd.contains("--slot=leaddist") || cmd.contains("--slot=5"))
    {
        processorRef.setWizardCompleted(true);
        processorRef.setWelcomeDismissed(true);
        updateWelcomeVisibility();
        setGuitarSlot(5);
    }
    else if (cmd.contains("--slot=acbus") || cmd.contains("--slot=6"))
    {
        processorRef.setWizardCompleted(true);
        processorRef.setWelcomeDismissed(true);
        updateWelcomeVisibility();
        setGuitarSlot(6);
    }
    else if (cmd.contains("--slot=distbus") || cmd.contains("--slot=7"))
    {
        processorRef.setWizardCompleted(true);
        processorRef.setWelcomeDismissed(true);
        updateWelcomeVisibility();
        setGuitarSlot(7);
    }

    if (cmd.contains("--tab=start") || cmd.contains("--tab=style") || cmd.contains("--tab=0"))
    {
        tabBar.setActiveTab(0);
        if (bassView && currentSlotIndex == 0) bassView->setTab(0);
        if (acousticView && currentSlotIndex == 1) acousticView->setTab(0);
        if (rhythmView && currentSlotIndex == 2) rhythmView->setTab(0);
        if (cleanCrunchView && currentSlotIndex == 3) cleanCrunchView->setTab(0);
        if (leadCleanCrunchView && currentSlotIndex == 4) leadCleanCrunchView->setTab(0);
        if (leadDistView && currentSlotIndex == 5) leadDistView->setTab(0);
    }
    else if (cmd.contains("--tab=sidechain") || (cmd.contains("--tab=1") && currentSlotIndex != 0 && currentSlotIndex != 3 && currentSlotIndex != 4 && currentSlotIndex != 5))
    {
        int tIdx = (currentSlotIndex == 0 ? 0 : 1);
        tabBar.setActiveTab(tIdx);
        if (bassView && currentSlotIndex == 0) bassView->setTab(0);
        if (acousticView && currentSlotIndex == 1) acousticView->setTab(1);
        if (rhythmView && currentSlotIndex == 2) rhythmView->setTab(1);
    }
    else if (cmd.contains("--tab=sat") || (currentSlotIndex == 0 && cmd.contains("--tab=1")))
    {
        tabBar.setActiveTab(1);
        if (bassView && currentSlotIndex == 0) bassView->setTab(1);
    }
    else if (cmd.contains("--tab=eq") || (currentSlotIndex == 0 && cmd.contains("--tab=2")) || ((currentSlotIndex == 1 || currentSlotIndex == 2) && cmd.contains("--tab=2")) || ((currentSlotIndex >= 3 && currentSlotIndex <= 5) && cmd.contains("--tab=1")))
    {
        int tabToSet = (currentSlotIndex == 0 ? 2 : ((currentSlotIndex >= 3 && currentSlotIndex <= 5) ? 1 : 2));
        tabBar.setActiveTab(tabToSet);
        if (bassView && currentSlotIndex == 0) bassView->setTab(2);
        if (acousticView && currentSlotIndex == 1) acousticView->setTab(2);
        if (rhythmView && currentSlotIndex == 2) rhythmView->setTab(2);
        if (cleanCrunchView && currentSlotIndex == 3) cleanCrunchView->setTab(1);
        if (leadCleanCrunchView && currentSlotIndex == 4) leadCleanCrunchView->setTab(1);
        if (leadDistView && currentSlotIndex == 5) leadDistView->setTab(1);
    }
    else if (cmd.contains("--tab=comp") || (currentSlotIndex == 0 && (cmd.contains("--tab=3") || cmd.contains("--tab=4"))) || ((currentSlotIndex >= 3 && currentSlotIndex <= 5) && cmd.contains("--tab=2")))
    {
        int tabToSet = (currentSlotIndex == 0 ? 3 : 2);
        tabBar.setActiveTab(tabToSet);
        if (bassView && currentSlotIndex == 0) bassView->setTab(3);
        if (cleanCrunchView && currentSlotIndex == 3) cleanCrunchView->setTab(2);
        if (leadCleanCrunchView && currentSlotIndex == 4) leadCleanCrunchView->setTab(2);
        if (leadDistView && currentSlotIndex == 5) leadDistView->setTab(2);
    }
    else if (cmd.contains("--tab=space") || (currentSlotIndex == 5 && cmd.contains("--tab=3")))
    {
        tabBar.setActiveTab(3);
        if (leadDistView && currentSlotIndex == 5) leadDistView->setTab(3);
    }

    for (int sIdx = 0; sIdx < 4; ++sIdx)
    {
        if (cmd.contains("--basscomp=" + juce::String(sIdx)))
        {
            if (auto* p = processorRef.getAPVTS().getParameter("bass_comp_style"))
                p->setValueNotifyingHost(p->convertTo0to1((float)sIdx));
            break;
        }
    }

    if (cmd.contains("--leadvocal=solo") || cmd.contains("--leadvocal=0"))
    {
        if (auto* trackParam = processorRef.getAPVTS().getParameter("lead_clean_vocal_mode"))
            trackParam->setValueNotifyingHost(trackParam->convertTo0to1(0.0f));
    }
    else if (cmd.contains("--leadvocal=duet") || cmd.contains("--leadvocal=1"))
    {
        if (auto* trackParam = processorRef.getAPVTS().getParameter("lead_clean_vocal_mode"))
            trackParam->setValueNotifyingHost(trackParam->convertTo0to1(1.0f));
    }

    for (int pIdx = 0; pIdx < 6; ++pIdx)
    {
        if (cmd.contains("--leadpreset=" + juce::String(pIdx)))
        {
            if (auto* presetParam = processorRef.getAPVTS().getParameter("lead_clean_preset_idx"))
                presetParam->setValueNotifyingHost(presetParam->convertTo0to1((float)pIdx));
            break;
        }
    }

    if (cmd.contains("--leaddelay=on") || cmd.contains("--leaddelay=1"))
    {
        if (auto* dParam = processorRef.getAPVTS().getParameter("lead_clean_delay_enable"))
            dParam->setValueNotifyingHost(1.0f);
    }
    else if (cmd.contains("--leaddelay=off") || cmd.contains("--leaddelay=0"))
    {
        if (auto* dParam = processorRef.getAPVTS().getParameter("lead_clean_delay_enable"))
            dParam->setValueNotifyingHost(0.0f);
    }

    if (cmd.contains("--leadreverb=off") || cmd.contains("--leadreverb=0"))
    {
        if (auto* rParam = processorRef.getAPVTS().getParameter("lead_clean_reverb_send"))
            rParam->setValueNotifyingHost(0.0f);
    }
    else if (cmd.contains("--leadreverb=on") || cmd.contains("--leadreverb=1"))
    {
        if (auto* rParam = processorRef.getAPVTS().getParameter("lead_clean_reverb_send"))
            rParam->setValueNotifyingHost(1.0f);
    }

    if (cmd.contains("--cleanmode=left") || cmd.contains("--cleanmode=0"))
    {
        if (auto* trackParam = processorRef.getAPVTS().getParameter("clean_mode_index"))
            trackParam->setValueNotifyingHost(trackParam->convertTo0to1(0.0f));
    }
    else if (cmd.contains("--cleanmode=right") || cmd.contains("--cleanmode=1"))
    {
        if (auto* trackParam = processorRef.getAPVTS().getParameter("clean_mode_index"))
            trackParam->setValueNotifyingHost(trackParam->convertTo0to1(1.0f));
    }
    else if (cmd.contains("--cleanmode=doubler") || cmd.contains("--cleanmode=2"))
    {
        if (auto* trackParam = processorRef.getAPVTS().getParameter("clean_mode_index"))
            trackParam->setValueNotifyingHost(trackParam->convertTo0to1(2.0f));
    }

    for (int pIdx = 0; pIdx < 6; ++pIdx)
    {
        if (cmd.contains("--cleanpreset=" + juce::String(pIdx)))
        {
            if (auto* presetParam = processorRef.getAPVTS().getParameter("clean_preset_index"))
                presetParam->setValueNotifyingHost(presetParam->convertTo0to1((float)pIdx));
            break;
        }
    }

    if (cmd.contains("--acmode=left") || cmd.contains("--acmode=0"))
    {
        if (auto* trackParam = processorRef.getAPVTS().getParameter("ac_gtr_track_mode"))
            trackParam->setValueNotifyingHost(trackParam->convertTo0to1(0.0f));
    }
    else if (cmd.contains("--acmode=right") || cmd.contains("--acmode=1"))
    {
        if (auto* trackParam = processorRef.getAPVTS().getParameter("ac_gtr_track_mode"))
            trackParam->setValueNotifyingHost(trackParam->convertTo0to1(1.0f));
    }
    else if (cmd.contains("--acmode=single") || cmd.contains("--acmode=doubler") || cmd.contains("--acmode=2"))
    {
        if (auto* trackParam = processorRef.getAPVTS().getParameter("ac_gtr_track_mode"))
            trackParam->setValueNotifyingHost(trackParam->convertTo0to1(2.0f));
    }

    for (int pIdx = 0; pIdx < 6; ++pIdx)
    {
        if (cmd.contains("--acpreset=" + juce::String(pIdx)))
        {
            if (auto* presetParam = processorRef.getAPVTS().getParameter("ac_gtr_preset_idx"))
                presetParam->setValueNotifyingHost(presetParam->convertTo0to1((float)pIdx));
            break;
        }
    }

    if (cmd.contains("--acdelay=1") || cmd.contains("--acdelay=on"))
    {
        if (auto* delayParam = processorRef.getAPVTS().getParameter("ac_gtr_delay_enable"))
            delayParam->setValueNotifyingHost(1.0f);
    }
    else if (cmd.contains("--acdelay=0") || cmd.contains("--acdelay=off"))
    {
        if (auto* delayParam = processorRef.getAPVTS().getParameter("ac_gtr_delay_enable"))
            delayParam->setValueNotifyingHost(0.0f);
    }

    if (cmd.contains("--acdelaymix="))
    {
        auto valStr = cmd.fromFirstOccurrenceOf("--acdelaymix=", false, false).upToFirstOccurrenceOf(" ", false, false);
        float mixVal = valStr.getFloatValue();
        if (auto* mixParam = processorRef.getAPVTS().getParameter("ac_gtr_delay_mix"))
            mixParam->setValueNotifyingHost(mixParam->convertTo0to1(mixVal));
    }

    if (cmd.contains("--wizard-step2"))
    {
        processorRef.setWizardCompleted(false);
        updateWelcomeVisibility();
        wizard.startWizard(2);
        wizard.setStepForPreview(GuitarFixUI::SetupWizardComponent::Step::InputSignal);
    }

    // Sync master bypass
    if (auto* bypassParam = processorRef.getAPVTS().getRawParameterValue("master_bypass"))
        header.setBypassState(bypassParam->load() > 0.5f);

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
            juce::Timer::callAfterDelay(250, [safeThis = juce::Component::SafePointer<GuitarFixAudioProcessorEditor>(this), outPath]()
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

GuitarFixAudioProcessorEditor::~GuitarFixAudioProcessorEditor()
{
    stopTimer();
    wizard.onWizardFinished = nullptr;
    wizard.onWizardSkipped = nullptr;
    firstBoot.onInstrumentSelected = nullptr;
    header.onWizardClicked = nullptr;
    header.onModuleChanged = nullptr;
    header.onPresetChanged = nullptr;
    header.onSavePresetClicked = nullptr;
    header.onUndoClicked = nullptr;
    header.onRedoClicked = nullptr;
    header.onLanguageChanged = nullptr;
    header.onBypassToggled = nullptr;
    tabBar.onTabChanged = nullptr;
    if (bassView) bassView->onStyleSelected = nullptr;
    if (rhythmView) rhythmView->onFooterHint = nullptr;
    bassView.reset();
    acousticView.reset();
    rhythmView.reset();
    cleanCrunchView.reset();
    leadCleanCrunchView.reset();
    leadDistView.reset();
    placeholderView.reset();
}

void GuitarFixAudioProcessorEditor::refreshPresetList()
{
    juce::StringArray presets;
    if (AsanovSound::Localization::isEnglish())
    {
        presets = { "STUDIO TIGHT", "MODERN ROCK", "PUNCHY METAL", "POP-PUNK", "VINTAGE WARM", "ACOUSTIC BALLAD", "CUSTOM" };
    }
    else
    {
        presets = { "STUDIO TIGHT", "MODERN ROCK", "PUNCHY METAL", "POP-PUNK", "VINTAGE WARM", "ACOUSTIC BALLAD", GUITARFIX_STR("ПОЛЬЗОВАТЕЛЬСКИЙ") };
    }
    header.setPresetList(presets, processorRef.currentPresetIndex.load(std::memory_order_relaxed));
}

void GuitarFixAudioProcessorEditor::syncPresetUI(int presetIndex)
{
    lastSeenLocalPreset = presetIndex;
    header.setPresetIndex(presetIndex);
    if (bassView && bassView->isVisible())
        bassView->updateMetering();
    else if (rhythmView && rhythmView->isVisible())
        rhythmView->updateMetering();
    else if (acousticView && acousticView->isVisible())
        acousticView->updateMetering();
    else if (cleanCrunchView && cleanCrunchView->isVisible())
        cleanCrunchView->updateMetering();
    else if (leadCleanCrunchView && leadCleanCrunchView->isVisible())
        leadCleanCrunchView->updateMetering();
    else if (leadDistView && leadDistView->isVisible())
        leadDistView->updateMetering();
    repaint();
}

void GuitarFixAudioProcessorEditor::updateWelcomeVisibility()
{
    bool showWizard = (!processorRef.isWizardCompleted() || !processorRef.isWelcomeDismissed());
    wizard.setVisible(showWizard);
    firstBoot.setVisible(false);

    if (showWizard)
    {
        wizard.toFront(false);
        tabBar.setVisible(false);
        if (bassView)            bassView->setVisible(false);
        if (acousticView)        acousticView->setVisible(false);
        if (rhythmView)          rhythmView->setVisible(false);
        if (cleanCrunchView)     cleanCrunchView->setVisible(false);
        if (leadCleanCrunchView) leadCleanCrunchView->setVisible(false);
        if (leadDistView)        leadDistView->setVisible(false);
        if (placeholderView)     placeholderView->setVisible(false);
    }
    else
    {
        tabBar.setVisible(true);
        if (currentSlotIndex == 0 && bassView)                 bassView->setVisible(true);
        else if (currentSlotIndex == 1 && acousticView)        acousticView->setVisible(true);
        else if (currentSlotIndex == 2 && rhythmView)          rhythmView->setVisible(true);
        else if (currentSlotIndex == 3 && cleanCrunchView)     cleanCrunchView->setVisible(true);
        else if (currentSlotIndex == 4 && leadCleanCrunchView) leadCleanCrunchView->setVisible(true);
        else if (currentSlotIndex == 5 && leadDistView)        leadDistView->setVisible(true);
        else if (placeholderView)                              placeholderView->setVisible(true);
    }

    resized();
}

void GuitarFixAudioProcessorEditor::setGuitarSlot(int slotIndex)
{
    footerHoverHint.clear();
    currentSlotIndex = slotIndex;
    processorRef.setActiveMode(slotIndex, true);
    header.setModuleIndex(slotIndex);

    updateModuleTabs(slotIndex);

    // Hide all views first to prevent any overlay or occlusion
    if (bassView)            bassView->setVisible(false);
    if (acousticView)        acousticView->setVisible(false);
    if (rhythmView)          rhythmView->setVisible(false);
    if (cleanCrunchView)     cleanCrunchView->setVisible(false);
    if (leadCleanCrunchView) leadCleanCrunchView->setVisible(false);
    if (leadDistView)        leadDistView->setVisible(false);
    if (placeholderView)     placeholderView->setVisible(false);

    // Always select START tab (tab 0) for guitar modules (or SIDECHAIN for bass)
    constexpr int targetTab = 0;
    tabBar.setActiveTab(targetTab);

    if (slotIndex == 0) // BASS GUITAR
    {
        if (bassView)
        {
            bassView->setVisible(true);
            bassView->setTab(targetTab);
        }
        tabBar.setVisible(true);
    }
    else if (slotIndex == 1) // AC GTR
    {
        if (acousticView)
        {
            acousticView->setVisible(true);
            acousticView->setTab(targetTab);
        }
        tabBar.setVisible(true);
    }
    else if (slotIndex == 2) // RHYTHM DIST
    {
        if (rhythmView)
        {
            rhythmView->setVisible(true);
            rhythmView->setTab(targetTab);
        }
        tabBar.setVisible(true);
    }
    else if (slotIndex == 3) // CLEAN / CRUNCH RHYTHM
    {
        if (cleanCrunchView)
        {
            cleanCrunchView->setVisible(true);
            cleanCrunchView->setTab(targetTab);
        }
        tabBar.setVisible(true);
    }
    else if (slotIndex == 4) // LEAD CLEAN / CRUNCH
    {
        if (leadCleanCrunchView)
        {
            leadCleanCrunchView->setVisible(true);
            leadCleanCrunchView->setTab(targetTab);
        }
        tabBar.setVisible(true);
    }
    else if (slotIndex == 5) // LEAD DIST
    {
        if (leadDistView)
        {
            leadDistView->setVisible(true);
            leadDistView->setTab(targetTab);
        }
        tabBar.setVisible(true);
    }
    else
    {
        if (placeholderView)
        {
            placeholderView->setSlotIndex(slotIndex);
            placeholderView->setVisible(true);
        }
        tabBar.setVisible(true);
    }

    resized();
    repaint();
}

void GuitarFixAudioProcessorEditor::updateModuleTabs(int slotIndex)
{
    const bool isEn = AsanovSound::Localization::isEnglish();

    switch (slotIndex)
    {
        case 0: // BASS GUITAR
            tabBar.setInstrument(0, isEn ? "BASS GUITAR" : GUITARFIX_STR("БАС-ГИТАРА"));
            tabBar.setTabs({ "SIDECHAIN", "SAT", "EQ", "COMP" }, bassView ? bassView->getTab() : 0);
            break;

        case 1: // AC GTR
            tabBar.setInstrument(1, isEn ? "ACOUSTIC GUITAR" : GUITARFIX_STR("АКУСТИКА"));
            tabBar.setTabs({ "START", "SIDECHAIN", "EQ" }, acousticView ? acousticView->getTab() : 0);
            break;

        case 2: // RHY DIST
            tabBar.setInstrument(2, isEn ? "DISTORTION RHYTHM" : GUITARFIX_STR("ДИСТОРШН РИТМ"));
            tabBar.setTabs({ "START", "SIDECHAIN", "EQ" }, rhythmView ? rhythmView->getTab() : 0);
            break;

        case 3: // CLEAN / CRUNCH RHYTHM
            tabBar.setInstrument(3, isEn ? "CLEAN / CRUNCH RHYTHM" : GUITARFIX_STR("ЧИСТЫЙ / КРАНЧ РИТМ"));
            tabBar.setTabs({ "START", "SIDECHAIN", "EQ" }, cleanCrunchView ? cleanCrunchView->getTab() : 0);
            break;

        case 4: // LEAD CLEAN / CRUNCH
            tabBar.setInstrument(4, isEn ? "CLEAN / CRUNCH LEAD" : GUITARFIX_STR("ЧИСТЫЙ / КРАНЧ ЛИД"));
            tabBar.setTabs({ "START", "EQ" }, leadCleanCrunchView ? leadCleanCrunchView->getTab() : 0);
            break;

        case 5: // LEAD DIST
            tabBar.setInstrument(5, isEn ? "DISTORTION LEAD" : GUITARFIX_STR("ДИСТОРШН ЛИД"));
            tabBar.setTabs({ "START", "EQ" }, leadDistView ? leadDistView->getTab() : 0);
            break;

        case 6: // AC BUS
            tabBar.setInstrument(6, isEn ? "ACOUSTIC BUS" : GUITARFIX_STR("АКУСТ. ШИНА"));
            tabBar.setTabs({ "PREVIEW" }, 0);
            break;

        case 7: // DIST BUS
            tabBar.setInstrument(7, isEn ? "DISTORTION BUS" : GUITARFIX_STR("ДИСТ. ШИНА"));
            tabBar.setTabs({ "PREVIEW" }, 0);
            break;

        default:
            break;
    }
}

void GuitarFixAudioProcessorEditor::updateLanguage(int lang)
{
    AsanovSound::Localization::setLanguage(lang == 1 ? AsanovSound::Language::English : AsanovSound::Language::Russian);
    refreshPresetList();
    updateModuleTabs(currentSlotIndex);
    wizard.setLanguage(lang);

    if (bassView)
        bassView->setLanguage(lang);

    if (acousticView)
        acousticView->setLanguage(lang);

    if (rhythmView)
        rhythmView->setLanguage(lang);

    if (cleanCrunchView)
        cleanCrunchView->setLanguage(lang);

    if (leadCleanCrunchView)
        leadCleanCrunchView->setLanguage(lang);

    if (leadDistView)
        leadDistView->setLanguage(lang);

    if (placeholderView)
        placeholderView->setLanguage(lang);

    repaint();
}

void GuitarFixAudioProcessorEditor::updateUndoRedoButtons()
{
    const bool cu = processorRef.canUndo();
    const int uc = processorRef.getUndoCount();
    const bool cr = processorRef.canRedo();
    const int rc = processorRef.getRedoCount();
    if (cu != lastCanUndo || uc != lastUndoCount || cr != lastCanRedo || rc != lastRedoCount)
    {
        lastCanUndo = cu;
        lastUndoCount = uc;
        lastCanRedo = cr;
        lastRedoCount = rc;
        header.setUndoRedoState(cu, uc, cr, rc);
    }
}

void GuitarFixAudioProcessorEditor::syncUIFromProcessorHistory()
{
    lastSeenWelcomeDismissed = processorRef.isWelcomeDismissed();
    currentSlotIndex = processorRef.getActiveMode();
    header.setModuleIndex(currentSlotIndex);
    updateModuleTabs(currentSlotIndex);
    if (bassView)            bassView->setVisible(false);
    if (acousticView)        acousticView->setVisible(false);
    if (rhythmView)          rhythmView->setVisible(false);
    if (cleanCrunchView)     cleanCrunchView->setVisible(false);
    if (leadCleanCrunchView) leadCleanCrunchView->setVisible(false);
    if (leadDistView)        leadDistView->setVisible(false);
    if (placeholderView)     placeholderView->setVisible(false);
    updateWelcomeVisibility();
    if (auto* bp = processorRef.getAPVTS().getRawParameterValue("master_bypass"))
        header.setBypassState(bp->load(std::memory_order_relaxed) > 0.5f);
    syncPresetUI(processorRef.currentPresetIndex.load(std::memory_order_relaxed));
    lastUndoCount = -1;
    lastRedoCount = -1;
    updateUndoRedoButtons();
}

void GuitarFixAudioProcessorEditor::timerCallback()
{
    AsanovSound::InterPluginOfflineScanner::getInstance().checkAndPerformScanIfNeeded();
    updateUndoRedoButtons();

    bool isDismissed = processorRef.isWelcomeDismissed();
    int procMode = processorRef.getActiveMode();
    if (isDismissed != lastSeenWelcomeDismissed || procMode != currentSlotIndex)
    {
        lastSeenWelcomeDismissed = isDismissed;
        setGuitarSlot(procMode);
        updateWelcomeVisibility();
    }

    auto& hub = AsanovSound::InterPluginLearnHub::getInstance();
    hub.checkCalibratedTimeout();

    // 0. Project-wide Global Hub Genre Snapshot Sync
    auto& globalHub = AsanovSound::InterPluginGlobalHub::getInstance();
    uint32_t hubEpoch = globalHub.getSnapshotEpoch();
    if (hubEpoch != lastSeenGlobalSnapshotEpoch && hubEpoch > 0)
    {
        lastSeenGlobalSnapshotEpoch = hubEpoch;
        processorRef.lastSeenGlobalSnapshotEpoch.store(hubEpoch, std::memory_order_relaxed);
        int targetGenre = globalHub.getActiveGenreSnapshot();
        if (targetGenre >= 0 && targetGenre <= 5)
        {
            if (processorRef.getCurrentPresetIndex() != targetGenre)
            {
                processorRef.saveCustomPresetState();
                processorRef.applyGenreSnapshot(targetGenre);
                processorRef.setCurrentPresetIndex(targetGenre);
                processorRef.isUserModified.store(false, std::memory_order_relaxed);
                lastSeenLocalPreset = targetGenre;
                syncPresetUI(targetGenre);
            }
        }
    }

    // 1b. Local Preset Sync (e.g. user modified a parameter -> update to Custom)
    int currentProcPreset = processorRef.getCurrentPresetIndex();
    if (currentProcPreset != lastSeenLocalPreset)
    {
        lastSeenLocalPreset = currentProcPreset;
        header.setPresetIndex(currentProcPreset);
    }

    // 2. Process-wide language sync
    int sharedLang = hub.getLanguage();
    if (sharedLang != (AsanovSound::Localization::isEnglish() ? 1 : 0))
    {
        header.setLanguage(sharedLang);
        updateLanguage(sharedLang);
    }

    // 3. Update Metering of active sub-view
    if (bassView && bassView->isVisible())
        bassView->updateMetering();
    else if (acousticView && acousticView->isVisible())
        acousticView->updateMetering();
    else if (rhythmView && rhythmView->isVisible())
        rhythmView->updateMetering();
    else if (cleanCrunchView && cleanCrunchView->isVisible())
        cleanCrunchView->updateMetering();
    else if (leadCleanCrunchView && leadCleanCrunchView->isVisible())
        leadCleanCrunchView->updateMetering();
    else if (leadDistView && leadDistView->isVisible())
        leadDistView->updateMetering();
    else if (placeholderView && placeholderView->isVisible())
        placeholderView->updateMetering();

    // Push health status to global hub
    bool isScLinked = (currentSlotIndex == 0 && AsanovSound::InterPluginKickBus::getInstance().isKickActive());
    globalHub.updateHealthStatus(processorRef.globalHubInstanceId,
                                 processorRef.hasMonoRoutingError.load(std::memory_order_relaxed),
                                 processorRef.hasInputOverload.load(std::memory_order_relaxed),
                                 currentSlotIndex,
                                 isScLinked,
                                 processorRef.isTrackCalibrated.load(std::memory_order_relaxed));

    if (!firstBoot.isVisible())
        repaint(getLocalBounds().removeFromBottom(24));
}

bool GuitarFixAudioProcessorEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (const auto& f : files)
    {
        if (f.endsWithIgnoreCase(".wav") || f.endsWithIgnoreCase(".aif") || f.endsWithIgnoreCase(".aiff") || f.endsWithIgnoreCase(".flac"))
            return true;
    }
    return false;
}

void GuitarFixAudioProcessorEditor::filesDropped(const juce::StringArray& files, int /*x*/, int /*y*/)
{
    if (!processorRef.isWelcomeDismissed())
    {
        for (const auto& f : files)
        {
            juce::File candidate(f);
            auto route = AsanovSound::TrackNameAutoRouter::detectGuitarMode(candidate.getFileNameWithoutExtension());
            if (route.matched)
            {
                processorRef.hasManualModuleSelection.store(true, std::memory_order_relaxed);
                processorRef.setWelcomeDismissed(true);
                lastSeenWelcomeDismissed = true;
                setGuitarSlot(route.targetMode);
                updateWelcomeVisibility();
                break;
            }
        }
    }
}

void GuitarFixAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(GuitarFixUI::Colors::bgBottom);

    if (!firstBoot.isVisible())
    {
        const int footerHeight = 24;
        auto footerRect = getLocalBounds().removeFromBottom(footerHeight);
        const bool isEn = AsanovSound::Localization::isEnglish();
        const bool monoErr = processorRef.hasMonoRoutingError.load(std::memory_order_relaxed);
        const bool inClip = processorRef.hasInputOverload.load(std::memory_order_relaxed);

        if (monoErr)
        {
            // Priority 1: Critical tracking error (Big Red)
            g.setColour(juce::Colour(0xff3d1418));
            g.fillRect(footerRect);
            g.setColour(juce::Colour(0xffff3b30));
            g.drawRect(footerRect, 1);

            g.setFont(GuitarFixUI::getUnifiedFont(11.0f, true));
            g.setColour(juce::Colour(0xffff453a));
            juce::String errTxt = isEn ? "⚠ SWITCH TRACK OUTPUT FROM MONO TO STEREO (○○ / INTERLEAVE)"
                                       : GUITARFIX_STR("⚠ ПЕРЕВЕДИТЕ ВЫВОД МОНО-ДОРОЖКИ В СТЕРЕО (КНОПКА ○○ / INTERLEAVE)");
            g.drawFittedText(errTxt, footerRect, juce::Justification::centred, 1);
        }
        else if (inClip)
        {
            // Priority 2: Input overload (Orange-Red)
            g.setColour(juce::Colour(0xff2a1608));
            g.fillRect(footerRect);
            g.setColour(juce::Colour(0xffff9800));
            g.drawRect(footerRect, 1);

            g.setFont(GuitarFixUI::getUnifiedFont(10.5f, true));
            g.setColour(juce::Colour(0xffffb74d));
            juce::String clipTxt = isEn ? "⚠ INPUT OVERLOAD! Lower clip gain or run GLOBAL LEARN"
                                        : GUITARFIX_STR("⚠ ПЕРЕГРУЗКА ВХОДА! Уменьшите гейн клипа или запустите GLOBAL LEARN");
            g.drawFittedText(clipTxt, footerRect, juce::Justification::centred, 1);
        }
        else
        {
            // Priority 3: Normal mode
            g.setColour(juce::Colour(0xff12151a));
            g.fillRect(footerRect);
            g.setColour(juce::Colour(0xff273341));
            g.drawLine((float)footerRect.getX(), (float)footerRect.getY(), (float)footerRect.getRight(), (float)footerRect.getY(), 1.0f);

            bool isConnected = false;
            juce::String statusText = "";

            if (currentSlotIndex == 0) // Bass
            {
                isConnected = AsanovSound::InterPluginKickBus::getInstance().isKickActive();
                statusText = isConnected
                    ? (isEn ? "KICK DUCKING: ACTIVE (BASS 65 Hz DYNAMIC RESONANCE DUCKER LINKED)"
                            : GUITARFIX_STR("KICK DUCKING: АКТИВЕН (СВЯЗКА С БОЧКОЙ 65 Гц УСТАНОВЛЕНА)"))
                    : (isEn ? "KICK DUCKING: STANDBY (WAITING FOR DRUMFIX KICK TRACK)"
                            : GUITARFIX_STR("KICK DUCKING: ОЖИДАНИЕ (СВЯЗЬ С БОЧКОЙ DRUMFIX НЕ ОБНАРУЖЕНА)"));
            }
            else if (currentSlotIndex == 2 || currentSlotIndex == 3) // Rhythm
            {
                isConnected = processorRef.isLeadDuckingActive();
                statusText = isConnected
                    ? (isEn ? "LEAD GUITAR DUCKING: ACTIVE (AUTO-PRIORITY SAFE CAP -3.5 dB)"
                            : GUITARFIX_STR("LEAD GUITAR DUCKING: АКТИВЕН (АВТО-ПРИОРИТЕТ SAFE CAP -3.5 dB)"))
                    : (isEn ? "LEAD GUITAR DUCKING: STANDBY (WAITING FOR LEAD GUITAR TRACK)"
                            : GUITARFIX_STR("LEAD GUITAR DUCKING: ОЖИДАНИЕ (СВЯЗЬ С ЛИД-ГИТАРОЙ НЕ ОБНАРУЖЕНА)"));
            }
            else
            {
                isConnected = true;
                statusText = isEn ? "GUITARFIX ENGINE: ACTIVE // ZERO-LATENCY DSP READY"
                                  : GUITARFIX_STR("GUITARFIX: АКТИВЕН // АЛГОРИТМЫ ОБРАБОТКИ ГОТОВЫ К РАБОТЕ");
            }

            int64_t nowMs = juce::Time::currentTimeMillis();
            if (footerHoverHint.isNotEmpty())
            {
                isConnected = true;
                statusText = footerHoverHint;
            }
            else if (nowMs - processorRef.autoRoutedTimestampMs.load(std::memory_order_relaxed) < 4000
                     && processorRef.lastAutoRoutedTrackName.isNotEmpty())
            {
                isConnected = true;
                statusText = isEn
                    ? ("AUTO-ROUTED FROM TRACK \xc2\xab" + processorRef.lastAutoRoutedTrackName + "\xc2\xbb \xe2\x9e\x94 " + processorRef.autoRoutedModuleNameEng)
                    : (juce::String::fromUTF8("АВТО-ВЫБОР ПО ДОРОЖКЕ «") + processorRef.lastAutoRoutedTrackName + juce::String::fromUTF8("» ➔ ") + processorRef.autoRoutedModuleNameRus);
            }

            const juce::Colour dotCol = isConnected ? GuitarFixUI::Colors::neonCyan : GuitarFixUI::Colors::textMuted;
            g.setColour(dotCol);
            g.fillEllipse((float)footerRect.getX() + 16.0f, (float)footerRect.getY() + 8.0f, 8.0f, 8.0f);

            g.setFont(GuitarFixUI::getUnifiedFont(footerHoverHint.isNotEmpty() ? 10.5f : 11.0f, true));
            g.setColour(isConnected ? GuitarFixUI::Colors::mintWhite : GuitarFixUI::Colors::textMuted);
            g.drawFittedText(statusText, footerRect.withTrimmedLeft(32).withTrimmedRight(16), juce::Justification::centredLeft, 1);
        }
    }
}

void GuitarFixAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    header.setBounds(area.removeFromTop(headerHeight));

    if (wizard.isVisible() || firstBoot.isVisible())
    {
        if (wizard.isVisible())
            wizard.setBounds(area);
        else if (firstBoot.isVisible())
            firstBoot.setBounds(area);
        return;
    }

    tabBar.setBounds(area.removeFromTop(tabBarHeight));

    const int footerHeight = 24;
    area.removeFromBottom(footerHeight);

    if (bassView && bassView->isVisible())
        bassView->setBounds(area);

    if (acousticView && acousticView->isVisible())
        acousticView->setBounds(area);

    if (rhythmView && rhythmView->isVisible())
        rhythmView->setBounds(area);

    if (cleanCrunchView && cleanCrunchView->isVisible())
        cleanCrunchView->setBounds(area);

    if (leadCleanCrunchView && leadCleanCrunchView->isVisible())
        leadCleanCrunchView->setBounds(area);

    if (leadDistView && leadDistView->isVisible())
        leadDistView->setBounds(area);

    if (placeholderView && placeholderView->isVisible())
        placeholderView->setBounds(area);
}
