#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "InterPluginDrumBus.h"
#include "InterPluginSnareBus.h"
#include "InterPluginSnareHitBus.h"
#include "SubPlugins/KickFixer/DSP/InterPluginKickBus.h"
#include "InterPluginLearnHub.h"
#include "Common/InterPluginReverbBus.h"
#include "Common/KitPresetManager.h"
#include "Common/InstanceRegistry.h"

namespace DrumFixContainer
{

juce::AudioProcessorValueTreeState::ParameterLayout DrumFixContainerAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    const juce::StringArray slotChoices = {
        "KICK", "SNARE", "TOMS", "HI-HAT", "OVERHEADS", "ROOM", "DRUM BUS"
    };

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("active_plugin", 1), "Active Plugin", slotChoices, 0));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("master_bypass", 1), "Master Bypass", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("input_trim_db", 1),
        "Input Trim",
        juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f),
        0.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String(val, 1) + " dB"; }
    ));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("embedded_phase_delay_samples", 1),
        "Embedded Phase Delay",
        juce::NormalisableRange<float>(0.0f, 4096.0f, 0.01f),
        0.0f
    ));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("embedded_phase_invert_bool", 1),
        "Embedded Phase Invert",
        false
    ));

    return { params.begin(), params.end() };
}

DrumFixContainerAudioProcessor::DrumFixContainerAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    , apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    embeddedPhaseDelayParam = apvts.getRawParameterValue("embedded_phase_delay_samples");
    embeddedPhaseInvertParam = apvts.getRawParameterValue("embedded_phase_invert_bool");
    phaseCaptureRingBuffer.setSize(1, PhaseCaptureLength);
    phaseCaptureRingBuffer.clear();

    // Pre-instantiate ALL 7 sub-processors upfront to completely eliminate runtime heap allocations in audio thread
    kickProcessor     = std::make_unique<KickFixer::KickFixerAudioProcessor>();
    snareProcessor    = std::make_unique<SnareFix::SnareFixAudioProcessor>();
    hatProcessor      = std::make_unique<HatFix::HatFixAudioProcessor>();
    overProcessor     = std::make_unique<OverFix::OverFixAudioProcessor>();
    overProcessor->setHostedInContainer(true);
    roomProcessor     = std::make_unique<RoomFix::RoomFixAudioProcessor>();
    tomProcessor      = std::make_unique<TomFix::TomFixAudioProcessor>();
    drumBusProcessor  = std::make_unique<DrumBusFix::DrumBusFixAudioProcessor>();

    apvts.addParameterListener("active_plugin", this);
    apvts.addParameterListener("input_trim_db", this);
    apvts.addParameterListener("master_bypass", this);
    apvts.state.addListener(this);

    // Attach ValueTree listener to all sub-processors' APVTS states to detect manual user tweaks
    kickProcessor->getAPVTS().state.addListener(this);
    snareProcessor->getAPVTS().state.addListener(this);
    hatProcessor->getAPVTS().state.addListener(this);
    overProcessor->getAPVTS().state.addListener(this);
    roomProcessor->getAPVTS().state.addListener(this);
    tomProcessor->getAPVTS().state.addListener(this);
    drumBusProcessor->getAPVTS().state.addListener(this);

    InstanceRegistry::getInstance().registerInstance(this);

    instanceUniqueId = static_cast<uint32_t>(juce::Random::getSystemRandom().nextInt(0x7fffffff));
    historyL.resize(HistoryLength, 0.0f);
    historyR.resize(HistoryLength, 0.0f);
    AsanovSound::InterPluginOfflineScanner::getInstance().registerClient(this);

    lastAppliedPresetEpoch = 0;
    lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);
    globalHubInstanceId = AsanovSound::InterPluginGlobalHub::getInstance().registerPluginInstance(AsanovSound::PluginSuiteType::DrumFIX, currentTrackName, activeSlot.load(std::memory_order_relaxed));
    AsanovSound::InterPluginGlobalHub::getInstance().updateHealthStatus(
        globalHubInstanceId,
        hasMonoRoutingError.load(std::memory_order_relaxed),
        hasInputOverload.load(std::memory_order_relaxed),
        activeSlot.load(std::memory_order_relaxed),
        false,
        isTrackCalibrated.load(std::memory_order_relaxed));
    updateKickRegistration();
    updateSnareRegistration();
    updateTomRegistration();

    historyManager.bind(
        [this](juce::MemoryBlock& mb) { getStateInformation(mb); },
        [this](const void* data, int sizeInBytes) { setStateInformation(data, sizeInBytes); }
    );
}

static AsanovSound::VcaGroupId slotToVcaGroup(int s)
{
    if (s == 0) return AsanovSound::VcaGroupId::Kick;
    if (s == 1) return AsanovSound::VcaGroupId::Snare;
    if (s >= 2 && s <= 5) return AsanovSound::VcaGroupId::DrumsRest;
    return AsanovSound::VcaGroupId::None;
}

DrumFixContainerAudioProcessor::~DrumFixContainerAudioProcessor()
{
    historyManager.unbind();
    apvts.state.removeListener(this);
    *aliveToken = false;
    auto vcaGrp = slotToVcaGroup(activeSlot.load(std::memory_order_relaxed));
    if (vcaGrp != AsanovSound::VcaGroupId::None)
        AsanovSound::InterPluginGlobalHub::getInstance().unregisterVcaInstance(vcaGrp);

    cancelPendingUpdate();
    AsanovSound::InterPluginOfflineScanner::getInstance().unregisterClient(this);
    AsanovSound::InterPluginPhaseHub::getInstance().unregisterClient(this);
    InstanceRegistry::getInstance().unregisterInstance(this);

    AsanovSound::InterPluginGlobalHub::getInstance().unregisterPluginInstance(globalHubInstanceId);
    if (isRegisteredAsKick)
    {
        AsanovSound::InterPluginKickBus::getInstance().unregisterKick();
        isRegisteredAsKick = false;
    }

    if (isRegisteredAsTom)
    {
        AsanovSound::InterPluginLearnHub::getInstance().unregisterTomInstance();
        isRegisteredAsTom = false;
    }

    if (isRegisteredAsSnare)
    {
        AsanovSound::InterPluginSnareBus::getInstance().unregisterSnare();
        isRegisteredAsSnare = false;
    }

    apvts.removeParameterListener("active_plugin", this);
    apvts.removeParameterListener("input_trim_db", this);
    apvts.removeParameterListener("master_bypass", this);

    if (kickProcessor)    kickProcessor->getAPVTS().state.removeListener(this);
    if (snareProcessor)   snareProcessor->getAPVTS().state.removeListener(this);
    if (hatProcessor)     hatProcessor->getAPVTS().state.removeListener(this);
    if (overProcessor)    overProcessor->getAPVTS().state.removeListener(this);
    if (roomProcessor)    roomProcessor->getAPVTS().state.removeListener(this);
    if (tomProcessor)     tomProcessor->getAPVTS().state.removeListener(this);
    if (drumBusProcessor) drumBusProcessor->getAPVTS().state.removeListener(this);
}

void DrumFixContainerAudioProcessor::updateTrackProperties(const TrackProperties& properties)
{
    if (properties.name.isNotEmpty())
    {
        currentTrackName = properties.name;
        AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceTrackName(globalHubInstanceId, currentTrackName);

        if (!hasManualModuleSelection.load(std::memory_order_relaxed) &&
            !isTrackConfigured.load(std::memory_order_relaxed) &&
            !hasAutoRoutedOnce.load(std::memory_order_relaxed))
        {
            auto route = AsanovSound::TrackNameAutoRouter::detectDrumSlot(properties.name);
            if (route.matched)
            {
                hasAutoRoutedOnce.store(true, std::memory_order_relaxed);
                isAutoRoutingInProgress.store(true, std::memory_order_relaxed);

                auto applyAutoRoute = [this, route, trackName = properties.name]()
                {
                    setActiveSlot(route.targetSlot, true);
                    if (route.targetSlot == 4 && route.targetCymbal >= 0)
                    {
                        if (overProcessor)
                        {
                            if (auto* param = overProcessor->getAPVTS().getParameter("cymbals_mode_index"))
                                param->setValueNotifyingHost(param->convertTo0to1((float)route.targetCymbal));
                        }
                    }

                    setConfigured(true);
                    lastAutoRoutedTrackName = trackName;
                    autoRoutedModuleNameRus = route.moduleNameRus;
                    autoRoutedModuleNameEng = route.moduleNameEng;
                    autoRoutedTimestampMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);

                    isAutoRoutingInProgress.store(false, std::memory_order_relaxed);
                };

                if (juce::MessageManager::getInstance()->isThisTheMessageThread())
                {
                    applyAutoRoute();
                }
                else
                {
                    auto alive = this->aliveToken;
                    juce::MessageManager::callAsync([alive, applyAutoRoute]()
                    {
                        if (*alive) applyAutoRoute();
                    });
                }
            }
        }
    }
}

void DrumFixContainerAudioProcessor::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (!historyManager.isCurrentlyRestoring() && !isRestoringHostState.load(std::memory_order_acquire))
        historyManager.markDirty();

    if (parameterID == "active_plugin")
    {
        int slot = juce::jlimit(0, 6, (int)std::round(newValue));
        if (slot != activeSlot.load(std::memory_order_relaxed))
        {
            setActiveSlot(slot, false);
        }
    }
    else if (parameterID == "input_trim_db")
    {
        currentTrimDb.store(newValue, std::memory_order_relaxed);
        int slot = activeSlot.load(std::memory_order_relaxed);
        if (slot >= 0 && slot < 7)
            slotTrimDb[(size_t)slot] = newValue;
    }
}

