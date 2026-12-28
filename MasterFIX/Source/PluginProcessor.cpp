#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common/InstanceRegistry.h"

juce::AudioProcessorValueTreeState::ParameterLayout MasterFixAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Master Bypass
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "master_bypass", 1 },
        "Master Bypass",
        false
    ));

    // Master Output Gain (-60 dB to +12 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "output_gain", 1 },
        "Master Output",
        juce::NormalisableRange<float>(-60.0f, 12.0f, 0.1f),
        0.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String(val, 1) + " dB"; },
        [](const juce::String& s) { return s.getFloatValue(); }
    ));

    // Active Tab (0 = START, 1 = REVERB, 2 = EQ, 3 = COMP, 4 = LIMIT, 5 = CLIP)
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID { "active_tab", 1 },
        "Active Tab",
        0, 5, 0
    ));

    // Reverb Enable ([ ON ] / [ OFF ])
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "reverb_enable", 1 },
        "Reverb Enable",
        true
    ));

    // Reverb Space Size (0 = Small, 1 = Medium [Default], 2 = Large)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "reverb_size", 1 },
        "Space Size",
        juce::StringArray { "Small", "Medium", "Large" },
        1
    ));

    // Reverb Space Amount / Blend (-60.0 dB to 0.0 dB, default -14.0 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "reverb_space_amount", 1 },
        "Space Amount",
        juce::NormalisableRange<float>(-60.0f, 0.0f, 0.1f),
        -14.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return (val <= -59.5f) ? "-inf dB" : (juce::String(val, 1) + " dB"); },
        [](const juce::String& s) { return s.getFloatValue(); }
    ));

    // Master Foundation Genre Profile (0 = Modern Metal / Core, 1 = Hard / Radio Rock [Default], 2 = Vintage / Indie / Stoner)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "genre_profile", 1 },
        "Genre Profile",
        juce::StringArray { "MODERN METAL / CORE", "HARD / RADIO ROCK", "VINTAGE / INDIE / STONER" },
        1
    ));

    // Clean Mud Macro Fader (0.0 dB to 3.0 dB depth, default 0.0 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "clean_mud", 1 },
        "Clean Mud",
        juce::NormalisableRange<float>(0.0f, 3.0f, 0.1f),
        0.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float val, int) {
            if (val < 0.05f) return juce::String("0.0 dB");
            return "-" + juce::String(val, 1) + " dB";
        },
        [](const juce::String& s) { return std::abs(s.getFloatValue()); }
    ));

    // Stereo Air Macro Fader (0.0 dB to 3.0 dB boost, default 0.0 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "stereo_air", 1 },
        "Stereo Air",
        juce::NormalisableRange<float>(0.0f, 3.0f, 0.1f),
        0.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float val, int) {
            if (val < 0.05f) return juce::String("0.0 dB");
            return "+" + juce::String(val, 1) + " dB";
        },
        [](const juce::String& s) { return s.getFloatValue(); }
    ));

    // Auto-Chorus Lift Enable ([ ON ] / [ OFF ], default = true)
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "auto_chorus_lift_enable", 1 },
        "Auto-Chorus Lift Enable",
        true
    ));

    // Master Pump Mode Selector (0 = OFF, 1 = NATURAL, 2 = MODERN, 3 = HEAVY, default = 0 OFF)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "master_pump_mode", 1 },
        "Master Pump Mode",
        juce::StringArray { "OFF", "NATURAL", "MODERN", "HEAVY" },
        0
    ));

    // Auto Master Balance Selector (0 = OFF, 1 = SOFT, 2 = MATCH, default = 0 OFF)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "auto_balance_mode", 1 },
        "Auto Balance Mode",
        juce::StringArray { "OFF", "SOFT", "MATCH" },
        0
    ));

    // 8 Smart VCA Group Trim Offset Parameters (-24.0 dB .. +6.0 dB, default 0.0 dB) + Mute & Solo
    for (int i = 0; i < (int)AsanovSound::VcaGroupId::Count; ++i)
    {
        auto grp = static_cast<AsanovSound::VcaGroupId>(i);
        const char* paramId = AsanovSound::getVcaParamId(grp);
        const char* paramName = AsanovSound::getVcaGroupName(grp);
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { paramId, 1 },
            juce::String(paramName) + " VCA Trim",
            juce::NormalisableRange<float>(-24.0f, 6.0f, 0.1f),
            0.0f,
            juce::String(),
            juce::AudioProcessorParameter::genericParameter,
            [](float val, int) { return juce::String(val, 1) + " dB"; },
            [](const juce::String& s) { return s.getFloatValue(); }
        ));

        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { juce::String(paramId) + "_mute", 1 },
            juce::String(paramName) + " Mute",
            false
        ));

        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID { juce::String(paramId) + "_solo", 1 },
            juce::String(paramName) + " Solo",
            false
        ));
    }

    // Reverb Mute & Solo
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "reverb_mute", 1 },
        "Reverb Mute",
        false
    ));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "reverb_solo", 1 },
        "Reverb Solo",
        false
    ));

    return { params.begin(), params.end() };
}

