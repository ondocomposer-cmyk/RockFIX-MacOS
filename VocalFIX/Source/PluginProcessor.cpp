#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace AsanovSound
{

juce::AudioProcessorValueTreeState::ParameterLayout VocalFixAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // 0. Vocal Mode: 0: Aggressive, 1: Melodic, 2: Backing
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        "vocal_mode", "Vocal Mode", juce::StringArray { "Aggressive", "Melodic", "Backing" }, 0));

    // 1. HPF Low Cut (80..160 Hz)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_hpf_freq", "Low Cut HPF",
        juce::NormalisableRange<float>(80.0f, 160.0f, 1.0f), 90.0f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String((int)val) + " Hz"; }));

    // 2. Input Trim (-12..+12 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_input_trim", "Input Trim",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String(val, 1) + " dB"; }));

    // 3. Backing Stereo Spread (0: Center, 1: Spread 70% L/R)
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "backing_spread", "Backing Stereo Spread", true));

    // 4. EQ: Mud 180 Hz (0..5 dB Cut)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_eq_mud", "Mud / 180 Hz",
        juce::NormalisableRange<float>(0.0f, 5.0f, 0.1f), 0.0f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) {
            if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
            return "-" + juce::String(val, 1) + " dB";
        }));

    // 5. EQ: Forward 2 kHz (0..+4 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_eq_forward", "Forward / 2 kHz",
        juce::NormalisableRange<float>(0.0f, 4.0f, 0.1f), 0.0f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String(val, 1) + " dB"; }));

    // 6. EQ: Clarity 4.5 kHz (0..+4 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_eq_clarity", "Clarity / 4.5 kHz",
        juce::NormalisableRange<float>(0.0f, 4.0f, 0.1f), 0.0f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String(val, 1) + " dB"; }));

    // 6.5. EQ: Bright / Sand (6.0 kHz High-Shelf 0..+4.5 dB + Parallel Air Exciter > 7.5 kHz 0..55%)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_eq_bright_sand", "Bright / Sand",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.25f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String((int)std::round(val * 100.0f)) + " %"; }));

    // 7. EQ: Air 12 kHz (0..+6 dB across all modes)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_eq_bite_air", "Air 12 kHz",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String(val, 1) + " dB"; }));

    // 8. EQ: High Cut (8000..16000 Hz)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_eq_high_cut", "High Cut LPF",
        juce::NormalisableRange<float>(8000.0f, 16000.0f, 50.0f), 16000.0f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return (val >= 1000.0f) ? juce::String(val * 0.001f, 1) + " kHz" : juce::String((int)val) + " Hz"; }));

    // 9. Dynamics: Leveler / Comp 1 (0..100%)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_dyn_comp1", "Leveler / Comp 1",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.50f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String((int)(val * 100.0f)) + " %"; }));

    // 10. Dynamics: Punch / Comp 2 (0..100%)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_dyn_comp2", "Punch / Comp 2",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.40f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String((int)(val * 100.0f)) + " %"; }));

    // 11. Dynamics: De-Esser (0..100%)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_dyn_deesser", "De-Esser 8 kHz",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.40f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String((int)(val * 100.0f)) + " %"; }));

    // 12. Dynamics: Grit / Overdrive (0..100%)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_dyn_grit", "Grit Overdrive",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String((int)(val * 100.0f)) + " %"; }));

    // 13. Space: Delay Mix (0..100%)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_space_delay_mix", "Delay Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.25f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String((int)(val * 100.0f)) + " %"; }));

    // 14. Space: Reverb Mix (0..100%)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_space_reverb_mix", "Reverb Mix",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String((int)(val * 100.0f)) + " %"; }));

    // 15. Space: Space Duck Amount (0..100%)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "vocal_space_duck_amount", "Space Duck",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.60f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String((int)(val * 100.0f)) + " %"; }));

    // 16. Master Output Gain (-60..+12 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        "master_output_gain", "Master Output",
        juce::NormalisableRange<float>(-60.0f, 12.0f, 0.1f), 0.0f,
        juce::String(), juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return val <= -59.5f ? "-inf dB" : juce::String(val, 1) + " dB"; }));

    // 17. Master Bypass
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        "master_bypass", "Bypass", false));

    return { params.begin(), params.end() };
}