bool DrumFixContainerAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainIn  = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (mainIn != juce::AudioChannelSet::mono() && mainIn != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void DrumFixContainerAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 8000.0 ? sampleRate : 44100.0;
    currentSamplesPerBlock = samplesPerBlock > 0 ? samplesPerBlock : 512;
    isPrepared = true;

    stereoScratchBuffer.setSize(2, std::max(1024, currentSamplesPerBlock));

    std::fill(historyL.begin(), historyL.end(), 0.0f);
    std::fill(historyR.begin(), historyR.end(), 0.0f);
    historyWritePos.store(0, std::memory_order_relaxed);

    // Preserve calibrated input trim across DAW bypass toggles and looped playback restarts
    int slot = activeSlot.load(std::memory_order_relaxed);
    float trimToUse = 0.0f;
    if (slot >= 0 && slot < 7 && std::abs(slotTrimDb[(size_t)slot]) > 0.001f)
    {
        trimToUse = slotTrimDb[(size_t)slot];
    }
    else if (std::abs(currentTrimDb.load(std::memory_order_relaxed)) > 0.001f)
    {
        trimToUse = currentTrimDb.load(std::memory_order_relaxed);
        if (slot >= 0 && slot < 7)
            slotTrimDb[(size_t)slot] = trimToUse;
    }
    else
    {
        trimToUse = apvts.getRawParameterValue("input_trim_db")->load();
        if (slot >= 0 && slot < 7)
            slotTrimDb[(size_t)slot] = trimToUse;
    }

    currentTrimDb.store(trimToUse, std::memory_order_relaxed);
    inputTrimSmoothed.reset(currentSampleRate, 0.05);
    inputTrimSmoothed.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(trimToUse));

    setupDetectorFilters(currentSampleRate);

    tomsGroupTrimSmoothed.reset(currentSampleRate, 0.05);
    tomsGroupTrimSmoothed.setCurrentAndTargetValue(1.0f);
    vcaGainSmoothed.reset(currentSampleRate, 0.020);
    vcaGainSmoothed.setCurrentAndTargetValue(1.0f);
    auto initVcaGrp = slotToVcaGroup(activeSlot.load(std::memory_order_relaxed));
    if (initVcaGrp != AsanovSound::VcaGroupId::None)
        AsanovSound::InterPluginGlobalHub::getInstance().registerVcaInstance(initVcaGrp);

    updateKickRegistration();
    updateTomRegistration();
    updateSnareRegistration();

    // Prepare Hidden PhaseAlign Engine and capture buffer
    hiddenPhaseAlignEngine.prepare(currentSampleRate, currentSamplesPerBlock, 2);
    phaseCaptureRingBuffer.setSize(1, (int)(currentSampleRate * 3.0), false, false, true);
    phaseCaptureRingBuffer.clear();
    phaseCaptureWritePos.store(0, std::memory_order_relaxed);
    totalCapturedPhaseSamples.store(0, std::memory_order_relaxed);
    AsanovSound::InterPluginPhaseHub::getInstance().registerClient(this);

    // Prepare ALL 7 sub-processors upfront so real-time audio threads never hit uninitialized DSP
    for (int i = 0; i < 7; ++i)
    {
        if (auto* proc = getSubProcessor(i))
            proc->prepareToPlay(currentSampleRate, currentSamplesPerBlock);
    }
}

void DrumFixContainerAudioProcessor::releaseResources()
{
    hiddenPhaseAlignEngine.reset();
    AsanovSound::InterPluginPhaseHub::getInstance().unregisterClient(this);

    for (int i = 0; i < 7; ++i)
    {
        if (auto* proc = getSubProcessor(i))
            proc->releaseResources();
    }
}

float DrumFixContainerAudioProcessor::getTargetPeakDb(int slot) noexcept
{
    switch (slot)
    {
        case 0: return -10.0f; // KICK
        case 1: return -9.0f;  // SNARE
        case 2: return -10.0f; // TOMS
        case 3: return -14.0f; // HI-HAT
        case 4: return -12.0f; // OVERHEADS
        case 5: return -14.0f; // ROOM
        case 6: return -7.0f;  // DRUM BUS
        default: return -10.0f;
    }
}

void DrumFixContainerAudioProcessor::setupDetectorFilters(double sampleRate)
{
    // KICK: Dual-band 45-80 Hz sub + 3.5 kHz click (rejects snare bleed)
    kickSubBP_L.setBandPass(sampleRate, 60.0f, 1.0f);
    kickSubBP_R.setBandPass(sampleRate, 60.0f, 1.0f);
    kickClickBP_L.setBandPass(sampleRate, 3500.0f, 1.5f);
    kickClickBP_R.setBandPass(sampleRate, 3500.0f, 1.5f);

    // SNARE: Body 180-300 Hz + wire slap 3.5-5.5 kHz (rejects hi-hat)
    snareBodyBP_L.setBandPass(sampleRate, 230.0f, 1.2f);
    snareBodyBP_R.setBandPass(sampleRate, 230.0f, 1.2f);
    snareWireBP_L.setBandPass(sampleRate, 4500.0f, 1.5f);
    snareWireBP_R.setBandPass(sampleRate, 4500.0f, 1.5f);

    // TOMS: Shell fundamental 80-200 Hz (rejects cymbals)
    tomShellBP_L.setBandPass(sampleRate, 130.0f, 0.8f);
    tomShellBP_R.setBandPass(sampleRate, 130.0f, 0.8f);

    // HI-HAT: Transient 4-12 kHz (rejects snare body)
    hatBP_L.setBandPass(sampleRate, 7000.0f, 0.8f);
    hatBP_R.setBandPass(sampleRate, 7000.0f, 0.8f);

    // OVERHEADS: Cymbals with 400 Hz HPF
    overHP_L.setHighPass(sampleRate, 400.0f, 0.7071f);
    overHP_R.setHighPass(sampleRate, 400.0f, 0.7071f);

    // ROOM: HPF 30 Hz
    roomHP_L.setHighPass(sampleRate, 30.0f, 0.7071f);
    roomHP_R.setHighPass(sampleRate, 30.0f, 0.7071f);
}

void DrumFixContainerAudioProcessor::resetDetectorFilters()
{
    kickSubBP_L.reset();
    kickSubBP_R.reset();
    kickClickBP_L.reset();
    kickClickBP_R.reset();
    snareBodyBP_L.reset();
    snareBodyBP_R.reset();
    snareWireBP_L.reset();
    snareWireBP_R.reset();
    tomShellBP_L.reset();
    tomShellBP_R.reset();
    hatBP_L.reset();
    hatBP_R.reset();
    overHP_L.reset();
    overHP_R.reset();
    roomHP_L.reset();
    roomHP_R.reset();
}

float DrumFixContainerAudioProcessor::analyzeInputSample(int slot, float inL, float inR)
{
    switch (slot)
    {
        case 0: // KICK
        {
            float yL = kickSubBP_L.process(inL) + kickClickBP_L.process(inL);
            float yR = kickSubBP_R.process(inR) + kickClickBP_R.process(inR);
            return std::max(std::abs(yL), std::abs(yR));
        }
        case 1: // SNARE
        {
            float yL = snareBodyBP_L.process(inL) + snareWireBP_L.process(inL);
            float yR = snareBodyBP_R.process(inR) + snareWireBP_R.process(inR);
            return std::max(std::abs(yL), std::abs(yR));
        }
        case 2: // TOMS
        {
            float yL = tomShellBP_L.process(inL);
            float yR = tomShellBP_R.process(inR);
            return std::max(std::abs(yL), std::abs(yR));
        }
        case 3: // HI-HAT
        {
            float yL = hatBP_L.process(inL);
            float yR = hatBP_R.process(inR);
            return std::max(std::abs(yL), std::abs(yR));
        }
        case 4: // OVERHEADS
        {
            float yL = overHP_L.process(inL);
            float yR = overHP_R.process(inR);
            return std::max(std::abs(yL), std::abs(yR));
        }
        case 5: // ROOM
        {
            float yL = roomHP_L.process(inL);
            float yR = roomHP_R.process(inR);
            return std::max(std::abs(yL), std::abs(yR));
        }
        case 6: // DRUM BUS
        default:
        {
            return std::max(std::abs(inL), std::abs(inR));
        }
    }
}

void DrumFixContainerAudioProcessor::setCalibratedTrimDb(float deltaDb)
{
    currentTrimDb.store(deltaDb, std::memory_order_relaxed);
    inputTrimSmoothed.setTargetValue(juce::Decibels::decibelsToGain(deltaDb));

    int slot = activeSlot.load(std::memory_order_relaxed);
    if (slot >= 0 && slot < 7)
        slotTrimDb[(size_t)slot] = deltaDb;

    if (auto* param = apvts.getParameter("input_trim_db"))
    {
        param->setValue(param->convertTo0to1(deltaDb));
    }

    pendingTrimToNotifyHost.store(deltaDb, std::memory_order_relaxed);
    hasPendingTrimToNotify.store(true, std::memory_order_release);
    triggerAsyncUpdate();
}

void DrumFixContainerAudioProcessor::handleAsyncUpdate()
{
    if (hasPendingTrimToNotify.exchange(false, std::memory_order_acq_rel))
    {
        float trim = pendingTrimToNotifyHost.load(std::memory_order_relaxed);
        if (auto* param = apvts.getParameter("input_trim_db"))
            param->setValueNotifyingHost(param->convertTo0to1(trim));
    }
}

void DrumFixContainerAudioProcessor::ensureSubProcessorExists(int slotIndex)
{
    if (slotIndex < 0 || slotIndex >= 7)
        return;

    auto* proc = getSubProcessor(slotIndex);
    if (proc != nullptr)
    {
        if (isPrepared)
            proc->prepareToPlay(currentSampleRate, currentSamplesPerBlock);

        if (subPluginStates[(size_t)slotIndex].getSize() > 0)
        {
            proc->setStateInformation(subPluginStates[(size_t)slotIndex].getData(),
                                      (int)subPluginStates[(size_t)slotIndex].getSize());
        }
    }
}

void DrumFixContainerAudioProcessor::setActiveSlot(int slotIndex, bool notifyHost)
{
    if (slotIndex < 0 || slotIndex >= 7)
        return;

    if (notifyHost && !historyManager.isCurrentlyRestoring() && !isRestoringHostState.load(std::memory_order_acquire))
        historyManager.flushPendingChange();

    int oldSlot = activeSlot.load(std::memory_order_relaxed);
    if (oldSlot != slotIndex)
    {
        auto oldVcaGrp = slotToVcaGroup(oldSlot);
        auto newVcaGrp = slotToVcaGroup(slotIndex);
        if (oldVcaGrp != newVcaGrp)
        {
            if (oldVcaGrp != AsanovSound::VcaGroupId::None)
                AsanovSound::InterPluginGlobalHub::getInstance().unregisterVcaInstance(oldVcaGrp);
            if (newVcaGrp != AsanovSound::VcaGroupId::None)
                AsanovSound::InterPluginGlobalHub::getInstance().registerVcaInstance(newVcaGrp);
        }
    }

    {
        // Thread-safe atomic switch: lock out audio thread during transition
        juce::SpinLock::ScopedLockType lock(slotLock);

        // Cache previous slot's trim
        slotTrimDb[(size_t)oldSlot] = currentTrimDb.load(std::memory_order_relaxed);

        activeSlot.store(slotIndex, std::memory_order_release);
        resetEmbeddedPhase();

        // Load new slot's trim
        float newTrim = slotTrimDb[(size_t)slotIndex];
        currentTrimDb.store(newTrim, std::memory_order_relaxed);
        inputTrimSmoothed.setTargetValue(juce::Decibels::decibelsToGain(newTrim));

        if (auto* trimParam = apvts.getParameter("input_trim_db"))
        {
            float normVal = trimParam->convertTo0to1(newTrim);
            if (notifyHost)
                trimParam->setValueNotifyingHost(normVal);
            else
                trimParam->setValue(normVal);
        }
    }

    if (auto* param = apvts.getParameter("active_plugin"))
    {
        float normVal = param->convertTo0to1((float)slotIndex);
        if (notifyHost)
            param->setValueNotifyingHost(normVal);
        else
            param->setValue(normVal);
    }

    updateKickRegistration();
    updateTomRegistration();
    updateSnareRegistration();

    AsanovSound::InterPluginGlobalHub::getInstance().updateHealthStatus(
        globalHubInstanceId,
        hasMonoRoutingError.load(std::memory_order_relaxed),
        hasInputOverload.load(std::memory_order_relaxed),
        slotIndex,
        false,
        isTrackCalibrated.load(std::memory_order_relaxed));
}