MasterFixAudioProcessor::MasterFixAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    instanceUniqueId = static_cast<uint32_t>(juce::Random::getSystemRandom().nextInt(0x7fffffff));

    masterBypassParam = apvts.getRawParameterValue("master_bypass");
    outputGainParam   = apvts.getRawParameterValue("output_gain");
    reverbEnableParam = apvts.getRawParameterValue("reverb_enable");
    reverbSizeParam   = apvts.getRawParameterValue("reverb_size");
    reverbAmountParam = apvts.getRawParameterValue("reverb_space_amount");
    reverbMuteParam   = apvts.getRawParameterValue("reverb_mute");
    reverbSoloParam   = apvts.getRawParameterValue("reverb_solo");
    genreProfileParam = apvts.getRawParameterValue("genre_profile");
    cleanMudParam     = apvts.getRawParameterValue("clean_mud");
    stereoAirParam    = apvts.getRawParameterValue("stereo_air");
    autoChorusLiftParam = apvts.getRawParameterValue("auto_chorus_lift_enable");
    masterPumpModeParam = apvts.getRawParameterValue("master_pump_mode");
    autoBalanceModeParam = apvts.getRawParameterValue("auto_balance_mode");

    apvts.addParameterListener("master_bypass", this);
    apvts.addParameterListener("output_gain", this);
    apvts.addParameterListener("reverb_enable", this);
    apvts.addParameterListener("reverb_size", this);
    apvts.addParameterListener("reverb_space_amount", this);
    apvts.addParameterListener("reverb_mute", this);
    apvts.addParameterListener("reverb_solo", this);
    apvts.addParameterListener("genre_profile", this);
    apvts.addParameterListener("clean_mud", this);
    apvts.addParameterListener("stereo_air", this);
    apvts.addParameterListener("auto_chorus_lift_enable", this);
    apvts.addParameterListener("master_pump_mode", this);
    apvts.addParameterListener("auto_balance_mode", this);

    for (int i = 0; i < (int)AsanovSound::VcaGroupId::Count; ++i)
    {
        auto grp = static_cast<AsanovSound::VcaGroupId>(i);
        const char* paramId = AsanovSound::getVcaParamId(grp);
        apvts.addParameterListener(paramId, this);
        apvts.addParameterListener(juce::String(paramId) + "_mute", this);
        apvts.addParameterListener(juce::String(paramId) + "_solo", this);
    }

    updateAllVcaGains();

    historyL.resize(HistoryLength, 0.0f);
    historyR.resize(HistoryLength, 0.0f);

    MasterFixCommon::InstanceRegistry::getInstance().registerInstance(this);
    lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);
    AsanovSound::InterPluginOfflineScanner::getInstance().registerClient(this);

    apvts.state.addListener(this);
    historyManager.bind(
        [this](juce::MemoryBlock& mb) { getStateInformation(mb); },
        [this](const void* data, int sizeInBytes) { setStateInformation(data, sizeInBytes); }
    );
}

MasterFixAudioProcessor::~MasterFixAudioProcessor()
{
    historyManager.unbind();
    apvts.state.removeListener(this);

    AsanovSound::InterPluginOfflineScanner::getInstance().unregisterClient(this);
    MasterFixCommon::InstanceRegistry::getInstance().unregisterInstance(this);

    apvts.removeParameterListener("master_bypass", this);
    apvts.removeParameterListener("output_gain", this);
    apvts.removeParameterListener("reverb_enable", this);
    apvts.removeParameterListener("reverb_size", this);
    apvts.removeParameterListener("reverb_space_amount", this);
    apvts.removeParameterListener("reverb_mute", this);
    apvts.removeParameterListener("reverb_solo", this);
    apvts.removeParameterListener("genre_profile", this);
    apvts.removeParameterListener("clean_mud", this);
    apvts.removeParameterListener("stereo_air", this);
    apvts.removeParameterListener("auto_chorus_lift_enable", this);
    apvts.removeParameterListener("master_pump_mode", this);
    apvts.removeParameterListener("auto_balance_mode", this);

    for (int i = 0; i < (int)AsanovSound::VcaGroupId::Count; ++i)
    {
        auto grp = static_cast<AsanovSound::VcaGroupId>(i);
        const char* paramId = AsanovSound::getVcaParamId(grp);
        apvts.removeParameterListener(paramId, this);
        apvts.removeParameterListener(juce::String(paramId) + "_mute", this);
        apvts.removeParameterListener(juce::String(paramId) + "_solo", this);
    }
}

void MasterFixAudioProcessor::setAutoChorusLiftEnabled(bool enabled)
{
    if (auto* p = apvts.getParameter("auto_chorus_lift_enable"))
        p->setValueNotifyingHost(enabled ? 1.0f : 0.0f);
    if (autoChorusLiftParam != nullptr)
        autoChorusLiftParam->store(enabled ? 1.0f : 0.0f, std::memory_order_relaxed);
}

void MasterFixAudioProcessor::setMasterPumpMode(int modeIdx)
{
    const int clamped = std::clamp(modeIdx, 0, 3);
    if (auto* p = apvts.getParameter("master_pump_mode"))
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(clamped)));
    if (masterPumpModeParam != nullptr)
        masterPumpModeParam->store(static_cast<float>(clamped), std::memory_order_relaxed);
}

void MasterFixAudioProcessor::setAutoBalanceMode(int modeIdx)
{
    const int clamped = std::clamp(modeIdx, 0, 2);
    if (auto* p = apvts.getParameter("auto_balance_mode"))
        p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(clamped)));
    if (autoBalanceModeParam != nullptr)
        autoBalanceModeParam->store(static_cast<float>(clamped), std::memory_order_relaxed);
}

void MasterFixAudioProcessor::parameterChanged(const juce::String& parameterID, float)
{
    if (parameterID.startsWith("vca_gain_") || parameterID.startsWith("reverb_"))
    {
        updateAllVcaGains();
    }

    if (historyManager.isCurrentlyRestoring() || isRestoringHostState.load(std::memory_order_acquire))
        return;

    historyManager.markDirty();

    if (!isApplyingPreset.load(std::memory_order_relaxed))
    {
        int64_t now = juce::Time::currentTimeMillis();
        if (now - lastPresetAppliedTimeMs.load(std::memory_order_relaxed) >= 800)
        {
            if (parameterID == "genre_profile" || parameterID == "clean_mud" ||
                parameterID == "stereo_air" || parameterID == "reverb_size" ||
                parameterID == "reverb_space_amount")
            {
                currentPreset.store(6, std::memory_order_relaxed);
                isUserModified.store(true, std::memory_order_relaxed);
                saveCustomPresetState();
            }
        }
    }
}

void MasterFixAudioProcessor::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property)
{
    if (historyManager.isCurrentlyRestoring() || isRestoringHostState.load(std::memory_order_acquire))
        return;

    if (property == juce::Identifier("value"))
        historyManager.markDirty();
}