VocalFixAudioProcessor::VocalFixAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    , apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    // Cache raw parameter pointers for zero-overhead audio thread lookup
    pBypass = apvts.getRawParameterValue("master_bypass");
    pHpfFreq = apvts.getRawParameterValue("vocal_hpf_freq");
    pInputTrim = apvts.getRawParameterValue("vocal_input_trim");
    pBackingSpread = apvts.getRawParameterValue("backing_spread");
    pEqMud = apvts.getRawParameterValue("vocal_eq_mud");
    pEqForward = apvts.getRawParameterValue("vocal_eq_forward");
    pEqClarity = apvts.getRawParameterValue("vocal_eq_clarity");
    pEqBrightSand = apvts.getRawParameterValue("vocal_eq_bright_sand");
    pEqBiteAir = apvts.getRawParameterValue("vocal_eq_bite_air");
    pEqHighCut = apvts.getRawParameterValue("vocal_eq_high_cut");
    pDynComp1 = apvts.getRawParameterValue("vocal_dyn_comp1");
    pDynComp2 = apvts.getRawParameterValue("vocal_dyn_comp2");
    pDynDeEsser = apvts.getRawParameterValue("vocal_dyn_deesser");
    pDynGrit = apvts.getRawParameterValue("vocal_dyn_grit");
    pSpaceDelayMix = apvts.getRawParameterValue("vocal_space_delay_mix");
    pSpaceReverbMix = apvts.getRawParameterValue("vocal_space_reverb_mix");
    pSpaceDuck = apvts.getRawParameterValue("vocal_space_duck_amount");
    pMasterGain = apvts.getRawParameterValue("master_output_gain");

    historyL.resize(HistoryLength, 0.0f);
    historyR.resize(HistoryLength, 0.0f);
    instanceId = (uint32_t)juce::Random::getSystemRandom().nextInt();

    // Register with suite coordination buses
    InstanceRegistry::getInstance().registerInstance(this);
    lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);
    globalHubInstanceId = AsanovSound::InterPluginGlobalHub::getInstance().registerPluginInstance(AsanovSound::PluginSuiteType::VocalFIX, trackName, activeMode.load(std::memory_order_relaxed));
    AsanovSound::InterPluginGlobalHub::getInstance().updateHealthStatus(
        globalHubInstanceId,
        hasMonoRoutingError.load(std::memory_order_relaxed),
        hasInputOverload.load(std::memory_order_relaxed),
        activeMode.load(std::memory_order_relaxed),
        false,
        isTrackCalibrated.load(std::memory_order_relaxed));
    InterPluginOfflineScanner::getInstance().registerClient(this);
    InterPluginVocalBus::getInstance().registerVocalActive();

        for (auto* param : getParameters())
    {
        if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*>(param))
            apvts.addParameterListener(p->paramID, this);
    }

    apvts.state.addListener(this);
    historyManager.bind(
        [this](juce::MemoryBlock& mb) { getStateInformation(mb); },
        [this](const void* data, int sizeInBytes) { setStateInformation(data, sizeInBytes); }
    );
}

static AsanovSound::VcaGroupId vocalModeToVcaGroup(int m)
{
    switch (m)
    {
        case 0:
        case 1:
            return AsanovSound::VcaGroupId::LeadVoc;
        case 2:
            return AsanovSound::VcaGroupId::BackVoc;
        default:
            return AsanovSound::VcaGroupId::None;
    }
}

VocalFixAudioProcessor::~VocalFixAudioProcessor()
{
    historyManager.unbind();
    apvts.state.removeListener(this);
    *aliveToken = false;
    auto vcaGrp = vocalModeToVcaGroup(activeMode.load(std::memory_order_relaxed));
    if (vcaGrp != AsanovSound::VcaGroupId::None)
        AsanovSound::InterPluginGlobalHub::getInstance().unregisterVcaInstance(vcaGrp);

    for (auto* param : getParameters())
    {
        if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*>(param))
            apvts.removeParameterListener(p->paramID, this);
    }

    InterPluginVocalBus::getInstance().unregisterVocal();
    InterPluginOfflineScanner::getInstance().unregisterClient(this);
    InstanceRegistry::getInstance().unregisterInstance(this);
    AsanovSound::InterPluginGlobalHub::getInstance().unregisterPluginInstance(globalHubInstanceId);
}