void DrumFixContainerAudioProcessor::updateKickRegistration()
{
    bool shouldBeRegistered = (activeSlot.load(std::memory_order_relaxed) == 0 /* Kick */);
    if (shouldBeRegistered && !isRegisteredAsKick)
    {
        AsanovSound::InterPluginKickBus::getInstance().registerKickActive();
        isRegisteredAsKick = true;
    }
    else if (!shouldBeRegistered && isRegisteredAsKick)
    {
        AsanovSound::InterPluginKickBus::getInstance().unregisterKick();
        isRegisteredAsKick = false;
    }
}

void DrumFixContainerAudioProcessor::updateTomRegistration()
{
    bool shouldBeRegistered = isPrepared && (activeSlot.load(std::memory_order_relaxed) == 2 /* Toms */);
    if (shouldBeRegistered && !isRegisteredAsTom)
    {
        AsanovSound::InterPluginLearnHub::getInstance().registerTomInstance();
        isRegisteredAsTom = true;
    }
    else if (!shouldBeRegistered && isRegisteredAsTom)
    {
        AsanovSound::InterPluginLearnHub::getInstance().unregisterTomInstance();
        isRegisteredAsTom = false;
    }
}

void DrumFixContainerAudioProcessor::updateSnareRegistration()
{
    bool shouldBeRegistered = (activeSlot.load(std::memory_order_relaxed) == 1 /* Snare */);
    if (shouldBeRegistered && !isRegisteredAsSnare)
    {
        AsanovSound::InterPluginSnareBus::getInstance().registerSnareActive();
        isRegisteredAsSnare = true;
    }
    else if (!shouldBeRegistered && isRegisteredAsSnare)
    {
        AsanovSound::InterPluginSnareBus::getInstance().unregisterSnare();
        isRegisteredAsSnare = false;
    }
}

juce::AudioProcessor* DrumFixContainerAudioProcessor::getSubProcessor(int slotIndex)
{
    switch (slotIndex)
    {
        case 0: return kickProcessor.get();
        case 1: return snareProcessor.get();
        case 2: return tomProcessor.get();
        case 3: return hatProcessor.get();
        case 4: return overProcessor.get();
        case 5: return roomProcessor.get();
        case 6: return drumBusProcessor.get();
        default: return nullptr;
    }
}

juce::AudioProcessor* DrumFixContainerAudioProcessor::getActiveSubProcessor()
{
    int slot = activeSlot.load(std::memory_order_relaxed);
    return getSubProcessor(slot);
}

void DrumFixContainerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    if (auto* mem = AsanovSound::InterPluginOfflineScanner::getInstance().getSharedMemory())
    {
        if (mem->state == static_cast<int>(AsanovSound::OfflineScannerState::Scanning))
            AsanovSound::InterPluginOfflineScanner::getInstance().checkAndPerformScanIfNeeded();
    }

    juce::SpinLock::ScopedTryLockType lock(slotLock);
    if (!lock.isLocked())
    {
        // Active slot switch is taking place: clear buffer cleanly to avoid accessing halfway-state
        buffer.clear();
        return;
    }

    const bool masterBypass = apvts.getRawParameterValue("master_bypass")->load() > 0.5f;
    if (masterBypass)
        return;

    int slot = activeSlot.load(std::memory_order_acquire);

    // Check mono output routing error & input overload
    const bool requiresStereo = (slot == 2 || slot == 4 || slot == 5 || slot == 6);
    hasMonoRoutingError.store(requiresStereo && (getTotalNumOutputChannels() < 2), std::memory_order_relaxed);

    const int numSamplesCheck = buffer.getNumSamples();
    const int numChannelsCheck = buffer.getNumChannels();
    if (numSamplesCheck > 0 && numChannelsCheck > 0)
    {
        float inMag = buffer.getMagnitude(0, 0, numSamplesCheck);
        if (numChannelsCheck > 1) inMag = std::max(inMag, buffer.getMagnitude(1, 0, numSamplesCheck));
        if (inMag > 0.94406f) // -0.5 dBFS
        {
            hasInputOverload.store(true, std::memory_order_relaxed);
            inputOverloadHoldSamples = (int)(getSampleRate() * 1.5);
        }
        else if (inputOverloadHoldSamples > 0)
        {
            inputOverloadHoldSamples -= numSamplesCheck;
            if (inputOverloadHoldSamples <= 0)
            {
                inputOverloadHoldSamples = 0;
                hasInputOverload.store(false, std::memory_order_relaxed);
            }
        }
    }

    if (++globalHubHeartbeatCounter >= 64)
    {
        globalHubHeartbeatCounter = 0;
        AsanovSound::InterPluginGlobalHub::getInstance().updateHealthStatus(
            globalHubInstanceId,
            hasMonoRoutingError.load(std::memory_order_relaxed),
            hasInputOverload.load(std::memory_order_relaxed),
            slot,
            false,
            isTrackCalibrated.load(std::memory_order_relaxed));
    }

    auto* subProc = getSubProcessor(slot);
    if (subProc == nullptr)
        return;

    auto* hostPlayHead = getPlayHead();
    if (hostPlayHead != nullptr)
        subProc->setPlayHead(hostPlayHead);

    const int totalNumIns  = getTotalNumInputChannels();
    const int totalNumOuts = getTotalNumOutputChannels();
    const int numChannels  = buffer.getNumChannels();
    const int numSamples   = buffer.getNumSamples();
    if (numSamples <= 0 || numChannels <= 0)
        return;

    // 0. Protection against host NaN / Inf
    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* chData = buffer.getWritePointer(ch);
        for (int i = 0; i < numSamples; ++i)
        {
            if (std::isnan(chData[i]) || std::isinf(chData[i]))
                chData[i] = 0.0f;
        }
    }

    // 0b. Mono-In / Uninitialized Channel Handling:
    // If the host provides only 1 input channel (totalNumIns == 1) or when a mono drum track (Kick, Snare, Toms)
    // has a dead/silent right channel, Channel 1 has no input from host (or contains uninitialized output buffer memory).
    // Duplicate Channel 0 to Channel 1 so all downstream stereo DSP, meters, and analysis receive clean, identical audio!
    if (numChannels >= 2)
    {
        const bool isMonoInput = (totalNumIns == 1);
        const bool isMonoDrumWithDeadRight = (buffer.getMagnitude(1, 0, numSamples) < 1e-7f && buffer.getMagnitude(0, 0, numSamples) > 1e-4f);

        if (isMonoInput || isMonoDrumWithDeadRight)
        {
            buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
        }

        // Clear any higher channels beyond stereo that host might allocate
        for (int ch = std::max(2, totalNumIns); ch < numChannels; ++ch)
            buffer.clear(ch, 0, numSamples);
    }

    // 0c. Phase Capture Window (strictly before any phase shift or processing for idempotent analysis)
    {
        const int capSize = phaseCaptureRingBuffer.getNumSamples();
        if (capSize > 0)
        {
            const float* inL = buffer.getReadPointer(0);
            const float* inR = (numChannels > 1) ? buffer.getReadPointer(1) : inL;
            int wPos = phaseCaptureWritePos.load(std::memory_order_relaxed);
            for (int i = 0; i < numSamples; ++i)
            {
                phaseCaptureRingBuffer.setSample(0, (wPos + i) % capSize, 0.5f * (inL[i] + inR[i]));
            }
            phaseCaptureWritePos.store((wPos + numSamples) % capSize, std::memory_order_relaxed);
            int tot = totalCapturedPhaseSamples.load(std::memory_order_relaxed);
            if (tot < capSize)
                totalCapturedPhaseSamples.store(std::min(capSize, tot + numSamples), std::memory_order_relaxed);
        }
    }

    // 0d. Hidden PhaseAlign Engine (Zero-UI DSP: phase delay and polarity inversion strictly before input trim & DSP)
    const bool isPhaseBypassedSlot = (slot == 6) || (slot == 5 && roomProcessor && roomProcessor->getRoomSource() == 1);
    if (!isPhaseBypassedSlot && !phaseBypassedByExternal.load(std::memory_order_relaxed))
    {
        hiddenPhaseAlignEngine.process(buffer);
    }

    // Record incoming audio into rolling history ring buffer for zero-playback offline analysis
    {
        int writePos = historyWritePos.load(std::memory_order_relaxed);
        const float* inL = buffer.getReadPointer(0);
        const float* inR = (numChannels > 1) ? buffer.getReadPointer(1) : inL;
        for (int i = 0; i < numSamples; ++i)
        {
            int idx = (writePos + i) % HistoryLength;
            historyL[(size_t)idx] = inL[i];
            historyR[(size_t)idx] = inR[i];
        }
        historyWritePos.store((writePos + numSamples) % HistoryLength, std::memory_order_relaxed);
    }

    // 1. Playback detection & InterPluginLearnHub report
    bool isPlaying = false;
    if (hostPlayHead != nullptr)
    {
        if (auto posOpt = hostPlayHead->getPosition())
            isPlaying = posOpt->getIsPlaying();
    }
    if (!isPlaying && (buffer.getMagnitude(0, numSamples) > 0.001f))
        isPlaying = true;

    auto& learnHub = AsanovSound::InterPluginLearnHub::getInstance();
    learnHub.reportPlayback(isPlaying);

    const auto learnState = learnHub.getState();
    const uint32_t currentEpoch = learnHub.getSessionEpoch();

    // 2. Global Learn Session State Machine for this instance
    if (learnState == AsanovSound::LearnState::Listening)
    {
        if (activeSessionEpoch != currentEpoch)
        {
            activeSessionEpoch = currentEpoch;
            isAnalyzingSession = true;
            analyzedSamples = 0;
            sessionMaxPeak = 0.0f;
            sessionSumSq = 0.0;
            resetDetectorFilters();
        }

        if (isAnalyzingSession && isPlaying)
        {
            const float* chL = buffer.getReadPointer(0);
            const float* chR = (numChannels > 1) ? buffer.getReadPointer(1) : chL;

            for (int i = 0; i < numSamples; ++i)
            {
                float peakSample = analyzeInputSample(slot, chL[i], chR[i]);
                sessionMaxPeak = std::max(sessionMaxPeak, peakSample);
                if (slot == 5) // ROOM RMS
                    sessionSumSq += (double)(chL[i] * chL[i] + chR[i] * chR[i]);
            }
            analyzedSamples += numSamples;
        }
    }
    else if (learnState == AsanovSound::LearnState::Calibrated || learnState == AsanovSound::LearnState::Idle)
    {
        if (isAnalyzingSession)
        {
            isAnalyzingSession = false;

            float detectedPeakDb = -100.0f;
            if (slot == 5 && analyzedSamples > 0)
            {
                float rms = std::sqrt((float)(sessionSumSq / (double)(analyzedSamples * 2)));
                float rmsDb = (rms > 0.0001f) ? juce::Decibels::gainToDecibels(rms) : -100.0f;
                float peakDb = (sessionMaxPeak > 0.0001f) ? juce::Decibels::gainToDecibels(sessionMaxPeak) : -100.0f;
                detectedPeakDb = std::max(rmsDb, peakDb);
            }
            else if (sessionMaxPeak > 0.0001f)
            {
                detectedPeakDb = juce::Decibels::gainToDecibels(sessionMaxPeak);
            }

            if (detectedPeakDb > -60.0f)
            {
                float targetDb = getTargetPeakDb(slot);
                float deltaDb = std::clamp(targetDb - detectedPeakDb, -18.0f, +18.0f);
                setCalibratedTrimDb(deltaDb);
            }
        }
    }

    // 3. Input Gain Stage (at the VERY START of audio processing, strictly before any gates/compressors)
    float currentTrim = currentTrimDb.load(std::memory_order_relaxed);
    inputTrimSmoothed.setTargetValue(juce::Decibels::decibelsToGain(currentTrim));
    inputTrimSmoothed.applyGain(buffer, numSamples);

    // 4. Sub-processor DSP routing
    if (numChannels == 1)
    {
        // Host track is Mono in / Mono out: expand to stereo, run active sub-plugin, collapse back to Mono
        if (stereoScratchBuffer.getNumSamples() < numSamples)
            stereoScratchBuffer.setSize(2, numSamples, false, false, true);

        stereoScratchBuffer.copyFrom(0, 0, buffer, 0, 0, numSamples);
        stereoScratchBuffer.copyFrom(1, 0, buffer, 0, 0, numSamples);

        subProc->processBlock(stereoScratchBuffer, midiMessages);

        const float* l = stereoScratchBuffer.getReadPointer(0);
        const float* r = stereoScratchBuffer.getReadPointer(1);
        float* dest = buffer.getWritePointer(0);
        for (int i = 0; i < numSamples; ++i)
            dest[i] = 0.5f * (l[i] + r[i]);
    }
    else
    {
        // Host track is Stereo (or expanded from Mono in step 0b): process directly
        subProc->processBlock(buffer, midiMessages);
    }

    // 4b. Group Damping for TOMS multi-tracking (Toms Instance Balancer)
    if (slot == 2) // TOMS
    {
        int tomsCount = AsanovSound::InterPluginLearnHub::getInstance().getActiveTomsCount();
        float groupDampingDb = 0.0f;
        if (tomsCount > 1)
        {
            groupDampingDb = -10.0f * std::log10(static_cast<float>(tomsCount));
        }
        tomsGroupTrimSmoothed.setTargetValue(juce::Decibels::decibelsToGain(groupDampingDb));
        tomsGroupTrimSmoothed.applyGain(buffer, numSamples);
        if (numChannels == 1)
            tomsGroupTrimSmoothed.applyGain(stereoScratchBuffer, numSamples);
    }

    // 4c. Snapshot Balancer Hit Energy Accumulation
    if (AsanovSound::SnapshotBalanceManager::getInstance().isMeasuring())
    {
        const float* l = (numChannels == 1) ? stereoScratchBuffer.getReadPointer(0) : buffer.getReadPointer(0);
        const float* r = (numChannels == 1) ? stereoScratchBuffer.getReadPointer(1) : ((buffer.getNumChannels() > 1) ? buffer.getReadPointer(1) : l);
        hitDetector.processBlock(l, r, numSamples, currentSampleRate);
    }

    // 5. Inter-Plugin Drum Summing Bus (Senders: Kick, Snare, Toms, Hat, Overheads)
    // Strictly forbidden for ROOM (slot 5) and DRUM BUS (slot 6) to prevent feedback loops.
    float sendGain = 0.0f;
    switch (slot)
    {
        case 0: sendGain = 0.80f; break; // KICK (80%)
        case 1: sendGain = 1.00f; break; // SNARE (100%)
        case 2: sendGain = 0.90f; break; // TOMS (90%)
        case 3: sendGain = 0.35f; break; // HI-HAT (35%)
        case 4: sendGain = 0.35f; break; // OVERHEADS (35%)
        default: sendGain = 0.0f; break; // ROOM (5) and DRUM BUS (6) NEVER send!
    }

    if (sendGain > 0.0f && isPlaying)
    {
        const float* sendL = (numChannels == 1) ? stereoScratchBuffer.getReadPointer(0) : buffer.getReadPointer(0);
        const float* sendR = (numChannels == 1) ? stereoScratchBuffer.getReadPointer(1) : ((buffer.getNumChannels() > 1) ? buffer.getReadPointer(1) : sendL);

        AsanovSound::InterPluginDrumBus::getInstance().pushSlotAudioBlock(slot, sendL, sendR, numSamples, sendGain);

        if (slot == 1) // SNARE Inter-Plugin Sidechain to GuitarFIX
        {
            float peak = 0.0f;
            for (int i = 0; i < numSamples; ++i)
            {
                float m = std::max(std::abs(sendL[i]), std::abs(sendR[i]));
                if (m > peak) peak = m;
            }
            bool hit = (peak > 0.03162f);
            AsanovSound::InterPluginSnareBus::getInstance().pushSnareAudioBlock(sendL, numSamples, hit, peak);
        }

        // 5b. Inter-Plugin Reverb Bus (Senders to MasterFIX Plate Reverb)
        // KICK: strictly blocked (0.0)
        // SNARE: 0.67 (-3.5 dB) -> SnareReverbBus (Long Plate, balanced against Vocal/Guitar)
        // TOMS: 0.75 (-2.5 dB) -> ShortReverbBus (Short Plate)
        // HI-HAT & OVERHEADS: 0.25 (-12 dB) -> ShortReverbBus (Short Plate)
        // Solo-Safe: tracks post-fader VCA trim & explicit [M] mute, stays active during MasterFIX REVERB SOLO
        auto vcaGrpPre = slotToVcaGroup(slot);
        auto& revBus = AsanovSound::InterPluginReverbBus::getInstance();
        const float preVcaDb = (vcaGrpPre != AsanovSound::VcaGroupId::None)
            ? revBus.getGroupSendGainDb(static_cast<int>(vcaGrpPre)) : 0.0f;
        if (preVcaDb > -60.0f)
        {
            float vcaMult = juce::Decibels::decibelsToGain(preVcaDb);
            if (slot == 1) // SNARE
            {
                revBus.pushSnareBus(sendL, sendR, numSamples, 0.67f * vcaMult);
            }
            else if (slot == 2) // TOMS
            {
                revBus.pushTomsBus(sendL, sendR, numSamples, 0.75f * vcaMult);
            }
            else if (slot == 3) // HI-HAT
            {
                revBus.pushHatBus(sendL, sendR, numSamples, 0.25f * vcaMult);
            }
            else if (slot == 4) // OVERHEADS
            {
                revBus.pushOverheadsBus(sendL, sendR, numSamples, 0.25f * vcaMult);
            }
        }
    }

    // 6. MasterFIX Smart VCA Group Trim Offset & Telemetry
    auto vcaGrp = slotToVcaGroup(slot);
    if (vcaGrp != AsanovSound::VcaGroupId::None)
    {
        if (AsanovSound::InterPluginGlobalHub::getInstance().isAutoBalanceCapturing())
        {
            const float rmsL = (numChannels > 0) ? buffer.getRMSLevel(0, 0, numSamples) : 0.0f;
            const float rmsR = (numChannels > 1) ? buffer.getRMSLevel(1, 0, numSamples) : rmsL;
            const float meanSquare = (rmsL * rmsL + rmsR * rmsR) * 0.5f;
            AsanovSound::InterPluginGlobalHub::getInstance().contributePreVcaRmsPower(vcaGrp, meanSquare);
        }

        const float vcaDb = AsanovSound::InterPluginGlobalHub::getInstance().getGroupVcaGainDb(vcaGrp);
        if (vcaDb <= -60.0f)
        {
            buffer.clear();
            vcaGainSmoothed.setCurrentAndTargetValue(0.0f);
        }
        else
        {
            vcaGainSmoothed.setTargetValue(juce::Decibels::decibelsToGain(vcaDb));
            vcaGainSmoothed.applyGain(buffer, numSamples);
        }

        const float outPeak = buffer.getMagnitude(0, numSamples);
        AsanovSound::InterPluginGlobalHub::getInstance().updateGroupHeartbeatAndPeak(vcaGrp, outPeak);
    }

    // 7. Safety Soft-Clipper (-2.5 dBFS knee to -1.0 dBFS True-Peak ceiling: 0.8912509f)
    constexpr float ceiling = 0.8912509f; // -1.0 dBFS
    constexpr float knee    = 0.7498942f; // -2.5 dBFS
    constexpr float range   = ceiling - knee;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
    {
        float* data = buffer.getWritePointer(ch);
        for (int i = 0; i < numSamples; ++i)
        {
            float x = data[i];
            if (!std::isfinite(x)) { data[i] = 0.0f; continue; }
            const float absX = std::abs(x);
            if (absX > knee)
            {
                const float compressed = knee + range * std::tanh((absX - knee) / range);
                data[i] = std::copysign(std::min(ceiling, compressed), x);
            }
        }
    }
}

void DrumFixContainerAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    int currentActive = activeSlot.load(std::memory_order_relaxed);

    // Update state cache for all instantiated sub-plugins
    for (int i = 0; i < 7; ++i)
    {
        if (auto* p = getSubProcessor(i))
            p->getStateInformation(subPluginStates[(size_t)i]);
    }

    juce::XmlElement xml("DRUMFIX_CONTAINER");
    xml.setAttribute("activeSlot", currentActive);
    xml.setAttribute("isConfigured", isTrackConfigured.load(std::memory_order_relaxed));
    xml.setAttribute("inputTrimDb", (double)currentTrimDb.load(std::memory_order_relaxed));
    xml.setAttribute("currentPresetIndex", currentPresetIndex.load(std::memory_order_relaxed));
    xml.setAttribute("isUserModified", isUserModified.load(std::memory_order_relaxed));
    xml.setAttribute("hasManualModuleSelection", hasManualModuleSelection.load(std::memory_order_relaxed));
    xml.setAttribute("hasAutoRoutedOnce", hasAutoRoutedOnce.load(std::memory_order_relaxed));
    if (currentPresetName.isNotEmpty())
        xml.setAttribute("currentPresetName", currentPresetName);

    xml.setAttribute("hasPhaseBeenSynced", hasPhaseBeenSynced.load(std::memory_order_relaxed));
    xml.setAttribute("embeddedPhaseDelayMs", (double)embeddedPhaseDelayMs.load(std::memory_order_relaxed));
    xml.setAttribute("embeddedPhaseInvert", embeddedPhaseInvert.load(std::memory_order_relaxed));
    xml.setAttribute("phaseBypassedByExternal", phaseBypassedByExternal.load(std::memory_order_relaxed));

    bool isByp = false;
    if (auto* bpRaw = apvts.getRawParameterValue("master_bypass"))
        isByp = bpRaw->load(std::memory_order_relaxed) > 0.5f;
    xml.setAttribute("masterBypass", isByp);

    for (int i = 0; i < 7; ++i)
    {
        xml.setAttribute("slotTrimDb_" + juce::String(i), (double)slotTrimDb[(size_t)i]);
        xml.setAttribute("activeTab_" + juce::String(i), activeTabPerSlot[(size_t)i]);
    }

    const char* tagNames[7] = {
        "KICK_STATE", "SNARE_STATE", "TOM_STATE", "HAT_STATE",
        "OVER_STATE", "ROOM_STATE", "DRUMBUS_STATE"
    };

    for (int i = 0; i < 7; ++i)
    {
        if (subPluginStates[(size_t)i].getSize() > 0)
        {
            auto* child = xml.createNewChildElement(tagNames[i]);
            child->addTextElement(subPluginStates[(size_t)i].toBase64Encoding());
        }
    }

    const char* customTags[7] = {
        "CUSTOM_KICK_STATE", "CUSTOM_SNARE_STATE", "CUSTOM_TOM_STATE", "CUSTOM_HAT_STATE",
        "CUSTOM_OVER_STATE", "CUSTOM_ROOM_STATE", "CUSTOM_DRUMBUS_STATE"
    };
    if (hasCustomSubPluginStates.load(std::memory_order_relaxed))
    {
        const juce::ScopedLock sl(customStateLock);
        for (int i = 0; i < 7; ++i)
        {
            if (customSubPluginStates[(size_t)i].getSize() > 0)
            {
                auto* child = xml.createNewChildElement(customTags[i]);
                child->addTextElement(customSubPluginStates[(size_t)i].toBase64Encoding());
            }
        }
    }

    copyXmlToBinary(xml, destData);
}

void DrumFixContainerAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const bool fromHistory = historyManager.isCurrentlyRestoring();
    isRestoringHostState.store(true, std::memory_order_release);
    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);

    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml != nullptr && xml->hasTagName("DRUMFIX_CONTAINER"))
    {
        isTrackConfigured.store(xml->getBoolAttribute("isConfigured", false), std::memory_order_relaxed);
        hasManualModuleSelection.store(xml->getBoolAttribute("hasManualModuleSelection", false), std::memory_order_relaxed);
        hasAutoRoutedOnce.store(xml->getBoolAttribute("hasAutoRoutedOnce", false), std::memory_order_relaxed);
        int slot = xml->getIntAttribute("activeSlot", 0);

        if (xml->hasAttribute("masterBypass"))
        {
            bool isByp = xml->getBoolAttribute("masterBypass", false);
            if (auto* bpParam = apvts.getParameter("master_bypass"))
                bpParam->setValue(isByp ? 1.0f : 0.0f);
        }

        if (xml->hasAttribute("currentPresetIndex"))
            currentPresetIndex.store(xml->getIntAttribute("currentPresetIndex", 0), std::memory_order_relaxed);
        if (xml->hasAttribute("isUserModified"))
            isUserModified.store(xml->getBoolAttribute("isUserModified", false), std::memory_order_relaxed);
        else
            currentPresetIndex.store(5, std::memory_order_relaxed); // Custom by default for restored projects

        lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);

        if (xml->hasAttribute("currentPresetName"))
            currentPresetName = xml->getStringAttribute("currentPresetName");

        if (xml->hasAttribute("hasPhaseBeenSynced"))
            hasPhaseBeenSynced.store(xml->getBoolAttribute("hasPhaseBeenSynced", false), std::memory_order_relaxed);
        if (xml->hasAttribute("embeddedPhaseDelayMs"))
            embeddedPhaseDelayMs.store((float)xml->getDoubleAttribute("embeddedPhaseDelayMs", 0.0), std::memory_order_relaxed);
        if (xml->hasAttribute("embeddedPhaseInvert"))
            embeddedPhaseInvert.store(xml->getBoolAttribute("embeddedPhaseInvert", false), std::memory_order_relaxed);
        if (xml->hasAttribute("phaseBypassedByExternal"))
            phaseBypassedByExternal.store(xml->getBoolAttribute("phaseBypassedByExternal", false), std::memory_order_relaxed);

        float curDelay = embeddedPhaseDelayParam != nullptr ? embeddedPhaseDelayParam->load(std::memory_order_relaxed) : 0.0f;
        bool curInvert = embeddedPhaseInvertParam != nullptr ? (embeddedPhaseInvertParam->load(std::memory_order_relaxed) > 0.5f) : false;
        hiddenPhaseAlignEngine.setTargetDelaySamples(curDelay);
        hiddenPhaseAlignEngine.setInvertPolarity(curInvert);

        if (xml->hasAttribute("inputTrimDb"))
        {
            float trim = (float)xml->getDoubleAttribute("inputTrimDb", 0.0);
            currentTrimDb.store(trim, std::memory_order_relaxed);
            if (auto* param = apvts.getParameter("input_trim_db"))
                param->setValue(param->convertTo0to1(trim));
        }
        const int maxTabPerSlot[7] = { 4, 4, 5, 2, 4, 2, 0 };
        for (int i = 0; i < 7; ++i)
        {
            juce::String attrTrim = "slotTrimDb_" + juce::String(i);
            if (xml->hasAttribute(attrTrim))
                slotTrimDb[(size_t)i] = (float)xml->getDoubleAttribute(attrTrim, 0.0);

            juce::String attrTab = "activeTab_" + juce::String(i);
            if (xml->hasAttribute(attrTab))
            {
                int t = xml->getIntAttribute(attrTab, activeTabPerSlot[(size_t)i]);
                activeTabPerSlot[(size_t)i] = std::clamp(t, 0, maxTabPerSlot[i]);
            }
        }

        struct SlotTag {
            int slot;
            const char* tag;
        };
        const SlotTag tags[] = {
            { 0, "KICK_STATE" },
            { 1, "SNARE_STATE" },
            { 2, "TOM_STATE" },
            { 3, "HAT_STATE" },
            { 4, "OVER_STATE" },
            { 5, "ROOM_STATE" },
            { 6, "DRUMBUS_STATE" }
        };

        for (const auto& item : tags)
        {
            if (auto* child = xml->getChildByName(item.tag))
            {
                juce::MemoryBlock mb;
                if (mb.fromBase64Encoding(child->getAllSubText()))
                {
                    subPluginStates[(size_t)item.slot] = mb;
                    if (auto* p = getSubProcessor(item.slot))
                        p->setStateInformation(mb.getData(), (int)mb.getSize());
                }
            }
        }

        const char* customTags[7] = {
            "CUSTOM_KICK_STATE", "CUSTOM_SNARE_STATE", "CUSTOM_TOM_STATE", "CUSTOM_HAT_STATE",
            "CUSTOM_OVER_STATE", "CUSTOM_ROOM_STATE", "CUSTOM_DRUMBUS_STATE"
        };
        bool foundCustom = false;
        {
            const juce::ScopedLock sl(customStateLock);
            for (int i = 0; i < 7; ++i)
            {
                if (auto* child = xml->getChildByName(customTags[i]))
                {
                    juce::MemoryBlock mb;
                    if (mb.fromBase64Encoding(child->getAllSubText()))
                    {
                        customSubPluginStates[(size_t)i] = mb;
                        foundCustom = true;
                    }
                }
            }
        }
        if (foundCustom)
            hasCustomSubPluginStates.store(true, std::memory_order_release);

        setActiveSlot(slot, false);

        hasRestoredProjectState.store(true, std::memory_order_release);
        lastAppliedPresetEpoch = AsanovSound::InterPluginLearnHub::getInstance().getPresetEpoch();
    }

    isRestoringHostState.store(false, std::memory_order_release);
    if (!fromHistory)
        historyManager.resetBaseline();
}

bool DrumFixContainerAudioProcessor::isTimbralParameter(const juce::String& paramId) noexcept
{
    // Служебные и платформенные параметры ИСКЛЮЧЕНЫ:
    if (paramId.containsIgnoreCase("input_trim") ||
        paramId.containsIgnoreCase("output") ||
        paramId.containsIgnoreCase("master") ||
        paramId.containsIgnoreCase("bypass") ||
        paramId.containsIgnoreCase("learn") ||
        paramId.containsIgnoreCase("meter"))
        return false;

    // Gate и Debleed параметры ИСКЛЮЧЕНЫ (индивидуальная калибровка трека, не пресет):
    if (paramId.containsIgnoreCase("gate") ||
        paramId == "tightness" ||
        paramId.containsIgnoreCase("debleed"))
        return false;

    // Phase & alignment параметры ИСКЛЮЧЕНЫ (авто-фазировка, не пресет):
    if (paramId.containsIgnoreCase("phase") ||
        paramId.containsIgnoreCase("delay") ||
        paramId.containsIgnoreCase("invert"))
        return false;

    // Модули с ручным управлением / лимитеры ИСКЛЮЧЕНЫ:
    if (paramId.containsIgnoreCase("limit") ||
        paramId == "snare_auto_enable" ||
        paramId == "auto_vol_bypass")
        return false;

    // Контейнерные / служебные параметры ИСКЛЮЧЕНЫ:
    if (paramId == "active_plugin" || paramId == "cymbals_mode_index" ||
        paramId == "pan_mode" || paramId == "source" || paramId == "panWidth" ||
        paramId == "level")
        return false;

    return true;
}

void DrumFixContainerAudioProcessor::valueTreePropertyChanged(juce::ValueTree& treeWhosePropertyHasChanged, const juce::Identifier& property)
{
    if (historyManager.isCurrentlyRestoring() || isRestoringHostState.load(std::memory_order_acquire))
        return;

    if (property == juce::Identifier("value"))
        historyManager.markDirty();

    if (isApplyingPreset.load(std::memory_order_relaxed) || isApplyingGlobalSnapshot.load(std::memory_order_relaxed))
        return;

    int64_t now = juce::Time::currentTimeMillis();
    if (now - lastPresetAppliedTimeMs.load(std::memory_order_relaxed) < 800)
        return; // Ignore host automation echoes and cascade syncs

    if (property == juce::Identifier("value"))
    {
        juce::String paramId = treeWhosePropertyHasChanged.getProperty("id").toString();
        if (paramId.isNotEmpty() && isTimbralParameter(paramId))
        {
            isUserModified.store(true, std::memory_order_relaxed);
            currentPresetIndex.store(6, std::memory_order_relaxed); // 6 = Custom
            saveCustomPresetState();
            AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(globalHubInstanceId, true, 6);
            if (auto* ed = dynamic_cast<DrumFixContainerAudioProcessorEditor*>(getActiveEditor()))
            {
                ed->syncPresetUI(6);
            }
        }
    }
}