void MasterFixAudioProcessor::updateAllVcaGains()
{
    bool anySolo = false;
    for (int i = 0; i < (int)AsanovSound::VcaGroupId::Count; ++i)
    {
        auto grp = static_cast<AsanovSound::VcaGroupId>(i);
        auto* soloParam = apvts.getRawParameterValue(juce::String(AsanovSound::getVcaParamId(grp)) + "_solo");
        if (soloParam != nullptr && soloParam->load(std::memory_order_relaxed) > 0.5f)
        {
            anySolo = true;
            break;
        }
    }

    if (reverbSoloParam != nullptr && reverbSoloParam->load(std::memory_order_relaxed) > 0.5f)
        anySolo = true;

    for (int i = 0; i < (int)AsanovSound::VcaGroupId::Count; ++i)
    {
        auto grp = static_cast<AsanovSound::VcaGroupId>(i);
        auto* gainParam = apvts.getRawParameterValue(AsanovSound::getVcaParamId(grp));
        auto* muteParam = apvts.getRawParameterValue(juce::String(AsanovSound::getVcaParamId(grp)) + "_mute");
        auto* soloParam = apvts.getRawParameterValue(juce::String(AsanovSound::getVcaParamId(grp)) + "_solo");

        const float rawGain = gainParam ? gainParam->load(std::memory_order_relaxed) : 0.0f;
        const bool isMuted = muteParam && (muteParam->load(std::memory_order_relaxed) > 0.5f);
        const bool isSoloed = soloParam && (soloParam->load(std::memory_order_relaxed) > 0.5f);

        float effectiveGain = rawGain;
        if (anySolo)
        {
            if (!isSoloed || isMuted)
                effectiveGain = -144.0f;
        }
        else
        {
            if (isMuted)
                effectiveGain = -144.0f;
        }

        AsanovSound::InterPluginGlobalHub::getInstance().setGroupVcaGainDb(grp, effectiveGain);

        // Solo-Safe aux send level: preserves post-fader & explicit [M] Mute without killing sends when [S] Solo is active
        const float soloSafeSendDb = isMuted ? -144.0f : rawGain;
        AsanovSound::InterPluginReverbBus::getInstance().setGroupSendGainDb(i, soloSafeSendDb);
    }

    const bool revEn = (reverbEnableParam != nullptr && reverbEnableParam->load(std::memory_order_relaxed) > 0.5f);
    const bool revMut = (reverbMuteParam != nullptr && reverbMuteParam->load(std::memory_order_relaxed) > 0.5f);
    const bool revByp = (masterBypassParam != nullptr && masterBypassParam->load(std::memory_order_relaxed) > 0.5f);
    const float amtDb = (reverbAmountParam != nullptr) ? reverbAmountParam->load(std::memory_order_relaxed) : -14.0f;
    const bool effRevOn = revEn && !revMut && !revByp;
    const float revScale = (effRevOn && amtDb > -59.5f) ? std::pow(10.0f, (amtDb - (-14.0f)) / 20.0f) : 0.0f;
    AsanovSound::InterPluginReverbBus::getInstance().updateMasterReverbStatus(effRevOn, amtDb, revScale);
}

bool MasterFixAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::mono())
        return true;
    if (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo())
        return true;
    if (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::stereo())
        return true;

    return false;
}

void MasterFixAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    currentSamplesPerBlock = samplesPerBlock;

    std::fill(historyL.begin(), historyL.end(), 0.0f);
    std::fill(historyR.begin(), historyR.end(), 0.0f);
    historyWritePos.store(0, std::memory_order_relaxed);

    // Prepare Dual Reverb Engines and Abbey Road Filter
    shortPlateEngine.prepare(sampleRate, samplesPerBlock);
    longPlateEngine.prepare(sampleRate, samplesPerBlock);
    abbeyRoadFilter.prepare(sampleRate);
    vocalReverbFilter.prepare(sampleRate);
    masterFoundationDSP.prepare(sampleRate, samplesPerBlock);
    autoEngineerDSP.prepare(sampleRate, samplesPerBlock);
    masterPumpDSP.prepare(sampleRate, samplesPerBlock);
    outputLimiterDSP.prepare(sampleRate, samplesPerBlock);
    setLatencySamples(outputLimiterDSP.getLatency1xSamples());

    // Pre-allocate scratch buffers (2 channels, samplesPerBlock)
    snareBusBuffer.setSize(2, std::max(64, samplesPerBlock), false, false, true);
    shortBusBuffer.setSize(2, std::max(64, samplesPerBlock), false, false, true);
    vocalBusBuffer.setSize(2, std::max(64, samplesPerBlock), false, false, true);
    reverbWetBuffer.setSize(2, std::max(64, samplesPerBlock), false, false, true);

    // Initialize smoothed wet gain
    wetGainSmoothed.reset(sampleRate, 0.05); // 50ms smoothing
    const bool reverbOn = (reverbEnableParam != nullptr && reverbEnableParam->load() > 0.5f);
    const bool revMuted = (reverbMuteParam != nullptr && reverbMuteParam->load() > 0.5f);
    const float amountDb = (reverbAmountParam != nullptr) ? reverbAmountParam->load() : -14.0f;
    const float initGain = (reverbOn && !revMuted) ? juce::Decibels::decibelsToGain(amountDb) : 0.0f;
    wetGainSmoothed.setCurrentAndTargetValue(initGain);

    updateAllVcaGains();

    // Auto-Chorus Lift Smoothing & Trackers
    sideBoostDbSmoothed.reset(sampleRate, 0.45);
    sideBoostDbSmoothed.setCurrentAndTargetValue(0.0f);
    longPlateBoostDbSmoothed.reset(sampleRate, 0.45);
    longPlateBoostDbSmoothed.setCurrentAndTargetValue(0.0f);

    for (auto& t : groupTrackers)
    {
        t.shortTermLinear = 0.0f;
        t.baselineLinear = 0.0f;
    }
    masterTracker.shortTermLinear = 0.0f;
    masterTracker.baselineLinear = 0.0f;
    chorusHoldSamplesRemaining = 0;
    internalChorusActive = false;
    isChorusActiveTelemetry.store(false, std::memory_order_relaxed);

    isPrepared = true;
}

void MasterFixAudioProcessor::releaseResources()
{
    shortPlateEngine.reset();
    longPlateEngine.reset();
    abbeyRoadFilter.reset();
    vocalReverbFilter.reset();
    masterFoundationDSP.reset();
    autoEngineerDSP.reset();
    masterPumpDSP.reset();
    outputLimiterDSP.reset();

    sideBoostDbSmoothed.setCurrentAndTargetValue(0.0f);
    longPlateBoostDbSmoothed.setCurrentAndTargetValue(0.0f);
    isChorusActiveTelemetry.store(false, std::memory_order_relaxed);

    snareBusBuffer.setSize(0, 0);
    shortBusBuffer.setSize(0, 0);
    vocalBusBuffer.setSize(0, 0);
    reverbWetBuffer.setSize(0, 0);

    isPrepared = false;
}

void MasterFixAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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

    // 1. Check Master Hardware Bypass
    if (masterBypassParam != nullptr && masterBypassParam->load(std::memory_order_relaxed) > 0.5f)
    {
        AsanovSound::InterPluginReverbBus::getInstance().updateMasterReverbStatus(false, -60.0f, 0.0f);
        return;
    }

    // 2. Record incoming samples to rolling history ring buffer for Zero-Playback offline analysis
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

    // 2b. Auto-Chorus Lift Energy Detection & Triggering
    const bool autoChorusEnabled = (autoChorusLiftParam != nullptr && autoChorusLiftParam->load(std::memory_order_relaxed) > 0.5f);

    if (autoChorusEnabled)
    {
        const float dt = static_cast<float>(numSamples) / static_cast<float>(currentSampleRate > 1000.0 ? currentSampleRate : 44100.0);
        // Short-term window ~ 400 ms (fast energy detection), baseline window ~ 6 s
        const float alphaShort = std::exp(-dt / 0.4f);
        const float alphaBase  = std::exp(-dt / 6.0f);

        auto& globalHub = AsanovSound::InterPluginGlobalHub::getInstance();

        // 4 Key Groups: 0: Snare, 1: RhyGtr, 2: LeadVoc, 3: Bass
        const AsanovSound::VcaGroupId keyGroups[4] = {
            AsanovSound::VcaGroupId::Snare,
            AsanovSound::VcaGroupId::RhyGtr,
            AsanovSound::VcaGroupId::LeadVoc,
            AsanovSound::VcaGroupId::Bass
        };

        int activeGroupsCount = 0;
        int liftedGroupsCount = 0;
        int aboveFloorCount = 0;

        for (int g = 0; g < 4; ++g)
        {
            const bool isActive = (globalHub.getActiveInstanceCount(keyGroups[g]) > 0);
            if (isActive)
            {
                activeGroupsCount++;
                const float peakLinear = globalHub.getGroupPeak(keyGroups[g]);

                auto& tr = groupTrackers[(size_t)g];
                tr.shortTermLinear = alphaShort * tr.shortTermLinear + (1.0f - alphaShort) * peakLinear;
                tr.baselineLinear  = alphaBase  * tr.baselineLinear  + (1.0f - alphaBase)  * peakLinear;

                const float baseFloor = std::max(1e-4f, tr.baselineLinear);
                const float ratio = tr.shortTermLinear / baseFloor;
                const float deltaDb = 20.0f * std::log10(std::max(1e-4f, ratio));

                if (tr.shortTermLinear > 0.005f) // Above noise gate floor (~ -46 dB)
                {
                    if (deltaDb >= 1.5f)
                        liftedGroupsCount++;
                    if (deltaDb >= 0.8f)
                        aboveFloorCount++;
                }
            }
        }

        // Master RMS / Magnitude Tracker
        const float masterMag = buffer.getMagnitude(0, 0, numSamples);
        masterTracker.shortTermLinear = alphaShort * masterTracker.shortTermLinear + (1.0f - alphaShort) * masterMag;
        masterTracker.baselineLinear  = alphaBase  * masterTracker.baselineLinear  + (1.0f - alphaBase)  * masterMag;

        const float masterBaseFloor = std::max(1e-4f, masterTracker.baselineLinear);
        const float masterDeltaDb = 20.0f * std::log10(std::max(1e-4f, masterTracker.shortTermLinear / masterBaseFloor));
        const bool masterLifted = (masterDeltaDb >= 1.2f && masterTracker.shortTermLinear > 0.005f);
        const bool masterAboveFloor = (masterDeltaDb >= 0.8f && masterTracker.shortTermLinear > 0.005f);

        // Musical Trigger Rule:
        // When active groups are present, 2 or more groups lifting OR (1 group + master lift) triggers chorus.
        // Fallback to master alone if tracks aren't in key groups or master energy jumps >= 1.8 dB.
        bool shouldTrigger = false;
        if (activeGroupsCount >= 2)
        {
            shouldTrigger = (liftedGroupsCount >= 2) || (liftedGroupsCount >= 1 && masterLifted) || (masterDeltaDb >= 1.8f);
        }
        else if (activeGroupsCount == 1)
        {
            shouldTrigger = (liftedGroupsCount >= 1) || masterLifted;
        }
        else
        {
            shouldTrigger = masterLifted;
        }

        const int holdTotalSamples = static_cast<int>(2.5 * currentSampleRate); // 2500 ms

        if (shouldTrigger)
        {
            internalChorusActive = true;
            chorusHoldSamplesRemaining = holdTotalSamples;
        }
        else if (internalChorusActive)
        {
            chorusHoldSamplesRemaining -= numSamples;
            if (chorusHoldSamplesRemaining <= 0)
            {
                bool stillAboveFloor = (activeGroupsCount > 0) ? (aboveFloorCount > 0 || masterAboveFloor) : masterAboveFloor;
                if (!stillAboveFloor)
                {
                    internalChorusActive = false;
                    chorusHoldSamplesRemaining = 0;
                }
                else
                {
                    chorusHoldSamplesRemaining = static_cast<int>(0.8 * currentSampleRate);
                }
            }
        }
    }
    else
    {
        internalChorusActive = false;
        chorusHoldSamplesRemaining = 0;
    }

    isChorusActiveTelemetry.store(internalChorusActive, std::memory_order_relaxed);

    // Dynamic smoothing time: 450 ms attack, 650 ms release
    if (internalChorusActive)
    {
        sideBoostDbSmoothed.reset(currentSampleRate, 0.45);
        sideBoostDbSmoothed.setTargetValue(1.0f); // +1.0 dB Side Boost

        longPlateBoostDbSmoothed.reset(currentSampleRate, 0.45);
        longPlateBoostDbSmoothed.setTargetValue(1.5f); // +1.5 dB Long Plate Boost
    }
    else
    {
        sideBoostDbSmoothed.reset(currentSampleRate, 0.65);
        sideBoostDbSmoothed.setTargetValue(0.0f);

        longPlateBoostDbSmoothed.reset(currentSampleRate, 0.65);
        longPlateBoostDbSmoothed.setTargetValue(0.0f);
    }

    // 3. Parallel Dual-Engine Plate Reverb Processing
    const bool reverbOn = (reverbEnableParam != nullptr && reverbEnableParam->load(std::memory_order_relaxed) > 0.5f);
    const int spaceSize = (reverbSizeParam != nullptr) ? std::clamp(static_cast<int>(std::round(reverbSizeParam->load(std::memory_order_relaxed))), 0, 2) : 1;
    const float amountDb = (reverbAmountParam != nullptr) ? reverbAmountParam->load(std::memory_order_relaxed) : -14.0f;

    const bool revMuted = (reverbMuteParam != nullptr && reverbMuteParam->load(std::memory_order_relaxed) > 0.5f);
    const bool effectiveReverbOn = reverbOn && !revMuted;
    const float targetGain = effectiveReverbOn ? juce::Decibels::decibelsToGain(amountDb) : 0.0f;
    wetGainSmoothed.setTargetValue(targetGain);

    float spaceScale = 0.0f;
    if (effectiveReverbOn && amountDb > -59.5f)
    {
        spaceScale = std::pow(10.0f, (amountDb - (-14.0f)) / 20.0f);
    }
    AsanovSound::InterPluginReverbBus::getInstance().updateMasterReverbStatus(effectiveReverbOn, amountDb, spaceScale);

    // Retrieve timeline sample position & BPM from DAW PlayHead
    bool isPlaying = false;
    int64_t samplePos = -1;
    double currentBpm = 120.0;
    bool hasBpm = false;
    if (auto* playHead = getPlayHead())
    {
        if (auto posOpt = playHead->getPosition())
        {
            isPlaying = posOpt->getIsPlaying();
            if (posOpt->getTimeInSamples().hasValue())
                samplePos = *posOpt->getTimeInSamples();
            if (posOpt->getBpm().hasValue() && *posOpt->getBpm() > 30.0 && *posOpt->getBpm() < 360.0)
            {
                currentBpm = *posOpt->getBpm();
                hasBpm = true;
            }
        }
    }

    auto& hub = AsanovSound::InterPluginReverbBus::getInstance();

    bool wasPlaying = wasPlayingLastBlock.exchange(isPlaying, std::memory_order_relaxed);
    if (wasPlaying && !isPlaying)
    {
        // Transport just stopped: clear ring buffers to prevent any loop or stale clicks
        hub.clearAllSlots();
        snareBusBuffer.clear();
        shortBusBuffer.clear();
        vocalBusBuffer.clear();
    }

    // Configure preset decay times, pre-delays and acoustic damping
    float shortDecay = 0.90f;
    float shortPreDelay = 12.0f;
    float shortDamping = 0.26f;
    float longDecay = 1.80f;
    float longPreDelay = 25.0f;
    float longDamping = 0.24f;

    switch (spaceSize)
    {
        case 0: // Small (Tight / Fast)
            shortDecay = 0.50f;
            shortPreDelay = 8.0f;
            shortDamping = 0.38f; // Warm, fast HF absorption

            longPreDelay = 15.0f;
            longDamping = 0.35f;
            if (hasBpm)
                longDecay = static_cast<float>(1.00 * (120.0 / currentBpm));
            else
                longDecay = 1.00f;
            break;

        case 1: // Medium (Studio Standard) - Default
            shortDecay = 0.90f;
            shortPreDelay = 12.0f;
            shortDamping = 0.26f; // Classic EMT 140 plate balance

            longPreDelay = 25.0f;
            longDamping = 0.24f;
            if (hasBpm)
                longDecay = static_cast<float>(1.80 * (120.0 / currentBpm));
            else
                longDecay = 1.80f;
            break;

        case 2: // Large (Stadium / Arena)
            shortDecay = 1.40f;
            shortPreDelay = 22.0f;
            shortDamping = 0.14f; // Open, airy, shimmering stadium reflections

            longPreDelay = 40.0f;
            longDamping = 0.12f;
            if (hasBpm)
                longDecay = static_cast<float>(2.80 * (120.0 / currentBpm));
            else
                longDecay = 2.80f;
            break;
    }

    const int safetySamples = std::max(256, currentSamplesPerBlock);
    const float safetyDelayMs = static_cast<float>(safetySamples * 1000.0 / (currentSampleRate > 8000.0 ? currentSampleRate : 44100.0));

    const float effShortPreDelay = std::max(1.0f, shortPreDelay - safetyDelayMs);
    const float effLongPreDelay = std::max(1.0f, longPreDelay - safetyDelayMs);

    longDecay = std::clamp(longDecay, 0.40f, 4.5f);
    shortPlateEngine.setParameters(shortDecay, effShortPreDelay, shortDamping);
    longPlateEngine.setParameters(longDecay, effLongPreDelay, longDamping);

    // Zero-CPU optimization: process plates only when enabled or smoothing out
    const bool isReverbActive = reverbOn || wetGainSmoothed.isSmoothing() || (wetGainSmoothed.getCurrentValue() > 0.0001f);

    if (isReverbActive)
    {
        snareBusBuffer.setSize(2, numSamples, false, false, true);
        shortBusBuffer.setSize(2, numSamples, false, false, true);
        vocalBusBuffer.setSize(2, numSamples, false, false, true);
        reverbWetBuffer.setSize(2, numSamples, false, false, true);

        // Read inter-plugin feeds from shared memory 1 block behind to eliminate multi-threaded DAW race conditions
        if (isPlaying || hub.isAnySenderActive())
        {
            hub.readSnareBus(snareBusBuffer, numSamples, samplePos, safetySamples);
            hub.readShortBus(shortBusBuffer, numSamples, samplePos, safetySamples);
            hub.readVocalReverbBus(vocalBusBuffer, numSamples, safetySamples);
        }
        else
        {
            snareBusBuffer.clear();
            shortBusBuffer.clear();
            vocalBusBuffer.clear();
        }

        // Dedicated conditioning filter for vocal reverb (HPF 250 Hz 18 dB/oct + LPF 6.5 kHz 12 dB/oct)
        vocalReverbFilter.process(vocalBusBuffer);

        // Sum filtered vocal reverb into Long Plate input (together with DrumFIX Snare)
        snareBusBuffer.addFrom(0, 0, vocalBusBuffer, 0, 0, numSamples);
        if (snareBusBuffer.getNumChannels() > 1 && vocalBusBuffer.getNumChannels() > 1)
            snareBusBuffer.addFrom(1, 0, vocalBusBuffer, 1, 0, numSamples);

        // Auto-Chorus Lift: Boost Long Plate input by up to +1.5 dB during chorus
        if (longPlateBoostDbSmoothed.getCurrentValue() > 0.001f || longPlateBoostDbSmoothed.isSmoothing())
        {
            float lpStartGain = juce::Decibels::decibelsToGain(longPlateBoostDbSmoothed.getCurrentValue());
            longPlateBoostDbSmoothed.skip(numSamples);
            float lpEndGain = juce::Decibels::decibelsToGain(longPlateBoostDbSmoothed.getCurrentValue());

            snareBusBuffer.applyGainRamp(0, 0, numSamples, lpStartGain, lpEndGain);
            if (snareBusBuffer.getNumChannels() > 1)
                snareBusBuffer.applyGainRamp(1, 0, numSamples, lpStartGain, lpEndGain);
        }

        // Process DSP Plate engines
        longPlateEngine.process(snareBusBuffer);
        shortPlateEngine.process(shortBusBuffer);

        // Sum Long + Short to wet buffer
        reverbWetBuffer.copyFrom(0, 0, snareBusBuffer, 0, 0, numSamples);
        reverbWetBuffer.addFrom(0, 0, shortBusBuffer, 0, 0, numSamples);
        reverbWetBuffer.copyFrom(1, 0, snareBusBuffer, 1, 0, numSamples);
        reverbWetBuffer.addFrom(1, 0, shortBusBuffer, 1, 0, numSamples);

        // Abbey Road band-pass and Side-channel low-cut
        abbeyRoadFilter.process(reverbWetBuffer);

        reverbWetPeak.store(reverbWetBuffer.getMagnitude(0, numSamples), std::memory_order_relaxed);

        // Blend wet signal with click-free smoothing
        const float* wetL = reverbWetBuffer.getReadPointer(0);
        const float* wetR = reverbWetBuffer.getReadPointer(1);
        float* outL = buffer.getWritePointer(0);
        float* outR = (numChannels > 1) ? buffer.getWritePointer(1) : outL;

        for (int i = 0; i < numSamples; ++i)
        {
            const float g = wetGainSmoothed.getNextValue();
            outL[i] += wetL[i] * g;
            if (numChannels > 1)
                outR[i] += wetR[i] * g;
        }
    }
    else
    {
        wetGainSmoothed.setCurrentAndTargetValue(0.0f);
        reverbWetPeak.store(0.0f, std::memory_order_relaxed);
        longPlateBoostDbSmoothed.skip(numSamples);
    }

    // 4. Master Output Gain
    if (outputGainParam != nullptr)
    {
        float outDb = outputGainParam->load(std::memory_order_relaxed);
        if (std::abs(outDb) > 0.01f)
            buffer.applyGain(juce::Decibels::decibelsToGain(outDb));
    }

    // 5. Master Bus Foundation DSP (Infrasonic HPF, Bass Mono-Maker, Master LPF, Mid/Side Tonal Contour & Clean Mud / Stereo Air)
    const int profileIdx = (genreProfileParam != nullptr)
        ? std::clamp(static_cast<int>(std::round(genreProfileParam->load(std::memory_order_relaxed))), 0, 2) : 1;
    const float cleanMudVal = (cleanMudParam != nullptr) ? cleanMudParam->load(std::memory_order_relaxed) : 0.0f;
    const float stereoAirVal = (stereoAirParam != nullptr) ? stereoAirParam->load(std::memory_order_relaxed) : 0.0f;

    masterFoundationDSP.setParameters(profileIdx, cleanMudVal, stereoAirVal);
    masterFoundationDSP.process(buffer);

    // Auto-Chorus Lift: +1.0 dB Side Boost
    // Strictly AFTER Bass Mono-Maker (100-110 Hz) in MasterBusFoundationDSP and BEFORE Output Sample Clipper
    if (numChannels >= 2 && (sideBoostDbSmoothed.getCurrentValue() > 0.001f || sideBoostDbSmoothed.isSmoothing()))
    {
        float* left = buffer.getWritePointer(0);
        float* right = buffer.getWritePointer(1);

        for (int i = 0; i < numSamples; ++i)
        {
            float boostDb = sideBoostDbSmoothed.getNextValue();
            if (boostDb > 0.0001f)
            {
                float sideGain = juce::Decibels::decibelsToGain(boostDb);
                float mid = 0.5f * (left[i] + right[i]);
                float side = 0.5f * (left[i] - right[i]);
                side *= sideGain;
                left[i] = mid + side;
                right[i] = mid - side;
            }
        }
    }
    else
    {
        sideBoostDbSmoothed.skip(numSamples);
    }

    // 5b. Auto-Spectral EQ + 2-Band Dynamic Control + Auto-Stereo Width + Analog Warmth / Upward Density
    autoEngineerDSP.setParameters(getAutoBalanceMode(), profileIdx);
    autoEngineerDSP.process(buffer);

    // 6. Master Pump Chain (Adaptive Drive + SSL Glue + 4x Clipper) -> 4x True-Peak Limiter (-1.0 dBFS / -0.45 dBFS)
    const int pumpMode = getMasterPumpMode();
    const float currentOutGainDb = (outputGainParam != nullptr) ? outputGainParam->load(std::memory_order_relaxed) : 0.0f;
    masterPumpDSP.setParameters(pumpMode, currentOutGainDb, outputLimiterDSP.getGainReductionDb());
    masterPumpDSP.process(buffer);

    outputLimiterDSP.setPumpMode(pumpMode);
    outputLimiterDSP.process(buffer);

    // 7. Lock-free telemetry for UI peak meters
    outputPeakL.store(buffer.getMagnitude(0, 0, numSamples), std::memory_order_relaxed);
    outputPeakR.store((numChannels > 1) ? buffer.getMagnitude(1, 0, numSamples) : outputPeakL.load(), std::memory_order_relaxed);
}