void VocalFixAudioProcessor::updateTrackProperties(const TrackProperties& properties)
{
    if (properties.name.isNotEmpty())
    {
        trackName = properties.name;
        AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceTrackName(globalHubInstanceId, trackName);

        if (!hasManualModuleSelection.load(std::memory_order_relaxed) &&
            !isTrackConfigured.load(std::memory_order_relaxed) &&
            !hasAutoRoutedOnce.load(std::memory_order_relaxed))
        {
            auto route = AsanovSound::TrackNameAutoRouter::detectVocalMode(properties.name);
            if (route.matched)
            {
                hasAutoRoutedOnce.store(true, std::memory_order_relaxed);
                isAutoRoutingInProgress.store(true, std::memory_order_relaxed);

                auto applyAutoRoute = [this, route, tName = properties.name]()
                {
                    setActiveMode(route.targetMode, true);
                    isTrackConfigured.store(true, std::memory_order_relaxed);

                    lastAutoRoutedTrackName = tName;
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

void VocalFixAudioProcessor::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (parameterID == "vocal_mode")
    {
        activeMode.store((int)newValue, std::memory_order_relaxed);
    }

    if (historyManager.isCurrentlyRestoring() || isRestoringHostState.load(std::memory_order_acquire))
        return;

    historyManager.markDirty();

    int64_t now = juce::Time::currentTimeMillis();
    if (now - lastPresetAppliedTimeMs.load(std::memory_order_relaxed) < 800)
        return;

    if (!isApplyingGlobalSnapshot.load(std::memory_order_relaxed))
    {
        if (isTimbralOrStyleParameter(parameterID))
        {
            isUserModified.store(true, std::memory_order_relaxed);
            currentPresetIndex.store(6, std::memory_order_relaxed);
            saveCustomPresetState();
            AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(globalHubInstanceId, true, 6);
        }
    }
}

void VocalFixAudioProcessor::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property)
{
    if (historyManager.isCurrentlyRestoring() || isRestoringHostState.load(std::memory_order_acquire))
        return;

    if (property == juce::Identifier("value"))
        historyManager.markDirty();
}

void VocalFixAudioProcessor::setActiveMode(int newMode, bool applyDefaults)
{
    if (!historyManager.isCurrentlyRestoring() && !isRestoringHostState.load(std::memory_order_acquire))
        historyManager.flushPendingChange();
    int oldMode = activeMode.load(std::memory_order_relaxed);
    activeMode.store(newMode, std::memory_order_relaxed);
    if (auto* p = apvts.getParameter("vocal_mode"))
        p->setValueNotifyingHost(p->convertTo0to1((float)newMode));

    if (oldMode != newMode)
    {
        auto oldVcaGrp = vocalModeToVcaGroup(oldMode);
        auto newVcaGrp = vocalModeToVcaGroup(newMode);
        if (oldVcaGrp != newVcaGrp)
        {
            if (oldVcaGrp != AsanovSound::VcaGroupId::None)
                AsanovSound::InterPluginGlobalHub::getInstance().unregisterVcaInstance(oldVcaGrp);
            if (newVcaGrp != AsanovSound::VcaGroupId::None)
                AsanovSound::InterPluginGlobalHub::getInstance().registerVcaInstance(newVcaGrp);
        }
    }

    if (applyDefaults)
        applyModeDefaults(newMode);

    AsanovSound::InterPluginGlobalHub::getInstance().updateHealthStatus(
        globalHubInstanceId,
        hasMonoRoutingError.load(std::memory_order_relaxed),
        hasInputOverload.load(std::memory_order_relaxed),
        newMode,
        false,
        isTrackCalibrated.load(std::memory_order_relaxed));
}

void VocalFixAudioProcessor::applyModeDefaults(int mode)
{
    if (mode == 0) // AGGRESSIVE / EXTREME VOCAL (Scream, Growl, Расщепление)
    {
        if (auto* p = apvts.getParameter("vocal_hpf_freq")) p->setValueNotifyingHost(p->convertTo0to1(110.0f));
        if (auto* p = apvts.getParameter("vocal_input_trim")) p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        if (auto* p = apvts.getParameter("backing_spread")) p->setValueNotifyingHost(0.0f);
        if (auto* p = apvts.getParameter("vocal_eq_mud")) p->setValueNotifyingHost(p->convertTo0to1(1.5f));
        if (auto* p = apvts.getParameter("vocal_eq_forward")) p->setValueNotifyingHost(p->convertTo0to1(2.5f));
        if (auto* p = apvts.getParameter("vocal_eq_clarity")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
        if (auto* p = apvts.getParameter("vocal_eq_bright_sand")) p->setValueNotifyingHost(0.25f);
        if (auto* p = apvts.getParameter("vocal_eq_bite_air")) p->setValueNotifyingHost(p->convertTo0to1(2.5f));
        if (auto* p = apvts.getParameter("vocal_eq_high_cut")) p->setValueNotifyingHost(p->convertTo0to1(16000.0f));
        if (auto* p = apvts.getParameter("vocal_dyn_comp1")) p->setValueNotifyingHost(0.60f);
        if (auto* p = apvts.getParameter("vocal_dyn_comp2")) p->setValueNotifyingHost(0.50f);
        if (auto* p = apvts.getParameter("vocal_dyn_deesser")) p->setValueNotifyingHost(0.40f);
        if (auto* p = apvts.getParameter("vocal_dyn_grit")) p->setValueNotifyingHost(0.30f);
        if (auto* p = apvts.getParameter("vocal_space_delay_mix")) p->setValueNotifyingHost(0.25f);
        if (auto* p = apvts.getParameter("vocal_space_reverb_mix")) p->setValueNotifyingHost(0.00f); // 0% Reverb in Extreme
        if (auto* p = apvts.getParameter("vocal_space_duck_amount")) p->setValueNotifyingHost(0.70f);
    }
    else if (mode == 1) // MELODIC CLEAN VOCAL (Припевы, чистый лид, баллады)
    {
        if (auto* p = apvts.getParameter("vocal_hpf_freq")) p->setValueNotifyingHost(p->convertTo0to1(85.0f));
        if (auto* p = apvts.getParameter("vocal_input_trim")) p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        if (auto* p = apvts.getParameter("backing_spread")) p->setValueNotifyingHost(0.0f);
        if (auto* p = apvts.getParameter("vocal_eq_mud")) p->setValueNotifyingHost(p->convertTo0to1(0.5f));
        if (auto* p = apvts.getParameter("vocal_eq_forward")) p->setValueNotifyingHost(p->convertTo0to1(1.5f));
        if (auto* p = apvts.getParameter("vocal_eq_clarity")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
        if (auto* p = apvts.getParameter("vocal_eq_bright_sand")) p->setValueNotifyingHost(0.25f);
        if (auto* p = apvts.getParameter("vocal_eq_bite_air")) p->setValueNotifyingHost(p->convertTo0to1(3.0f)); // Silky Air 12 kHz
        if (auto* p = apvts.getParameter("vocal_eq_high_cut")) p->setValueNotifyingHost(p->convertTo0to1(16000.0f));
        if (auto* p = apvts.getParameter("vocal_dyn_comp1")) p->setValueNotifyingHost(0.50f);
        if (auto* p = apvts.getParameter("vocal_dyn_comp2")) p->setValueNotifyingHost(0.35f);
        if (auto* p = apvts.getParameter("vocal_dyn_deesser")) p->setValueNotifyingHost(0.45f);
        if (auto* p = apvts.getParameter("vocal_dyn_grit")) p->setValueNotifyingHost(0.10f); // Gentle warmth 10%
        if (auto* p = apvts.getParameter("vocal_space_delay_mix")) p->setValueNotifyingHost(0.20f);
        if (auto* p = apvts.getParameter("vocal_space_reverb_mix")) p->setValueNotifyingHost(0.25f); // Vocal Plate 25%
        if (auto* p = apvts.getParameter("vocal_space_duck_amount")) p->setValueNotifyingHost(0.50f);
    }
    else if (mode == 2) // BACKING VOCALS / HARMONIES (Бэки, даблы, пачки, кричалки)
    {
        if (auto* p = apvts.getParameter("vocal_hpf_freq")) p->setValueNotifyingHost(p->convertTo0to1(145.0f));
        if (auto* p = apvts.getParameter("vocal_input_trim")) p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        if (auto* p = apvts.getParameter("backing_spread")) p->setValueNotifyingHost(1.0f); // 70% L/R Stereo Spread
        if (auto* p = apvts.getParameter("vocal_eq_mud")) p->setValueNotifyingHost(p->convertTo0to1(3.5f));
        if (auto* p = apvts.getParameter("vocal_eq_forward")) p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        if (auto* p = apvts.getParameter("vocal_eq_clarity")) p->setValueNotifyingHost(p->convertTo0to1(0.5f));
        if (auto* p = apvts.getParameter("vocal_eq_bright_sand")) p->setValueNotifyingHost(0.25f);
        if (auto* p = apvts.getParameter("vocal_eq_bite_air")) p->setValueNotifyingHost(p->convertTo0to1(1.5f));
        if (auto* p = apvts.getParameter("vocal_eq_high_cut")) p->setValueNotifyingHost(p->convertTo0to1(13000.0f)); // 13.0 kHz Backing Cut
        if (auto* p = apvts.getParameter("vocal_dyn_comp1")) p->setValueNotifyingHost(0.70f); // Deep Brickwall Leveler
        if (auto* p = apvts.getParameter("vocal_dyn_comp2")) p->setValueNotifyingHost(0.55f);
        if (auto* p = apvts.getParameter("vocal_dyn_deesser")) p->setValueNotifyingHost(0.75f); // Deep -12 dB De-Esser
        if (auto* p = apvts.getParameter("vocal_dyn_grit")) p->setValueNotifyingHost(0.00f);
        if (auto* p = apvts.getParameter("vocal_space_delay_mix")) p->setValueNotifyingHost(0.30f);
        if (auto* p = apvts.getParameter("vocal_space_reverb_mix")) p->setValueNotifyingHost(0.35f); // Lush Hall 35%
        if (auto* p = apvts.getParameter("vocal_space_duck_amount")) p->setValueNotifyingHost(0.65f);
    }
}

void VocalFixAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = (sampleRate > 0.0) ? sampleRate : 44100.0;
    std::fill(historyL.begin(), historyL.end(), 0.0f);
    std::fill(historyR.begin(), historyR.end(), 0.0f);
    historyWritePos.store(0, std::memory_order_relaxed);

    satInScratchBuffer.setSize(2, std::max(samplesPerBlock, 2048));

    vocalRiderZeroUi.prepare(sampleRate, samplesPerBlock);
    startStage.prepare(sampleRate, samplesPerBlock);
    autoDoubler.prepare(sampleRate, samplesPerBlock);
    equalizer.prepare(sampleRate, samplesPerBlock);
    dynamics.prepare(sampleRate, samplesPerBlock);
    backingDucker.prepare(sampleRate, samplesPerBlock);
    spaceDelay.prepare(sampleRate, samplesPerBlock);
    masterOutput.prepare(sampleRate, samplesPerBlock);
    commercialSuite.prepare(sampleRate, samplesPerBlock);

    setLatencySamples(0);

    vcaGainSmoothed.reset(sampleRate, 0.020);
    vcaGainSmoothed.setCurrentAndTargetValue(1.0f);
    auto initVcaGrp = vocalModeToVcaGroup(activeMode.load(std::memory_order_relaxed));
    if (initVcaGrp != AsanovSound::VcaGroupId::None)
        AsanovSound::InterPluginGlobalHub::getInstance().registerVcaInstance(initVcaGrp);
}

void VocalFixAudioProcessor::releaseResources()
{
    vocalRiderZeroUi.reset();
    startStage.reset();
    autoDoubler.reset();
    equalizer.reset();
    dynamics.reset();
    backingDucker.reset();
    spaceDelay.reset();
    masterOutput.reset();
    commercialSuite.reset();
}

bool VocalFixAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainIn = layouts.getMainInputChannelSet();
    const auto& mainOut = layouts.getMainOutputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    if (mainIn != juce::AudioChannelSet::mono() && mainIn != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void VocalFixAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (auto* mem = AsanovSound::InterPluginOfflineScanner::getInstance().getSharedMemory())
    {
        if (mem->state == static_cast<int>(AsanovSound::OfflineScannerState::Scanning))
            AsanovSound::InterPluginOfflineScanner::getInstance().checkAndPerformScanIfNeeded();
    }

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples == 0 || numChannels == 0)
        return;

    // Check Global Bypass
    if (pBypass != nullptr && pBypass->load(std::memory_order_relaxed) > 0.5f)
        return;

    // Ensure mono-in is mirrored to stereo buffer if DAW provides stereo out
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() >= 2)
    {
        buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
    }

    const int mode = activeMode.load(std::memory_order_relaxed);

    // Record raw input into rolling history ring buffer for zero-playback offline analysis
    if (!historyL.empty())
    {
        int writePos = historyWritePos.load(std::memory_order_relaxed);
        const float* inL = buffer.getReadPointer(0);
        const float* inR = (numChannels > 1) ? buffer.getReadPointer(1) : inL;
        for (int i = 0; i < numSamples; ++i)
        {
            const int idx = (writePos + i) % HistoryLength;
            historyL[(size_t)idx] = inL[i];
            historyR[(size_t)idx] = inR[i];
        }
        historyWritePos.store((writePos + numSamples) % HistoryLength, std::memory_order_relaxed);
    }

    // Check mono output routing error & input overload
    const bool requiresStereo = (mode == 2);
    hasMonoRoutingError.store(requiresStereo && (getTotalNumOutputChannels() < 2), std::memory_order_relaxed);

    float inMag = buffer.getMagnitude(0, 0, numSamples);
    if (numChannels > 1) inMag = std::max(inMag, buffer.getMagnitude(1, 0, numSamples));
    if (inMag > 0.94406f) // -0.5 dBFS
    {
        hasInputOverload.store(true, std::memory_order_relaxed);
        inputOverloadHoldSamples = (int)(getSampleRate() * 1.5);
    }
    else if (inputOverloadHoldSamples > 0)
    {
        inputOverloadHoldSamples -= numSamples;
        if (inputOverloadHoldSamples <= 0)
        {
            inputOverloadHoldSamples = 0;
            hasInputOverload.store(false, std::memory_order_relaxed);
        }
    }

    if (++globalHubHeartbeatCounter >= 64)
    {
        globalHubHeartbeatCounter = 0;
        AsanovSound::InterPluginGlobalHub::getInstance().updateHealthStatus(
            globalHubInstanceId,
            hasMonoRoutingError.load(std::memory_order_relaxed),
            hasInputOverload.load(std::memory_order_relaxed),
            mode,
            false,
            isTrackCalibrated.load(std::memory_order_relaxed));
    }

    // 0. ZERO-UI VOCAL RIDER (Waves-style Range 24 dB / Fast, 0 latency, BEFORE StartStage & Dynamics)
    vocalRiderZeroUi.setMode(mode);
    vocalRiderZeroUi.process(buffer);

    // 1. START STAGE (Trim, Low Cut HPF)
    float trim = pInputTrim ? pInputTrim->load(std::memory_order_relaxed) : 0.0f;
    // HPF is strictly hardwired per vocal mode: Extreme: 110 Hz, Melodic: 85 Hz, Backing: 145 Hz
    const float hpf = (mode == 0) ? 110.0f : ((mode == 1) ? 85.0f : 145.0f);
    startStage.setParameters(trim, hpf, mode, false);
    startStage.process(buffer);

    // 2. HIDDEN AUTO-DOUBLER (Zero-UI Mono-Compatible Micro-Doubler)
    bool spread = pBackingSpread ? (pBackingSpread->load(std::memory_order_relaxed) > 0.5f) : true;
    autoDoubler.setMode(mode, spread);
    autoDoubler.process(buffer);

    // 2.5. COMMERCIAL SUITE: Module 1 - Dynamic Boxiness (320 Hz) & Nasal (950 Hz) Tamer
    commercialSuite.processPreEQ(buffer);

    // 3. EQUALIZER
    float mud = pEqMud ? pEqMud->load(std::memory_order_relaxed) : 0.0f;
    float fwd = pEqForward ? pEqForward->load(std::memory_order_relaxed) : 0.0f;
    float clr = pEqClarity ? pEqClarity->load(std::memory_order_relaxed) : 0.0f;
    float brightSand = pEqBrightSand ? pEqBrightSand->load(std::memory_order_relaxed) : 0.25f;
    float bite = pEqBiteAir ? pEqBiteAir->load(std::memory_order_relaxed) : 0.0f;
    // High Cut is strictly hardwired per vocal mode: Extreme/Melodic: 16 kHz, Backing: 13.0 kHz
    const float hCut = (mode == 2) ? 13000.0f : 16000.0f;
    equalizer.setParameters(mode, -mud, fwd, clr, brightSand, bite, hCut);
    equalizer.process(buffer);

    // 4. DYNAMICS (Zero-UI Opto Leveler + VCA Fast Transient, Split-Band De-Esser 6.5-11 kHz, Grit)
    float deEss = pDynDeEsser ? pDynDeEsser->load(std::memory_order_relaxed) : 0.4f;
    float grit = pDynGrit ? pDynGrit->load(std::memory_order_relaxed) : 0.0f;
    dynamics.setParameters(mode, deEss, grit);

    // Capture dry input for saturation visualizer before dynamic saturation
    if (satInScratchBuffer.getNumSamples() >= numSamples)
    {
        for (int ch = 0; ch < std::min(numChannels, satInScratchBuffer.getNumChannels()); ++ch)
            satInScratchBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);
    }

    dynamics.process(buffer);

    // 4.2. COMMERCIAL SUITE: Modules 2, 3, 4 (Warm Chest Exciter, Air Exciter >7.5 kHz + Shimmer, 1176 Smash Bus)
    commercialSuite.processParallelSuite(buffer, mode, brightSand);

    // Push input and saturated output to visualizer buffer
    if (satInScratchBuffer.getNumSamples() >= numSamples)
    {
        satVisualizerBuffer.push(satInScratchBuffer.getReadPointer(0),
                                 numChannels > 1 ? satInScratchBuffer.getReadPointer(1) : nullptr,
                                 buffer.getReadPointer(0),
                                 numChannels > 1 ? buffer.getReadPointer(1) : nullptr,
                                 numSamples);
    }

    // 4.5. Inter-Plugin Lead-to-Backing Sidechain Ducking
    if (mode == 0 || mode == 1) // AGGRESSIVE or MELODIC: Transmitters
    {
        // Read dry/formed lead signal BEFORE space delay and reverb send
        float blockPeak = buffer.getMagnitude(0, numSamples);
        float blockRms = buffer.getRMSLevel(0, 0, numSamples);
        if (numChannels > 1)
        {
            blockPeak = std::max(blockPeak, buffer.getMagnitude(1, numSamples));
            blockRms = std::max(blockRms, buffer.getRMSLevel(1, 0, numSamples));
        }
        InterPluginVocalBus::getInstance().pushLeadVocalBlock(blockPeak, blockRms);
    }
    else if (mode == 2) // BACKING / HARMONY: Receiver
    {
        // Autonomous Two-Stage Ducking (Dynamic Formant Bell 2.0 kHz + Broadband Ducking)
        backingDucker.process(buffer);
    }

    // 5. SPACE / DELAY (Zero-UI Slapback/Ping-Pong Delay + MasterFIX Reverb Send)
    double currentBpm = 120.0;
    if (auto* playHead = getPlayHead())
    {
        if (auto posOpt = playHead->getPosition())
        {
            if (posOpt->getBpm().hasValue() && *posOpt->getBpm() > 30.0 && *posOpt->getBpm() < 360.0)
                currentBpm = *posOpt->getBpm();
        }
    }
    spaceDelay.setMode(mode);
    spaceDelay.process(buffer, currentBpm);

    // 5. MASTER OUTPUT (Volume, Meter Falloff)
    float outGain = pMasterGain ? pMasterGain->load(std::memory_order_relaxed) : 0.0f;
    masterOutput.setOutputGainDb(outGain);
    masterOutput.process(buffer);

    // MasterFIX Smart VCA Group Trim Offset & Telemetry
    auto vcaGrp = vocalModeToVcaGroup(mode);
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

    // Final True-Peak Soft-Clipper (-2.5 dBFS knee to -1.0 dBFS ceiling) strictly AFTER Output Gain & VCA trim
    masterOutput.applyFinalSoftClipAndTelemetry(buffer);

    // Telemetry for Oscilloscope
    latestSample.store(buffer.getSample(0, 0), std::memory_order_relaxed);
}

void VocalFixAudioProcessor::executeOfflineAnalysis(float& outDetectedPeakDb, float& outTargetPeakDb, float& outCalculatedTrimDb)
{
    const float* channelPtrs[2] = { historyL.data(), historyR.data() };
    AsanovSound::InterPluginOfflineScanner::analyzeTrackOffline(
        AsanovSound::PluginSuiteType::VocalFIX,
        getSubMode(),
        0,
        trackName,
        channelPtrs,
        2,
        HistoryLength,
        static_cast<float>(currentSampleRate),
        1,
        outDetectedPeakDb,
        outTargetPeakDb,
        outCalculatedTrimDb,
        instanceId
    );
}

void VocalFixAudioProcessor::applyOfflineTrim(float calculatedTrimDb)
{
    isTrackCalibrated.store(true, std::memory_order_relaxed);
    if (auto* p = apvts.getParameter("vocal_input_trim"))
        p->setValueNotifyingHost(p->convertTo0to1(calculatedTrimDb));
}

void VocalFixAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("hasManualModuleSelection", hasManualModuleSelection.load(std::memory_order_relaxed), nullptr);
    state.setProperty("hasAutoRoutedOnce", hasAutoRoutedOnce.load(std::memory_order_relaxed), nullptr);
    state.setProperty("activeMode", activeMode.load(std::memory_order_relaxed), nullptr);
    state.setProperty("isConfigured", isTrackConfigured.load(std::memory_order_relaxed), nullptr);
    state.setProperty("activeTab", activeTab.load(std::memory_order_relaxed), nullptr);
    state.setProperty("language", currentLanguage.load(std::memory_order_relaxed), nullptr);
    state.setProperty("currentPresetIndex", currentPresetIndex.load(std::memory_order_relaxed), nullptr);
    state.setProperty("isUserModified", isUserModified.load(std::memory_order_relaxed), nullptr);
    state.setProperty("presetIndex", currentPresetIndex.load(std::memory_order_relaxed), nullptr);

    {
        const juce::ScopedLock sl(customStateLock);
        if (hasCustomPresetState.load(std::memory_order_relaxed) && !customParamMap.empty())
        {
            juce::ValueTree customTree("CUSTOM_PRESET_MAP");
            for (const auto& [paramId, normVal] : customParamMap)
            {
                customTree.setProperty(paramId, (double)normVal, nullptr);
            }
            state.addChild(customTree, -1, nullptr);
        }
    }

    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void VocalFixAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const bool fromHistory = historyManager.isCurrentlyRestoring();
    isRestoringHostState.store(true, std::memory_order_release);
    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);

    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto vt = juce::ValueTree::fromXml(*xmlState);
        apvts.replaceState(vt);
        hasManualModuleSelection.store(vt.getProperty("hasManualModuleSelection", false), std::memory_order_relaxed);
        hasAutoRoutedOnce.store(vt.getProperty("hasAutoRoutedOnce", false), std::memory_order_relaxed);
        if (vt.hasProperty("activeMode"))
            setActiveMode((int)vt.getProperty("activeMode"), false);
        if (vt.hasProperty("isConfigured"))
            isTrackConfigured.store((bool)vt.getProperty("isConfigured"), std::memory_order_relaxed);
        if (vt.hasProperty("activeTab"))
            activeTab.store((int)vt.getProperty("activeTab"), std::memory_order_relaxed);
        if (vt.hasProperty("language"))
            currentLanguage.store((int)vt.getProperty("language"), std::memory_order_relaxed);
        if (vt.hasProperty("presetIndex"))
            currentPresetIndex.store((int)vt.getProperty("presetIndex"), std::memory_order_relaxed);
        if (vt.hasProperty("isUserModified"))
            isUserModified.store((bool)vt.getProperty("isUserModified"), std::memory_order_relaxed);

        auto customTree = vt.getChildWithName("CUSTOM_PRESET_MAP");
        if (customTree.isValid())
        {
            const juce::ScopedLock sl(customStateLock);
            customParamMap.clear();
            for (int i = 0; i < customTree.getNumProperties(); ++i)
            {
                auto name = customTree.getPropertyName(i);
                float val = (float)(double)customTree.getProperty(name);
                customParamMap[name.toString()] = val;
            }
            hasCustomPresetState.store(true, std::memory_order_release);
        }

        lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);
    }

    isRestoringHostState.store(false, std::memory_order_release);
    if (!fromHistory)
        historyManager.resetBaseline();
}