void DrumFixContainerAudioProcessor::broadcastPresetToSession(int presetIndex)
{
    currentPresetIndex.store(presetIndex, std::memory_order_relaxed);

    // 1. Broadcast to InterPluginLearnHub for cross-plugin sync (future GuitarFIX, BassFIX, VocalFIX)
    AsanovSound::InterPluginLearnHub::getInstance().broadcastPreset(presetIndex, true);

    // 2. Synchronously apply to all active DrumFIX instances across DAW tracks
    auto allInstances = InstanceRegistry::getInstance().getAllInstances();
    for (auto* inst : allInstances)
    {
        if (inst != nullptr)
        {
            inst->currentPresetIndex.store(presetIndex, std::memory_order_relaxed);
            inst->lastAppliedPresetEpoch = AsanovSound::InterPluginLearnHub::getInstance().getPresetEpoch();
            inst->applyKitPreset(presetIndex);

            if (auto* ed = dynamic_cast<DrumFixContainerAudioProcessorEditor*>(inst->getActiveEditor()))
            {
                ed->syncPresetUI(presetIndex);
            }
        }
    }
}

void DrumFixContainerAudioProcessor::checkAndApplyGlobalPreset()
{
    if (hasRestoredProjectState.load(std::memory_order_relaxed))
        return;

    auto& learnHub = AsanovSound::InterPluginLearnHub::getInstance();
    uint32_t currentEpoch = learnHub.getPresetEpoch();
    if (lastAppliedPresetEpoch != currentEpoch)
    {
        lastAppliedPresetEpoch = currentEpoch;
        int pIdx = learnHub.getPresetIndex();
        bool isExplicit = learnHub.isExplicitSelection();
        juce::String pName = learnHub.getActivePresetName();

        if (pIdx >= 100 && pName.isNotEmpty())
        {
            loadNamedPreset(pName);
        }
        else if (pIdx > 0 || (pIdx == 0 && isExplicit))
        {
            applyKitPreset(pIdx);
        }
    }
}

void DrumFixContainerAudioProcessor::applyGenreSnapshot(int genreIndex)
{
    if (genreIndex < 0 || genreIndex >= 6) return;
    if (currentPresetIndex.load(std::memory_order_relaxed) == 6 || isUserModified.load(std::memory_order_relaxed))
    {
        saveCustomPresetState();
    }
    isApplyingGlobalSnapshot.store(true, std::memory_order_relaxed);
    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);
    applyKitPreset(genreIndex);
    isUserModified.store(false, std::memory_order_relaxed);
    currentPresetIndex.store(genreIndex, std::memory_order_relaxed);
    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);
    lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);
    isApplyingGlobalSnapshot.store(false, std::memory_order_relaxed);
    AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(globalHubInstanceId, false, genreIndex);
}

void DrumFixContainerAudioProcessor::applyKitPreset(int presetIndex)
{
    auto presetId = static_cast<AsanovSound::KitPresetId>(presetIndex);
    if (presetId == AsanovSound::KitPresetId::Custom)
    {
        restoreCustomPresetState();
        return;
    }

    if (currentPresetIndex.load(std::memory_order_relaxed) == 6 || isUserModified.load(std::memory_order_relaxed))
    {
        saveCustomPresetState();
    }

    isApplyingPreset.store(true, std::memory_order_release);

    AsanovSound::KitPresetManager::applyKickPreset(kickProcessor.get(), presetId);
    AsanovSound::KitPresetManager::applySnarePreset(snareProcessor.get(), presetId);
    AsanovSound::KitPresetManager::applyTomPreset(tomProcessor.get(), presetId);
    AsanovSound::KitPresetManager::applyHatPreset(hatProcessor.get(), presetId);
    AsanovSound::KitPresetManager::applyOverPreset(overProcessor.get(), presetId);
    AsanovSound::KitPresetManager::applyRoomPreset(roomProcessor.get(), presetId);

    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);
    isApplyingPreset.store(false, std::memory_order_release);
}

void DrumFixContainerAudioProcessor::saveCustomPreset()
{
    for (int i = 0; i < 7; ++i)
    {
        if (auto* p = getSubProcessor(i))
            p->getStateInformation(subPluginStates[(size_t)i]);
    }
    AsanovSound::KitPresetManager::saveCustomPreset(subPluginStates);
}

struct PreservedDrumSettings
{
    float outGains[7] = { 0.0f };
    bool hasOutGains[7] = { false };

    // Limiter settings
    bool limiterBypass[7] = { true, true, true, true, true, true, true };
    float limiterMode[7] = { 0.0f };
    bool hasLimiterMode[7] = { false };

    // Gate settings
    float kickGateTightness = 0.0f;
    float kickGateThreshold = -40.0f;
    bool hasKickGate = false;

    float snareGateTightness = 0.0f;
    float snareGateThreshold = -40.0f;
    bool hasSnareGate = false;

    float tomGateTightness = 0.0f;
    float tomGateThreshold = -40.0f;
    float tomGateTune = 0.0f;
    bool hasTomGate = false;

    float overTightness = 0.0f;
    bool hasOverTightness = false;
};

static void snapshotDrumSettings(DrumFixContainerAudioProcessor& proc, PreservedDrumSettings& snap)
{
    if (auto* p = dynamic_cast<KickFixer::KickFixerAudioProcessor*>(proc.getSubProcessor(0)))
    {
        auto& ap = p->getAPVTS();
        if (auto* v = ap.getRawParameterValue("gate_tightness")) { snap.kickGateTightness = v->load(); snap.hasKickGate = true; }
        if (auto* v = ap.getRawParameterValue("gate_threshold")) snap.kickGateThreshold = v->load();
        if (auto* v = ap.getRawParameterValue("limiter_bypass")) snap.limiterBypass[0] = v->load() > 0.5f;
        if (auto* v = ap.getRawParameterValue("limiter_mode")) { snap.limiterMode[0] = v->load(); snap.hasLimiterMode[0] = true; }
        if (auto* v = ap.getRawParameterValue("output_gain")) { snap.outGains[0] = v->load(); snap.hasOutGains[0] = true; }
    }
    if (auto* p = dynamic_cast<SnareFix::SnareFixAudioProcessor*>(proc.getSubProcessor(1)))
    {
        auto& ap = p->getAPVTS();
        if (auto* v = ap.getRawParameterValue("gate_tightness")) { snap.snareGateTightness = v->load(); snap.hasSnareGate = true; }
        if (auto* v = ap.getRawParameterValue("gate_threshold")) snap.snareGateThreshold = v->load();
        if (auto* v = ap.getRawParameterValue("auto_vol_bypass")) snap.limiterBypass[1] = v->load() > 0.5f;
        if (auto* v = ap.getRawParameterValue("output_gain")) { snap.outGains[1] = v->load(); snap.hasOutGains[1] = true; }
    }
    if (auto* p = dynamic_cast<TomFix::TomFixAudioProcessor*>(proc.getSubProcessor(2)))
    {
        auto& ap = p->getAPVTS();
        if (auto* v = ap.getRawParameterValue("gate_tightness")) { snap.tomGateTightness = v->load(); snap.hasTomGate = true; }
        if (auto* v = ap.getRawParameterValue("gate_threshold")) snap.tomGateThreshold = v->load();
        if (auto* v = ap.getRawParameterValue("gate_tune")) snap.tomGateTune = v->load();
        if (auto* v = ap.getRawParameterValue("limiter_bypass")) snap.limiterBypass[2] = v->load() > 0.5f;
        if (auto* v = ap.getRawParameterValue("limiter_mode")) { snap.limiterMode[2] = v->load(); snap.hasLimiterMode[2] = true; }
        if (auto* v = ap.getRawParameterValue("output_gain")) { snap.outGains[2] = v->load(); snap.hasOutGains[2] = true; }
    }
    if (auto* p = dynamic_cast<HatFix::HatFixAudioProcessor*>(proc.getSubProcessor(3)))
    {
        auto& ap = p->getAPVTS();
        if (auto* v = ap.getRawParameterValue("limiter_bypass")) snap.limiterBypass[3] = v->load() > 0.5f;
        if (auto* v = ap.getRawParameterValue("limiter_mode")) { snap.limiterMode[3] = v->load(); snap.hasLimiterMode[3] = true; }
        if (auto* v = ap.getRawParameterValue("output_gain")) { snap.outGains[3] = v->load(); snap.hasOutGains[3] = true; }
    }
    if (auto* p = dynamic_cast<OverFix::OverFixAudioProcessor*>(proc.getSubProcessor(4)))
    {
        auto& ap = p->getAPVTS();
        if (auto* v = ap.getRawParameterValue("tightness")) { snap.overTightness = v->load(); snap.hasOverTightness = true; }
        if (auto* v = ap.getRawParameterValue("limiter_bypass")) snap.limiterBypass[4] = v->load() > 0.5f;
        if (auto* v = ap.getRawParameterValue("limiter_mode")) { snap.limiterMode[4] = v->load(); snap.hasLimiterMode[4] = true; }
        if (auto* v = ap.getRawParameterValue("outputGain")) { snap.outGains[4] = v->load(); snap.hasOutGains[4] = true; }
    }
    if (auto* p = dynamic_cast<RoomFix::RoomFixAudioProcessor*>(proc.getSubProcessor(5)))
    {
        auto& ap = p->getAPVTS();
        if (auto* v = ap.getRawParameterValue("limiter_bypass")) snap.limiterBypass[5] = v->load() > 0.5f;
        if (auto* v = ap.getRawParameterValue("level")) { snap.outGains[5] = v->load(); snap.hasOutGains[5] = true; }
    }
    if (auto* p = dynamic_cast<DrumBusFix::DrumBusFixAudioProcessor*>(proc.getSubProcessor(6)))
    {
        auto& ap = p->getAPVTS();
        if (auto* v = ap.getRawParameterValue("output_gain")) { snap.outGains[6] = v->load(); snap.hasOutGains[6] = true; }
    }
}