void MasterFixAudioProcessor::executeOfflineAnalysis(float& outDetectedPeakDb, float& outTargetPeakDb, float& outCalculatedTrimDb)
{
    const float* channelPtrs[2] = { historyL.data(), historyR.data() };
    AsanovSound::InterPluginOfflineScanner::analyzeBufferOffline(
        channelPtrs, 2, HistoryLength, static_cast<float>(currentSampleRate),
        AsanovSound::PluginSuiteType::MasterFIX, 0, 1,
        outDetectedPeakDb, outTargetPeakDb, outCalculatedTrimDb
    );
}

void MasterFixAudioProcessor::applyOfflineTrim(float)
{
    // Master Bus maintains its nominal 0.0 dB reference
}

void MasterFixAudioProcessor::setPreset(int presetIdx)
{
    if (!historyManager.isCurrentlyRestoring() && !isRestoringHostState.load(std::memory_order_acquire))
        historyManager.flushPendingChange();

    presetIdx = std::clamp(presetIdx, 0, 6);
    if (presetIdx == 6)
    {
        restoreCustomPresetState();
        historyManager.markDirty();
        return;
    }

    if (currentPreset.load(std::memory_order_relaxed) == 6 || isUserModified.load(std::memory_order_relaxed))
    {
        saveCustomPresetState();
    }

    isApplyingPreset.store(true, std::memory_order_release);
    currentPreset.store(presetIdx, std::memory_order_relaxed);
    isUserModified.store(false, std::memory_order_relaxed);

    switch (presetIdx)
    {
        case 0: // STUDIO TIGHT
        {
            if (auto* p = apvts.getParameter("genre_profile")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            if (auto* p = apvts.getParameter("clean_mud")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            if (auto* p = apvts.getParameter("stereo_air")) p->setValueNotifyingHost(p->convertTo0to1(0.5f));
            if (auto* p = apvts.getParameter("reverb_size")) p->setValueNotifyingHost(p->convertTo0to1(0.0f));
            if (auto* p = apvts.getParameter("reverb_space_amount")) p->setValueNotifyingHost(p->convertTo0to1(-16.0f));
            if (auto* p = apvts.getParameter("master_pump_mode")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
            if (auto* p = apvts.getParameter("auto_balance_mode")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
            break;
        }
        case 1: // MODERN ROCK
        {
            if (auto* p = apvts.getParameter("genre_profile")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            if (auto* p = apvts.getParameter("clean_mud")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            if (auto* p = apvts.getParameter("stereo_air")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            if (auto* p = apvts.getParameter("reverb_size")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            if (auto* p = apvts.getParameter("reverb_space_amount")) p->setValueNotifyingHost(p->convertTo0to1(-14.0f));
            if (auto* p = apvts.getParameter("master_pump_mode")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
            if (auto* p = apvts.getParameter("auto_balance_mode")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
            break;
        }
        case 2: // PUNCHY METAL / METALCORE
        {
            if (auto* p = apvts.getParameter("genre_profile")) p->setValueNotifyingHost(p->convertTo0to1(0.0f));
            if (auto* p = apvts.getParameter("clean_mud")) p->setValueNotifyingHost(p->convertTo0to1(1.8f));
            if (auto* p = apvts.getParameter("stereo_air")) p->setValueNotifyingHost(p->convertTo0to1(1.5f));
            if (auto* p = apvts.getParameter("reverb_size")) p->setValueNotifyingHost(p->convertTo0to1(0.0f));
            if (auto* p = apvts.getParameter("reverb_space_amount")) p->setValueNotifyingHost(p->convertTo0to1(-18.0f));
            if (auto* p = apvts.getParameter("master_pump_mode")) p->setValueNotifyingHost(p->convertTo0to1(3.0f));
            if (auto* p = apvts.getParameter("auto_balance_mode")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
            break;
        }
        case 3: // POP-PUNK
        {
            if (auto* p = apvts.getParameter("genre_profile")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            if (auto* p = apvts.getParameter("clean_mud")) p->setValueNotifyingHost(p->convertTo0to1(1.2f));
            if (auto* p = apvts.getParameter("stereo_air")) p->setValueNotifyingHost(p->convertTo0to1(1.2f));
            if (auto* p = apvts.getParameter("reverb_size")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            if (auto* p = apvts.getParameter("reverb_space_amount")) p->setValueNotifyingHost(p->convertTo0to1(-13.0f));
            if (auto* p = apvts.getParameter("master_pump_mode")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
            if (auto* p = apvts.getParameter("auto_balance_mode")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
            break;
        }
        case 4: // VINTAGE WARM
        {
            if (auto* p = apvts.getParameter("genre_profile")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
            if (auto* p = apvts.getParameter("clean_mud")) p->setValueNotifyingHost(p->convertTo0to1(0.5f));
            if (auto* p = apvts.getParameter("stereo_air")) p->setValueNotifyingHost(p->convertTo0to1(0.0f));
            if (auto* p = apvts.getParameter("reverb_size")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
            if (auto* p = apvts.getParameter("reverb_space_amount")) p->setValueNotifyingHost(p->convertTo0to1(-15.0f));
            if (auto* p = apvts.getParameter("master_pump_mode")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            if (auto* p = apvts.getParameter("auto_balance_mode")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            break;
        }
        case 5: // ACOUSTIC BALLAD
        {
            if (auto* p = apvts.getParameter("genre_profile")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
            if (auto* p = apvts.getParameter("clean_mud")) p->setValueNotifyingHost(p->convertTo0to1(0.8f));
            if (auto* p = apvts.getParameter("stereo_air")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            if (auto* p = apvts.getParameter("reverb_size")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
            if (auto* p = apvts.getParameter("reverb_space_amount")) p->setValueNotifyingHost(p->convertTo0to1(-12.0f));
            if (auto* p = apvts.getParameter("master_pump_mode")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            if (auto* p = apvts.getParameter("auto_balance_mode")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
            break;
        }
        case 6: // CUSTOM
            break;
    }

    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);
    lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);
    isApplyingPreset.store(false, std::memory_order_release);
}

void MasterFixAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("activeTab", activeTab.load(std::memory_order_relaxed), nullptr);
    state.setProperty("currentPreset", currentPreset.load(std::memory_order_relaxed), nullptr);
    state.setProperty("isUserModified", isUserModified.load(std::memory_order_relaxed), nullptr);

    const bool revEn = (reverbEnableParam != nullptr) ? (reverbEnableParam->load(std::memory_order_relaxed) > 0.5f) : true;
    const float revSz = (reverbSizeParam != nullptr) ? reverbSizeParam->load(std::memory_order_relaxed) : 1.0f;
    const float revAmt = (reverbAmountParam != nullptr) ? reverbAmountParam->load(std::memory_order_relaxed) : -14.0f;
    const float outG = (outputGainParam != nullptr) ? outputGainParam->load(std::memory_order_relaxed) : 0.0f;
    const bool byp = (masterBypassParam != nullptr) ? (masterBypassParam->load(std::memory_order_relaxed) > 0.5f) : false;
    const bool autoChorusEn = (autoChorusLiftParam != nullptr) ? (autoChorusLiftParam->load(std::memory_order_relaxed) > 0.5f) : true;
    const int pumpMd = getMasterPumpMode();
    const int autoBalMd = getAutoBalanceMode();

    state.setProperty("reverb_enable", revEn, nullptr);
    state.setProperty("reverb_size", revSz, nullptr);
    state.setProperty("reverb_space_amount", revAmt, nullptr);
    state.setProperty("output_gain", outG, nullptr);
    state.setProperty("master_bypass", byp, nullptr);
    state.setProperty("auto_chorus_lift_enable", autoChorusEn, nullptr);
    state.setProperty("master_pump_mode", pumpMd, nullptr);
    state.setProperty("auto_balance_mode", autoBalMd, nullptr);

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

void MasterFixAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const bool fromHistory = historyManager.isCurrentlyRestoring();
    isRestoringHostState.store(true, std::memory_order_release);
    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);

    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto vt = juce::ValueTree::fromXml(*xmlState);
        apvts.replaceState(vt);

        if (vt.hasProperty("activeTab"))
            activeTab.store(static_cast<int>(vt.getProperty("activeTab")), std::memory_order_relaxed);
        if (vt.hasProperty("currentPreset"))
            currentPreset.store(static_cast<int>(vt.getProperty("currentPreset")), std::memory_order_relaxed);
        if (vt.hasProperty("isUserModified"))
            isUserModified.store((bool)vt.getProperty("isUserModified"), std::memory_order_relaxed);
        lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);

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

        if (vt.hasProperty("reverb_enable"))
        {
            bool en = (bool)vt.getProperty("reverb_enable");
            if (auto* p = apvts.getParameter("reverb_enable"))
                p->setValueNotifyingHost(en ? 1.0f : 0.0f);
            if (reverbEnableParam != nullptr)
                reverbEnableParam->store(en ? 1.0f : 0.0f, std::memory_order_relaxed);
        }
        if (vt.hasProperty("reverb_size"))
        {
            float sz = (float)vt.getProperty("reverb_size");
            if (auto* p = apvts.getParameter("reverb_size"))
                p->setValueNotifyingHost(p->convertTo0to1(sz));
            if (reverbSizeParam != nullptr)
                reverbSizeParam->store(sz, std::memory_order_relaxed);
        }
        if (vt.hasProperty("reverb_space_amount"))
        {
            float amt = (float)vt.getProperty("reverb_space_amount");
            if (auto* p = apvts.getParameter("reverb_space_amount"))
                p->setValueNotifyingHost(p->convertTo0to1(amt));
            if (reverbAmountParam != nullptr)
                reverbAmountParam->store(amt, std::memory_order_relaxed);
        }
        if (vt.hasProperty("output_gain"))
        {
            float g = (float)vt.getProperty("output_gain");
            if (auto* p = apvts.getParameter("output_gain"))
                p->setValueNotifyingHost(p->convertTo0to1(g));
            if (outputGainParam != nullptr)
                outputGainParam->store(g, std::memory_order_relaxed);
        }
        if (vt.hasProperty("master_bypass"))
        {
            bool bp = (bool)vt.getProperty("master_bypass");
            if (auto* p = apvts.getParameter("master_bypass"))
                p->setValueNotifyingHost(bp ? 1.0f : 0.0f);
            if (masterBypassParam != nullptr)
                masterBypassParam->store(bp ? 1.0f : 0.0f, std::memory_order_relaxed);
        }
        if (vt.hasProperty("auto_chorus_lift_enable"))
        {
            bool en = (bool)vt.getProperty("auto_chorus_lift_enable");
            if (auto* p = apvts.getParameter("auto_chorus_lift_enable"))
                p->setValueNotifyingHost(en ? 1.0f : 0.0f);
            if (autoChorusLiftParam != nullptr)
                autoChorusLiftParam->store(en ? 1.0f : 0.0f, std::memory_order_relaxed);
        }
        if (vt.hasProperty("master_pump_mode"))
        {
            int pm = std::clamp(static_cast<int>(vt.getProperty("master_pump_mode")), 0, 3);
            if (auto* p = apvts.getParameter("master_pump_mode"))
                p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(pm)));
            if (masterPumpModeParam != nullptr)
                masterPumpModeParam->store(static_cast<float>(pm), std::memory_order_relaxed);
        }
        if (vt.hasProperty("auto_balance_mode"))
        {
            int ab = std::clamp(static_cast<int>(vt.getProperty("auto_balance_mode")), 0, 2);
            if (auto* p = apvts.getParameter("auto_balance_mode"))
                p->setValueNotifyingHost(p->convertTo0to1(static_cast<float>(ab)));
            if (autoBalanceModeParam != nullptr)
                autoBalanceModeParam->store(static_cast<float>(ab), std::memory_order_relaxed);
        }

        updateAllVcaGains();
    }

    isRestoringHostState.store(false, std::memory_order_release);
    if (!fromHistory)
        historyManager.resetBaseline();
}

void MasterFixAudioProcessor::saveCustomPresetState()
{
    const juce::ScopedLock sl(customStateLock);
    customParamMap.clear();
    for (auto* param : getParameters())
    {
        if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*>(param))
        {
            juce::String pid = p->paramID;
            if (!pid.startsWith("vca_") && pid != "master_bypass" && pid != "output_gain" && !pid.containsIgnoreCase("limit") && !pid.containsIgnoreCase("gate"))
            {
                customParamMap[pid] = p->getValue();
            }
        }
    }
    hasCustomPresetState.store(true, std::memory_order_release);
}

void MasterFixAudioProcessor::restoreCustomPresetState()
{
    if (!hasCustomPresetState.load(std::memory_order_relaxed))
        return;

    isApplyingPreset.store(true, std::memory_order_release);
    {
        const juce::ScopedLock sl(customStateLock);
        for (const auto& [pid, normVal] : customParamMap)
        {
            if (pid.startsWith("vca_") || pid == "master_bypass" || pid == "output_gain" || pid.containsIgnoreCase("limit") || pid.containsIgnoreCase("gate"))
                continue;

            if (auto* p = apvts.getParameter(pid))
            {
                p->setValueNotifyingHost(normVal);
            }
        }
    }
    currentPreset.store(6, std::memory_order_relaxed);
    isUserModified.store(true, std::memory_order_relaxed);
    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);
    isApplyingPreset.store(false, std::memory_order_release);
}

juce::AudioProcessorEditor* MasterFixAudioProcessor::createEditor()
{
    return new MasterFixAudioProcessorEditor(*this);
}

// Juce C++ Factory
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MasterFixAudioProcessor();
}