const juce::String VocalFixAudioProcessor::getName() const { return "RockFIX Vocal"; }
bool VocalFixAudioProcessor::acceptsMidi() const { return false; }
bool VocalFixAudioProcessor::producesMidi() const { return false; }
bool VocalFixAudioProcessor::isMidiEffect() const { return false; }
double VocalFixAudioProcessor::getTailLengthSeconds() const { return 0.5; }
int VocalFixAudioProcessor::getNumPrograms() { return 1; }
int VocalFixAudioProcessor::getCurrentProgram() { return 0; }
void VocalFixAudioProcessor::setCurrentProgram(int) {}
const juce::String VocalFixAudioProcessor::getProgramName(int) { return {}; }
void VocalFixAudioProcessor::changeProgramName(int, const juce::String&) {}
bool VocalFixAudioProcessor::hasEditor() const { return true; }
juce::AudioProcessorEditor* VocalFixAudioProcessor::createEditor()
{
    return new VocalFixAudioProcessorEditor(*this);
}

bool VocalFixAudioProcessor::isTimbralOrStyleParameter(const juce::String& paramId) noexcept
{
    if (paramId == "vocal_mode" ||
        paramId == "master_bypass" ||
        paramId == "master_output_gain" ||
        paramId == "output_gain" ||
        paramId == "vocal_input_trim" ||
        paramId == "input_trim_db" ||
        paramId == "backing_spread" ||
        paramId == "active_tab" ||
        paramId == "isConfigured" ||
        paramId.containsIgnoreCase("meter"))
    {
        return false;
    }
    return true;
}