static void restoreDrumSettings(DrumFixContainerAudioProcessor& proc, const PreservedDrumSettings& snap)
{
    if (auto* p = dynamic_cast<KickFixer::KickFixerAudioProcessor*>(proc.getSubProcessor(0)))
    {
        auto& ap = p->getAPVTS();
        if (snap.hasKickGate)
        {
            if (auto* param = ap.getParameter("gate_tightness")) param->setValueNotifyingHost(param->convertTo0to1(snap.kickGateTightness));
            if (auto* param = ap.getParameter("gate_threshold")) param->setValueNotifyingHost(param->convertTo0to1(snap.kickGateThreshold));
        }
        if (auto* param = ap.getParameter("limiter_bypass")) param->setValueNotifyingHost(snap.limiterBypass[0] ? 1.0f : 0.0f);
        if (snap.hasLimiterMode[0])
            if (auto* param = ap.getParameter("limiter_mode")) param->setValueNotifyingHost(param->convertTo0to1(snap.limiterMode[0]));
        int lm = snap.hasLimiterMode[0] ? (int)std::round(snap.limiterMode[0]) : (snap.limiterBypass[0] ? 2 : 0);
        auto m = snap.limiterBypass[0] ? KickFixer::FinalLimiterDSP::Mode::Off
            : (lm == 0 ? KickFixer::FinalLimiterDSP::Mode::Smooth
            : (lm == 1 ? KickFixer::FinalLimiterDSP::Mode::Hard : KickFixer::FinalLimiterDSP::Mode::Off));
        p->getFinalLimiter().setBypassed(snap.limiterBypass[0] || m == KickFixer::FinalLimiterDSP::Mode::Off);
        p->getFinalLimiter().setMode(m);
        if (snap.hasOutGains[0])
            if (auto* param = ap.getParameter("output_gain")) param->setValueNotifyingHost(param->convertTo0to1(snap.outGains[0]));
    }
    if (auto* p = dynamic_cast<SnareFix::SnareFixAudioProcessor*>(proc.getSubProcessor(1)))
    {
        auto& ap = p->getAPVTS();
        if (snap.hasSnareGate)
        {
            if (auto* param = ap.getParameter("gate_tightness")) param->setValueNotifyingHost(param->convertTo0to1(snap.snareGateTightness));
            if (auto* param = ap.getParameter("gate_threshold")) param->setValueNotifyingHost(param->convertTo0to1(snap.snareGateThreshold));
        }
        if (auto* param = ap.getParameter("auto_vol_bypass")) param->setValueNotifyingHost(snap.limiterBypass[1] ? 1.0f : 0.0f);
        p->getAutoVolume().setBypassed(snap.limiterBypass[1]);
        if (snap.hasOutGains[1])
            if (auto* param = ap.getParameter("output_gain")) param->setValueNotifyingHost(param->convertTo0to1(snap.outGains[1]));
    }
    if (auto* p = dynamic_cast<TomFix::TomFixAudioProcessor*>(proc.getSubProcessor(2)))
    {
        auto& ap = p->getAPVTS();
        if (snap.hasTomGate)
        {
            if (auto* param = ap.getParameter("gate_tightness")) param->setValueNotifyingHost(param->convertTo0to1(snap.tomGateTightness));
            if (auto* param = ap.getParameter("gate_threshold")) param->setValueNotifyingHost(param->convertTo0to1(snap.tomGateThreshold));
            if (auto* param = ap.getParameter("gate_tune")) param->setValueNotifyingHost(param->convertTo0to1(snap.tomGateTune));
        }
        if (auto* param = ap.getParameter("limiter_bypass")) param->setValueNotifyingHost(snap.limiterBypass[2] ? 1.0f : 0.0f);
        if (snap.hasLimiterMode[2])
            if (auto* param = ap.getParameter("limiter_mode")) param->setValueNotifyingHost(param->convertTo0to1(snap.limiterMode[2]));
        int lm = snap.hasLimiterMode[2] ? (int)std::round(snap.limiterMode[2]) : (snap.limiterBypass[2] ? 2 : 0);
        auto m = snap.limiterBypass[2] ? TomFix::FinalLimiterDSP::Mode::Off
            : (lm == 0 ? TomFix::FinalLimiterDSP::Mode::Smooth
            : (lm == 1 ? TomFix::FinalLimiterDSP::Mode::Hard : TomFix::FinalLimiterDSP::Mode::Off));
        p->getFinalLimiter().setBypassed(snap.limiterBypass[2] || m == TomFix::FinalLimiterDSP::Mode::Off);
        p->getFinalLimiter().setMode(m);
        if (snap.hasOutGains[2])
            if (auto* param = ap.getParameter("output_gain")) param->setValueNotifyingHost(param->convertTo0to1(snap.outGains[2]));
    }
    if (auto* p = dynamic_cast<HatFix::HatFixAudioProcessor*>(proc.getSubProcessor(3)))
    {
        auto& ap = p->getAPVTS();
        if (auto* param = ap.getParameter("limiter_bypass")) param->setValueNotifyingHost(snap.limiterBypass[3] ? 1.0f : 0.0f);
        if (snap.hasLimiterMode[3])
            if (auto* param = ap.getParameter("limiter_mode")) param->setValueNotifyingHost(param->convertTo0to1(snap.limiterMode[3]));
        int lm = snap.hasLimiterMode[3] ? (int)std::round(snap.limiterMode[3]) : (snap.limiterBypass[3] ? 2 : 0);
        auto m = snap.limiterBypass[3] ? HatFix::FinalLimiterDSP::Mode::Off
            : (lm == 0 ? HatFix::FinalLimiterDSP::Mode::Smooth
            : (lm == 1 ? HatFix::FinalLimiterDSP::Mode::Hard : HatFix::FinalLimiterDSP::Mode::Off));
        p->getFinalLimiter().setBypassed(snap.limiterBypass[3] || m == HatFix::FinalLimiterDSP::Mode::Off);
        p->getFinalLimiter().setMode(m);
        if (snap.hasOutGains[3])
            if (auto* param = ap.getParameter("output_gain")) param->setValueNotifyingHost(param->convertTo0to1(snap.outGains[3]));
    }
    if (auto* p = dynamic_cast<OverFix::OverFixAudioProcessor*>(proc.getSubProcessor(4)))
    {
        auto& ap = p->getAPVTS();
        if (snap.hasOverTightness)
            if (auto* param = ap.getParameter("tightness")) param->setValueNotifyingHost(param->convertTo0to1(snap.overTightness));
        if (auto* param = ap.getParameter("limiter_bypass")) param->setValueNotifyingHost(snap.limiterBypass[4] ? 1.0f : 0.0f);
        if (snap.hasLimiterMode[4])
            if (auto* param = ap.getParameter("limiter_mode")) param->setValueNotifyingHost(param->convertTo0to1(snap.limiterMode[4]));
        int lm = snap.hasLimiterMode[4] ? (int)std::round(snap.limiterMode[4]) : (snap.limiterBypass[4] ? 2 : 0);
        auto m = snap.limiterBypass[4] ? OverFix::FinalLimiterDSP::Mode::Off
            : (lm == 0 ? OverFix::FinalLimiterDSP::Mode::Smooth
            : (lm == 1 ? OverFix::FinalLimiterDSP::Mode::Hard : OverFix::FinalLimiterDSP::Mode::Off));
        p->getFinalLimiter().setMode(m);
        p->getFinalLimiter().setBypassed(snap.limiterBypass[4] || m == OverFix::FinalLimiterDSP::Mode::Off);
        if (snap.hasOutGains[4])
            if (auto* param = ap.getParameter("outputGain")) param->setValueNotifyingHost(param->convertTo0to1(snap.outGains[4]));
    }
    if (auto* p = dynamic_cast<RoomFix::RoomFixAudioProcessor*>(proc.getSubProcessor(5)))
    {
        auto& ap = p->getAPVTS();
        if (auto* param = ap.getParameter("limiter_bypass")) param->setValueNotifyingHost(1.0f);
        if (snap.hasOutGains[5])
            if (auto* param = ap.getParameter("level")) param->setValueNotifyingHost(param->convertTo0to1(snap.outGains[5]));
    }
    if (auto* p = dynamic_cast<DrumBusFix::DrumBusFixAudioProcessor*>(proc.getSubProcessor(6)))
    {
        auto& ap = p->getAPVTS();
        if (snap.hasOutGains[6])
            if (auto* param = ap.getParameter("output_gain")) param->setValueNotifyingHost(param->convertTo0to1(snap.outGains[6]));
    }
}

void DrumFixContainerAudioProcessor::loadCustomPreset()
{
    isApplyingPreset.store(true, std::memory_order_release);

    PreservedDrumSettings snap;
    snapshotDrumSettings(*this, snap);

    if (AsanovSound::KitPresetManager::loadCustomPreset(subPluginStates))
    {
        for (int i = 0; i < 7; ++i)
        {
            if (auto* p = getSubProcessor(i))
            {
                if (subPluginStates[(size_t)i].getSize() > 0)
                {
                    p->setStateInformation(subPluginStates[(size_t)i].getData(),
                                          (int)subPluginStates[(size_t)i].getSize());
                }
            }
        }

        restoreDrumSettings(*this, snap);
    }

    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);
    isApplyingPreset.store(false, std::memory_order_release);
}

void DrumFixContainerAudioProcessor::saveCustomPresetState()
{
    const juce::ScopedLock sl(customStateLock);
    for (int i = 0; i < 7; ++i)
    {
        if (auto* p = getSubProcessor(i))
            p->getStateInformation(customSubPluginStates[(size_t)i]);
    }
    hasCustomSubPluginStates.store(true, std::memory_order_release);
}

void DrumFixContainerAudioProcessor::restoreCustomPresetState()
{
    if (!hasCustomSubPluginStates.load(std::memory_order_relaxed))
    {
        loadCustomPreset();
        return;
    }

    isApplyingPreset.store(true, std::memory_order_release);
    PreservedDrumSettings snap;
    snapshotDrumSettings(*this, snap);

    {
        const juce::ScopedLock sl(customStateLock);
        for (int i = 0; i < 7; ++i)
        {
            if (auto* p = getSubProcessor(i))
            {
                if (customSubPluginStates[(size_t)i].getSize() > 0)
                {
                    p->setStateInformation(customSubPluginStates[(size_t)i].getData(),
                                           (int)customSubPluginStates[(size_t)i].getSize());
                }
            }
        }
    }

    restoreDrumSettings(*this, snap);

    currentPresetIndex.store(6, std::memory_order_relaxed);
    isUserModified.store(true, std::memory_order_relaxed);
    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);
    isApplyingPreset.store(false, std::memory_order_release);
}

bool DrumFixContainerAudioProcessor::saveNamedPreset(const juce::String& name)
{
    juce::String legalName = juce::File::createLegalFileName(name).trim();
    if (legalName.isEmpty())
        return false;

    // 1. Gather current state for all 7 slots from active instances across the DAW
    std::array<juce::MemoryBlock, 7> kitStates = subPluginStates;

    int mySlot = getActiveSlot();
    if (mySlot >= 0 && mySlot < 7)
    {
        if (auto* mySub = getActiveSubProcessor())
            mySub->getStateInformation(kitStates[(size_t)mySlot]);
    }

    for (auto* otherProc : InstanceRegistry::getInstance().getAllInstances())
    {
        if (otherProc != nullptr && otherProc != this)
        {
            int slot = otherProc->getActiveSlot();
            if (slot >= 0 && slot < 7)
            {
                if (auto* sub = otherProc->getActiveSubProcessor())
                    sub->getStateInformation(kitStates[(size_t)slot]);
            }
        }
    }

    auto dir = AsanovSound::KitPresetManager::getPresetsDirectory();
    auto file = dir.getChildFile(legalName + ".xml");

    juce::XmlElement xml("DRUMFIX_KIT_PRESET");
    xml.setAttribute("name", legalName);

    const char* tagNames[7] = {
        "KICK_STATE", "SNARE_STATE", "TOM_STATE", "HAT_STATE",
        "OVER_STATE", "ROOM_STATE", "DRUMBUS_STATE"
    };

    for (int i = 0; i < 7; ++i)
    {
        if (kitStates[(size_t)i].getSize() > 0)
        {
            auto* child = xml.createNewChildElement(tagNames[i]);
            child->addTextElement(kitStates[(size_t)i].toBase64Encoding());
        }
    }

    if (!xml.writeTo(file))
        return false;

    subPluginStates = kitStates;
    AsanovSound::InterPluginLearnHub::getInstance().broadcastUserPreset(legalName);
    return true;
}