void VocalFixAudioProcessor::applyGenreSnapshot(int genreIndex)
{
    if (genreIndex < 0 || genreIndex >= 6) return;

    if (currentPresetIndex.load(std::memory_order_relaxed) == 6 || isUserModified.load(std::memory_order_relaxed))
    {
        saveCustomPresetState();
    }

    isApplyingGlobalSnapshot.store(true, std::memory_order_relaxed);

    if (genreIndex == 0) // Studio Tight
    {
        if (auto* p = apvts.getParameter("vocal_eq_forward")) p->setValueNotifyingHost(p->convertTo0to1(1.5f));
        if (auto* p = apvts.getParameter("vocal_eq_clarity")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
        if (auto* p = apvts.getParameter("vocal_eq_bright_sand")) p->setValueNotifyingHost(0.25f);
        if (auto* p = apvts.getParameter("vocal_eq_bite_air")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
        if (auto* p = apvts.getParameter("vocal_dyn_comp1")) p->setValueNotifyingHost(0.60f);
        if (auto* p = apvts.getParameter("vocal_dyn_comp2")) p->setValueNotifyingHost(0.50f);
        if (auto* p = apvts.getParameter("vocal_dyn_grit")) p->setValueNotifyingHost(0.0f);
    }
    else if (genreIndex == 1) // Modern Rock
    {
        if (auto* p = apvts.getParameter("vocal_eq_forward")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
        if (auto* p = apvts.getParameter("vocal_eq_clarity")) p->setValueNotifyingHost(p->convertTo0to1(2.5f));
        if (auto* p = apvts.getParameter("vocal_eq_bright_sand")) p->setValueNotifyingHost(0.30f);
        if (auto* p = apvts.getParameter("vocal_eq_bite_air")) p->setValueNotifyingHost(p->convertTo0to1(3.0f));
        if (auto* p = apvts.getParameter("vocal_dyn_comp1")) p->setValueNotifyingHost(0.60f);
        if (auto* p = apvts.getParameter("vocal_dyn_comp2")) p->setValueNotifyingHost(0.55f);
        if (auto* p = apvts.getParameter("vocal_dyn_grit")) p->setValueNotifyingHost(0.15f);
    }
    else if (genreIndex == 2) // Punchy Metal
    {
        if (auto* p = apvts.getParameter("vocal_eq_forward")) p->setValueNotifyingHost(p->convertTo0to1(3.5f));
        if (auto* p = apvts.getParameter("vocal_eq_clarity")) p->setValueNotifyingHost(p->convertTo0to1(3.0f));
        if (auto* p = apvts.getParameter("vocal_eq_bright_sand")) p->setValueNotifyingHost(0.25f);
        if (auto* p = apvts.getParameter("vocal_eq_bite_air")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
        if (auto* p = apvts.getParameter("vocal_dyn_comp1")) p->setValueNotifyingHost(0.70f);
        if (auto* p = apvts.getParameter("vocal_dyn_comp2")) p->setValueNotifyingHost(0.65f);
        if (auto* p = apvts.getParameter("vocal_dyn_grit")) p->setValueNotifyingHost(0.40f);
    }
    else if (genreIndex == 3) // Pop-Punk
    {
        if (auto* p = apvts.getParameter("vocal_eq_forward")) p->setValueNotifyingHost(p->convertTo0to1(2.5f));
        if (auto* p = apvts.getParameter("vocal_eq_clarity")) p->setValueNotifyingHost(p->convertTo0to1(3.5f));
        if (auto* p = apvts.getParameter("vocal_eq_bright_sand")) p->setValueNotifyingHost(0.35f);
        if (auto* p = apvts.getParameter("vocal_eq_bite_air")) p->setValueNotifyingHost(p->convertTo0to1(3.5f));
        if (auto* p = apvts.getParameter("vocal_dyn_comp1")) p->setValueNotifyingHost(0.65f);
        if (auto* p = apvts.getParameter("vocal_dyn_comp2")) p->setValueNotifyingHost(0.60f);
        if (auto* p = apvts.getParameter("vocal_dyn_grit")) p->setValueNotifyingHost(0.10f);
    }
    else if (genreIndex == 4) // Vintage Warm
    {
        if (auto* p = apvts.getParameter("vocal_eq_forward")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
        if (auto* p = apvts.getParameter("vocal_eq_clarity")) p->setValueNotifyingHost(p->convertTo0to1(0.5f));
        if (auto* p = apvts.getParameter("vocal_eq_bright_sand")) p->setValueNotifyingHost(0.15f);
        if (auto* p = apvts.getParameter("vocal_eq_bite_air")) p->setValueNotifyingHost(p->convertTo0to1(0.0f));
        if (auto* p = apvts.getParameter("vocal_dyn_comp1")) p->setValueNotifyingHost(0.45f);
        if (auto* p = apvts.getParameter("vocal_dyn_comp2")) p->setValueNotifyingHost(0.40f);
        if (auto* p = apvts.getParameter("vocal_dyn_grit")) p->setValueNotifyingHost(0.20f);
    }
    else if (genreIndex == 5) // Acoustic Ballad
    {
        if (auto* p = apvts.getParameter("vocal_eq_forward")) p->setValueNotifyingHost(p->convertTo0to1(0.5f));
        if (auto* p = apvts.getParameter("vocal_eq_clarity")) p->setValueNotifyingHost(p->convertTo0to1(1.5f));
        if (auto* p = apvts.getParameter("vocal_eq_bright_sand")) p->setValueNotifyingHost(0.25f);
        if (auto* p = apvts.getParameter("vocal_eq_bite_air")) p->setValueNotifyingHost(p->convertTo0to1(1.5f));
        if (auto* p = apvts.getParameter("vocal_dyn_comp1")) p->setValueNotifyingHost(0.35f);
        if (auto* p = apvts.getParameter("vocal_dyn_comp2")) p->setValueNotifyingHost(0.30f);
        if (auto* p = apvts.getParameter("vocal_dyn_grit")) p->setValueNotifyingHost(0.0f);
    }

    currentPresetIndex.store(genreIndex, std::memory_order_relaxed);
    isUserModified.store(false, std::memory_order_relaxed);
    lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);
    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    isApplyingGlobalSnapshot.store(false, std::memory_order_relaxed);
    AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(globalHubInstanceId, false, genreIndex);
}

void VocalFixAudioProcessor::saveCustomPresetState()
{
    const juce::ScopedLock sl(customStateLock);
    customParamMap.clear();
    for (auto* param : getParameters())
    {
        if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*>(param))
        {
            juce::String pid = p->paramID;
            if (pid != "master_bypass")
            {
                customParamMap[pid] = p->getValue();
            }
        }
    }
    hasCustomPresetState.store(true, std::memory_order_release);
}

void VocalFixAudioProcessor::restoreCustomPresetState()
{
    if (!hasCustomPresetState.load(std::memory_order_relaxed))
        return;

    isApplyingGlobalSnapshot.store(true, std::memory_order_relaxed);
    {
        const juce::ScopedLock sl(customStateLock);
        for (const auto& [pid, normVal] : customParamMap)
        {
            if (pid == "master_bypass")
                continue;

            if (auto* p = apvts.getParameter(pid))
            {
                p->setValueNotifyingHost(normVal);
            }
        }
    }
    currentPresetIndex.store(6, std::memory_order_relaxed);
    isUserModified.store(true, std::memory_order_relaxed);
    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    isApplyingGlobalSnapshot.store(false, std::memory_order_relaxed);
}

} // namespace AsanovSound

// Juce C++ Factory
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AsanovSound::VocalFixAudioProcessor();
}