bool DrumFixContainerAudioProcessor::loadNamedPreset(const juce::String& name)
{
    auto dir = AsanovSound::KitPresetManager::getPresetsDirectory();
    auto file = dir.getChildFile(name + ".xml");
    if (!file.existsAsFile())
        return false;

    auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || !xml->hasTagName("DRUMFIX_KIT_PRESET"))
        return false;

    isApplyingPreset.store(true, std::memory_order_release);

    PreservedDrumSettings snap;
    snapshotDrumSettings(*this, snap);

    const char* tagNames[7] = {
        "KICK_STATE", "SNARE_STATE", "TOM_STATE", "HAT_STATE",
        "OVER_STATE", "ROOM_STATE", "DRUMBUS_STATE"
    };

    for (int i = 0; i < 7; ++i)
    {
        if (auto* child = xml->getChildByName(tagNames[i]))
        {
            juce::MemoryBlock mb;
            if (mb.fromBase64Encoding(child->getAllSubText()))
            {
                subPluginStates[(size_t)i] = mb;
                if (auto* p = getSubProcessor(i))
                    p->setStateInformation(mb.getData(), (int)mb.getSize());
            }
        }
    }

    restoreDrumSettings(*this, snap);

    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);
    isApplyingPreset.store(false, std::memory_order_release);
    return true;
}

juce::String DrumFixContainerAudioProcessor::getTrackDisplayName() const
{
    switch (static_cast<SubPluginSlot>(getActiveSlot()))
    {
        case SubPluginSlot::Kick: return "Kick Drum";
        case SubPluginSlot::Snare: return "Snare Drum";
        case SubPluginSlot::Toms: return "Toms";
        case SubPluginSlot::HiHat: return "Hi-Hat";
        case SubPluginSlot::Overheads: return "Overheads";
        case SubPluginSlot::Room: return "Room Mic";
        case SubPluginSlot::DrumBus: return "Drum Bus";
        default: return "Drum Track";
    }
}

void DrumFixContainerAudioProcessor::executeOfflineAnalysis(float& outDetectedPeakDb, float& outTargetPeakDb, float& outCalculatedTrimDb)
{
    int activeToms = AsanovSound::InterPluginLearnHub::getInstance().getActiveTomsCount();
    const float* channelPtrs[2] = { historyL.data(), historyR.data() };
    AsanovSound::InterPluginOfflineScanner::analyzeTrackOffline(
        AsanovSound::PluginSuiteType::DrumFIX, getActiveSlot(), 0,
        currentTrackName, channelPtrs, 2, HistoryLength,
        static_cast<float>(currentSampleRate), activeToms,
        outDetectedPeakDb, outTargetPeakDb, outCalculatedTrimDb,
        instanceUniqueId
    );
}

void DrumFixContainerAudioProcessor::applyOfflineTrim(float calculatedTrimDb)
{
    setCalibratedTrimDb(calculatedTrimDb);
    isTrackCalibrated.store(true, std::memory_order_relaxed);
}

AsanovSound::PhaseRole DrumFixContainerAudioProcessor::getPhaseRole() const
{
    int slot = activeSlot.load(std::memory_order_relaxed);
    switch (slot)
    {
        case 0: return AsanovSound::PhaseRole::KickPrimary; // KickGroup
        case 1: return AsanovSound::PhaseRole::SnarePrimary; // SnareGroup
        case 2: return AsanovSound::PhaseRole::Toms;
        case 3: return AsanovSound::PhaseRole::HiHat;
        case 4: return AsanovSound::PhaseRole::Overheads;
        case 5:
        {
            if (roomProcessor && roomProcessor->getRoomSource() == 1) // GENERATE ROOM
                return AsanovSound::PhaseRole::GenericDrum;
            return AsanovSound::PhaseRole::Room;
        }
        case 6: // DRUM BUS
        default:
            return AsanovSound::PhaseRole::GenericDrum;
    }
}

bool DrumFixContainerAudioProcessor::isPreferredOverheadsRef() const
{
    int slot = activeSlot.load(std::memory_order_relaxed);
    if (slot == 4 && overProcessor != nullptr)
        return overProcessor->getCymbalsMode() == 0; // 0 = ALL CYMBALS
    return false;
}

void DrumFixContainerAudioProcessor::captureAudioWindow(std::vector<float>& outBuffer, double& outSampleRate)
{
    outSampleRate = currentSampleRate > 0.0 ? currentSampleRate : 44100.0;
    int slot = activeSlot.load(std::memory_order_relaxed);
    if (slot == 6 || (slot == 5 && roomProcessor && roomProcessor->getRoomSource() == 1))
    {
        outBuffer.clear();
        return;
    }

    const int capSize = phaseCaptureRingBuffer.getNumSamples();
    if (capSize <= 0)
    {
        outBuffer.clear();
        return;
    }

    const int tot = totalCapturedPhaseSamples.load(std::memory_order_relaxed);
    const int samplesToRead = std::min(capSize, tot);
    if (samplesToRead <= 0)
    {
        outBuffer.clear();
        return;
    }

    outBuffer.resize(static_cast<size_t>(samplesToRead));
    const float* src = phaseCaptureRingBuffer.getReadPointer(0);
    int wPos = phaseCaptureWritePos.load(std::memory_order_relaxed);
    int readStart = (wPos - samplesToRead + capSize) % capSize;

    for (int i = 0; i < samplesToRead; ++i)
    {
        outBuffer[static_cast<size_t>(i)] = src[(readStart + i) % capSize];
    }
}

void DrumFixContainerAudioProcessor::applyPhaseCorrection(float delaySamples, float delayMs, bool invertPolarity, float correlationScore)
{
    if (phaseBypassedByExternal.load(std::memory_order_relaxed))
    {
        delaySamples = 0.0f;
        delayMs = 0.0f;
        invertPolarity = false;
    }

    int slot = activeSlot.load(std::memory_order_relaxed);
    if (slot == 6 || (slot == 5 && roomProcessor && roomProcessor->getRoomSource() == 1))
    {
        delaySamples = 0.0f;
        delayMs = 0.0f;
        invertPolarity = false;
    }

    hiddenPhaseAlignEngine.setTargetDelaySamples(delaySamples);
    hiddenPhaseAlignEngine.setInvertPolarity(invertPolarity);

    embeddedPhaseDelaySamples.store(delaySamples, std::memory_order_release);
    embeddedPhaseDelayMs.store(delayMs, std::memory_order_release);
    embeddedPhaseInvert.store(invertPolarity, std::memory_order_release);
    embeddedPhaseCorrelation.store(correlationScore, std::memory_order_release);
    hasPhaseBeenSynced.store(true, std::memory_order_release);

    if (auto* pDelay = apvts.getParameter("embedded_phase_delay_samples"))
        pDelay->setValueNotifyingHost(pDelay->convertTo0to1(delaySamples));

    if (auto* pInv = apvts.getParameter("embedded_phase_invert_bool"))
        pInv->setValueNotifyingHost(invertPolarity ? 1.0f : 0.0f);
}

void DrumFixContainerAudioProcessor::setPhaseBypassedByExternal(bool bypassed)
{
    phaseBypassedByExternal.store(bypassed, std::memory_order_release);
    if (bypassed)
    {
        hiddenPhaseAlignEngine.setTargetDelaySamples(0.0f);
        hiddenPhaseAlignEngine.setInvertPolarity(false);
        embeddedPhaseDelaySamples.store(0.0f, std::memory_order_release);
        embeddedPhaseDelayMs.store(0.0f, std::memory_order_release);
        embeddedPhaseInvert.store(false, std::memory_order_release);
        hasPhaseBeenSynced.store(true, std::memory_order_release);

        if (auto* pDelay = apvts.getParameter("embedded_phase_delay_samples"))
            pDelay->setValueNotifyingHost(pDelay->convertTo0to1(0.0f));

        if (auto* pInv = apvts.getParameter("embedded_phase_invert_bool"))
            pInv->setValueNotifyingHost(0.0f);
    }
}

void DrumFixContainerAudioProcessor::resetEmbeddedPhase() noexcept
{
    hiddenPhaseAlignEngine.setTargetDelaySamples(0.0f);
    hiddenPhaseAlignEngine.setInvertPolarity(false);
    embeddedPhaseDelaySamples.store(0.0f, std::memory_order_release);
    embeddedPhaseDelayMs.store(0.0f, std::memory_order_release);
    embeddedPhaseInvert.store(false, std::memory_order_release);
    embeddedPhaseCorrelation.store(1.0f, std::memory_order_release);
    hasPhaseBeenSynced.store(false, std::memory_order_release);
    phaseBypassedByExternal.store(false, std::memory_order_release);

    if (auto* pDelay = apvts.getParameter("embedded_phase_delay_samples"))
        pDelay->setValueNotifyingHost(pDelay->convertTo0to1(0.0f));

    if (auto* pInv = apvts.getParameter("embedded_phase_invert_bool"))
        pInv->setValueNotifyingHost(0.0f);
}

juce::String DrumFixContainerAudioProcessor::getPhaseStatusText(bool isEn) const
{
    int slot = activeSlot.load(std::memory_order_relaxed);
    if (slot == 6) // DRUM BUS
        return {};

    if (slot == 5 && roomProcessor && roomProcessor->getRoomSource() == 1) // GENERATE ROOM
        return {};

    if (!hasPhaseBeenSynced.load(std::memory_order_relaxed))
        return {};

    if (phaseBypassedByExternal.load(std::memory_order_relaxed))
    {
        return isEn ? "PHASE: BYPASS (EXT PHASEFIX)" : juce::String::fromUTF8("ФАЗА: БАЙПАС (ВНЕШНИЙ PHASEFIX)");
    }

    if (slot == 4) // OVERHEADS
    {
        return isEn ? "PHASE: MASTER REF (0.00 ms)" : juce::String::fromUTF8("ФАЗА: ОПОРНЫЙ (0.00 мс)");
    }

    float dMs = embeddedPhaseDelayMs.load(std::memory_order_relaxed);
    bool inv = embeddedPhaseInvert.load(std::memory_order_relaxed);

    if (dMs <= 0.001f && !inv)
    {
        return isEn ? "PHASE: 0.00 ms | \xc3\x98 OK" : juce::String::fromUTF8("ФАЗА: 0.00 мс | \xc3\x98 OK");
    }

    juce::String shiftStr = (dMs >= 0.0f ? "+" : "") + juce::String(dMs, 2) + (isEn ? " ms" : juce::String::fromUTF8(" мс"));
    juce::String polStr = inv ? " | \xc3\x98 INV" : " | \xc3\x98 OK";

    juce::String prefix = isEn ? "PHASE: " : juce::String::fromUTF8("ФАЗА: ");
    return prefix + shiftStr + polStr;
}

juce::AudioProcessorEditor* DrumFixContainerAudioProcessor::createEditor()
{
    return new DrumFixContainerAudioProcessorEditor(*this);
}

} // namespace DrumFixContainer

// JUCE Plugin Export Entrypoint
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DrumFixContainer::DrumFixContainerAudioProcessor();
}
