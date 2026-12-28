#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace AsanovSound
{

OthersFixAudioProcessor::OthersFixAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    , apvts(*this, nullptr, "OthersFixParameters", createParameterLayout())
{
    // Cache raw parameter atomics
    masterBypassParam = apvts.getRawParameterValue("master_bypass");
    inputTrimParam = apvts.getRawParameterValue("input_trim_db");
    panModeParam = apvts.getRawParameterValue("others_pan_mode");
    monoPosParam = apvts.getRawParameterValue("others_mono_position");
    lowCutParam = apvts.getRawParameterValue("others_eq_lowcut");
    deMudParam = apvts.getRawParameterValue("others_eq_demud");
    highCutParam = apvts.getRawParameterValue("others_eq_highcut");
    duckVocalParam = apvts.getRawParameterValue("others_duck_vocal_enable");
    duckSnareParam = apvts.getRawParameterValue("others_duck_snare_enable");
    densityParam = apvts.getRawParameterValue("others_comp_density");
    attackParam = apvts.getRawParameterValue("others_comp_attack");
    releaseParam = apvts.getRawParameterValue("others_comp_release");
    outputGainParam = apvts.getRawParameterValue("output_gain");

    instanceId = static_cast<uint32_t>(juce::Random::getSystemRandom().nextInt({ 1, 0x7fffffff }));
    historyL.resize(HistoryLength, 0.0f);
    historyR.resize(HistoryLength, 0.0f);

    InstanceRegistry::getInstance().registerInstance(this);
    lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);
    globalHubInstanceId = AsanovSound::InterPluginGlobalHub::getInstance().registerPluginInstance(AsanovSound::PluginSuiteType::OthersFIX, currentTrackName, currentPreset.load(std::memory_order_relaxed));
    AsanovSound::InterPluginGlobalHub::getInstance().updateHealthStatus(
        globalHubInstanceId,
        hasMonoRoutingError.load(std::memory_order_relaxed),
        hasInputOverload.load(std::memory_order_relaxed),
        currentPreset.load(std::memory_order_relaxed),
        false,
        isTrackCalibrated.load(std::memory_order_relaxed));
    AsanovSound::InterPluginOfflineScanner::getInstance().registerClient(this);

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

OthersFixAudioProcessor::~OthersFixAudioProcessor()
{
    historyManager.unbind();
    apvts.state.removeListener(this);
    *aliveToken = false;
    for (auto* param : getParameters())
    {
        if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*>(param))
            apvts.removeParameterListener(p->paramID, this);
    }
    AsanovSound::InterPluginGlobalHub::getInstance().unregisterPluginInstance(globalHubInstanceId);
    AsanovSound::InterPluginOfflineScanner::getInstance().unregisterClient(this);
    AsanovSound::InterPluginGlobalHub::getInstance().unregisterVcaInstance(AsanovSound::VcaGroupId::Others);
    InstanceRegistry::getInstance().unregisterInstance(this);
}

juce::AudioProcessorValueTreeState::ParameterLayout OthersFixAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // 1. Preset Selector (0..4)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "others_preset_idx", 1 },
        "Instrument Preset",
        juce::StringArray { "Piano", "Organ", "Strings", "Synth Pad", "Synth Lead" },
        0));

    // 2. Pan Mode (0 = Wide Bed 65%, 1 = Mid-Side Focus, 2 = Mono/Solo Focus)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "others_pan_mode", 1 },
        "Pan Style Mode",
        juce::StringArray { "Wide Bed", "Mid-Side Focus", "Mono / Solo Focus" },
        0));

    // 3. Mono Position (0 = 35% Left, 1 = Center, 2 = 35% Right)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "others_mono_position", 1 },
        "Mono Position",
        juce::StringArray { "35% Left", "Center", "35% Right" },
        1));

    // 4. Low Cut HPF (20..400 Hz)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "others_eq_lowcut", 1 },
        "Low Cut HPF",
        juce::NormalisableRange<float>(20.0f, 400.0f, 1.0f),
        100.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String((int)val) + " Hz"; }));

    // 5. De-Mud Bell at 400 Hz (0.0..24.0 dB cut: bottom = 0 dB / no effect, top = full cut)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "others_eq_demud", 1 },
        "De-Mud Bell 400Hz",
        juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f),
        0.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float val, int) {
            if (val <= 0.05f) return juce::String("0.0 dB");
            return "-" + juce::String(val, 1) + " dB";
        }));

    // 6. High Cut LPF (5000..20000 Hz)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "others_eq_highcut", 1 },
        "High Cut LPF",
        juce::NormalisableRange<float>(5000.0f, 20000.0f, 10.0f),
        15000.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String((int)val) + " Hz"; }));

    // 7. Vocal Duck Enable
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "others_duck_vocal_enable", 1 },
        "Vocal Duck Enable",
        true));

    // 8. Snare Duck Enable
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "others_duck_snare_enable", 1 },
        "Snare Duck Enable",
        true));

    // 9. Compressor Density (0..8 dB Target GR)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "others_comp_density", 1 },
        "Comp Density",
        juce::NormalisableRange<float>(0.0f, 8.0f, 0.1f),
        4.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String(val, 1) + " dB"; }));

    // 10. Compressor Attack (10..35 ms)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "others_comp_attack", 1 },
        "Comp Attack",
        juce::NormalisableRange<float>(10.0f, 35.0f, 0.5f),
        20.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String(val, 1) + " ms"; }));

    // 11. Compressor Release (80..250 ms)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "others_comp_release", 1 },
        "Comp Release",
        juce::NormalisableRange<float>(80.0f, 250.0f, 1.0f),
        120.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String((int)val) + " ms"; }));

    // 12. Master Output Gain (-60..+12 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "output_gain", 1 },
        "Output Gain",
        juce::NormalisableRange<float>(-60.0f, 12.0f, 0.1f),
        0.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float val, int)
        {
            if (val <= -59.5f) return juce::String("-inf dB");
            return juce::String(val, 1) + " dB";
        }));

    // 13. Master Bypass
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "master_bypass", 1 },
        "Master Bypass",
        false));

    // 14. Input Trim (-18..+18 dB for Offline Scanner / Global Learn)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "input_trim_db", 1 },
        "Input Trim",
        juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f),
        0.0f,
        juce::String(),
        juce::AudioProcessorParameter::genericParameter,
        [](float val, int) { return juce::String(val, 1) + " dB"; }));

    return { params.begin(), params.end() };
}

bool OthersFixAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;

    return true;
}

void OthersFixAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    std::fill(historyL.begin(), historyL.end(), 0.0f);
    std::fill(historyR.begin(), historyR.end(), 0.0f);
    historyWritePos.store(0, std::memory_order_relaxed);

    styleStageDSP.prepare(sampleRate, samplesPerBlock);
    eqMatrixDSP.prepare(sampleRate, samplesPerBlock);
    compDSP.prepare(sampleRate, samplesPerBlock);
    masterOutDSP.prepare(sampleRate, samplesPerBlock);

    smoothInputTrim.reset(sampleRate, 0.02);
    smoothInputTrim.setCurrentAndTargetValue(1.0f);

    vcaGainSmoothed.reset(sampleRate, 0.020);
    vcaGainSmoothed.setCurrentAndTargetValue(1.0f);
    AsanovSound::InterPluginGlobalHub::getInstance().registerVcaInstance(AsanovSound::VcaGroupId::Others);
}

void OthersFixAudioProcessor::releaseResources()
{
    styleStageDSP.reset();
    eqMatrixDSP.reset();
    compDSP.reset();
    masterOutDSP.reset();
}

void OthersFixAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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

    // Check mono output routing error & input overload
    hasMonoRoutingError.store(getTotalNumOutputChannels() < 2, std::memory_order_relaxed);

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
            currentPreset.load(std::memory_order_relaxed),
            false,
            isTrackCalibrated.load(std::memory_order_relaxed));
    }

    // 1. Check Master Bypass
    if (masterBypassParam != nullptr && masterBypassParam->load(std::memory_order_relaxed) > 0.5f)
        return;

    // Record incoming audio into rolling history ring buffer for zero-playback offline analysis
    if (! historyL.empty())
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

    // 2. Fetch BPM from host playhead
    if (auto* playHead = getPlayHead())
    {
        if (auto pos = playHead->getPosition())
        {
            if (pos->getBpm().hasValue())
                compDSP.setTempoBpm(*(pos->getBpm()));
        }
    }

    // 3. Apply Input Trim (calibrated via MasterFIX Offline Scanner)
    float trimDb = (inputTrimParam != nullptr) ? inputTrimParam->load(std::memory_order_relaxed) : 0.0f;
    float targetTrimLin = std::pow(10.0f, trimDb / 20.0f);
    smoothInputTrim.setTargetValue(targetTrimLin);

    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* data = buffer.getWritePointer(ch);
        for (int i = 0; i < numSamples; ++i)
        {
            data[i] *= smoothInputTrim.getNextValue();
        }
    }

    // 4. Update DSP Parameter States
    if (panModeParam != nullptr)
        styleStageDSP.setPanMode((int)panModeParam->load(std::memory_order_relaxed));
    if (monoPosParam != nullptr)
        styleStageDSP.setMonoPosition((int)monoPosParam->load(std::memory_order_relaxed));

    if (lowCutParam != nullptr)
        eqMatrixDSP.setLowCut(lowCutParam->load(std::memory_order_relaxed));
    if (deMudParam != nullptr)
        eqMatrixDSP.setDeMud(deMudParam->load(std::memory_order_relaxed));
    if (highCutParam != nullptr)
        eqMatrixDSP.setHighCut(highCutParam->load(std::memory_order_relaxed));
    if (duckVocalParam != nullptr)
        eqMatrixDSP.setVocalDuckEnabled(duckVocalParam->load(std::memory_order_relaxed) > 0.5f);
    if (duckSnareParam != nullptr)
        eqMatrixDSP.setSnareDuckEnabled(duckSnareParam->load(std::memory_order_relaxed) > 0.5f);

    if (densityParam != nullptr)
        compDSP.setDensity(densityParam->load(std::memory_order_relaxed));
    if (attackParam != nullptr)
        compDSP.setAttackMs(attackParam->load(std::memory_order_relaxed));
    if (releaseParam != nullptr)
        compDSP.setReleaseMs(releaseParam->load(std::memory_order_relaxed));

    if (outputGainParam != nullptr)
        masterOutDSP.setOutputGainDb(outputGainParam->load(std::memory_order_relaxed));

    // 5. DSP Signal Chain
    // Stage 1: Style & Panning Matrix
    styleStageDSP.process(buffer);

    // Stage 2: EQ Matrix & Inter-Plugin Anti-Masking Sidechains
    eqMatrixDSP.process(buffer);

    // Stage 3: Studio Opto/VCA Compression
    compDSP.process(buffer);

    // Stage 4: Safety Sub-Filter, Mono-Maker, Output Fader & True-Peak Ceiling
    masterOutDSP.process(buffer);

    // MasterFIX Smart VCA Group Trim Offset & Telemetry
    {
        const auto vcaGrp = AsanovSound::VcaGroupId::Others;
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
    masterOutDSP.applyFinalSoftClipAndTelemetry(buffer);

    // Store latest sample for oscilloscope/visual telemetry
    latestSample.store(buffer.getSample(0, 0), std::memory_order_relaxed);
}

void OthersFixAudioProcessor::setPreset(int presetIdx, bool applyParamDefaults)
{
    if (!historyManager.isCurrentlyRestoring() && !isRestoringHostState.load(std::memory_order_acquire))
        historyManager.flushPendingChange();

    currentPreset.store(std::clamp(presetIdx, 0, 4), std::memory_order_relaxed);

    if (auto* p = apvts.getParameter("others_preset_idx"))
        p->setValueNotifyingHost(p->convertTo0to1((float)presetIdx));

    AsanovSound::InterPluginGlobalHub::getInstance().updateHealthStatus(
        globalHubInstanceId,
        hasMonoRoutingError.load(std::memory_order_relaxed),
        hasInputOverload.load(std::memory_order_relaxed),
        presetIdx,
        false,
        isTrackCalibrated.load(std::memory_order_relaxed));

    if (!applyParamDefaults)
        return;

    // Apply curated studio settings per instrument
    switch (presetIdx)
    {
        case 0: // PIANO
        {
            if (auto* p = apvts.getParameter("others_pan_mode")) p->setValueNotifyingHost(p->convertTo0to1(1.0f)); // Mid-Side Focus
            if (auto* p = apvts.getParameter("others_eq_lowcut")) p->setValueNotifyingHost(p->convertTo0to1(45.0f));
            if (auto* p = apvts.getParameter("others_eq_demud")) p->setValueNotifyingHost(p->convertTo0to1(3.0f));
            if (auto* p = apvts.getParameter("others_eq_highcut")) p->setValueNotifyingHost(p->convertTo0to1(15000.0f));
            if (auto* p = apvts.getParameter("others_comp_density")) p->setValueNotifyingHost(p->convertTo0to1(3.5f));
            if (auto* p = apvts.getParameter("others_comp_attack")) p->setValueNotifyingHost(p->convertTo0to1(30.0f)); // hammer transient
            if (auto* p = apvts.getParameter("others_comp_release")) p->setValueNotifyingHost(p->convertTo0to1(120.0f));
            break;
        }
        case 1: // ORGAN
        {
            if (auto* p = apvts.getParameter("others_pan_mode")) p->setValueNotifyingHost(p->convertTo0to1(0.0f)); // Wide Bed
            if (auto* p = apvts.getParameter("others_eq_lowcut")) p->setValueNotifyingHost(p->convertTo0to1(60.0f));
            if (auto* p = apvts.getParameter("others_eq_demud")) p->setValueNotifyingHost(p->convertTo0to1(2.5f));
            if (auto* p = apvts.getParameter("others_eq_highcut")) p->setValueNotifyingHost(p->convertTo0to1(9500.0f));
            if (auto* p = apvts.getParameter("others_comp_density")) p->setValueNotifyingHost(p->convertTo0to1(4.0f));
            if (auto* p = apvts.getParameter("others_comp_attack")) p->setValueNotifyingHost(p->convertTo0to1(20.0f));
            if (auto* p = apvts.getParameter("others_comp_release")) p->setValueNotifyingHost(p->convertTo0to1(100.0f));
            break;
        }
        case 2: // STRINGS / ORCHESTRA
        {
            if (auto* p = apvts.getParameter("others_pan_mode")) p->setValueNotifyingHost(p->convertTo0to1(0.0f)); // Wide Bed
            if (auto* p = apvts.getParameter("others_eq_lowcut")) p->setValueNotifyingHost(p->convertTo0to1(110.0f));
            if (auto* p = apvts.getParameter("others_eq_demud")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
            if (auto* p = apvts.getParameter("others_eq_highcut")) p->setValueNotifyingHost(p->convertTo0to1(11500.0f));
            if (auto* p = apvts.getParameter("others_comp_density")) p->setValueNotifyingHost(p->convertTo0to1(4.5f));
            if (auto* p = apvts.getParameter("others_comp_attack")) p->setValueNotifyingHost(p->convertTo0to1(15.0f));
            if (auto* p = apvts.getParameter("others_comp_release")) p->setValueNotifyingHost(p->convertTo0to1(180.0f));
            break;
        }
        case 3: // SYNTH PAD
        {
            if (auto* p = apvts.getParameter("others_pan_mode")) p->setValueNotifyingHost(p->convertTo0to1(0.0f)); // Wide Bed
            if (auto* p = apvts.getParameter("others_eq_lowcut")) p->setValueNotifyingHost(p->convertTo0to1(130.0f));
            if (auto* p = apvts.getParameter("others_eq_demud")) p->setValueNotifyingHost(p->convertTo0to1(3.5f));
            if (auto* p = apvts.getParameter("others_eq_highcut")) p->setValueNotifyingHost(p->convertTo0to1(10000.0f));
            if (auto* p = apvts.getParameter("others_comp_density")) p->setValueNotifyingHost(p->convertTo0to1(5.0f));
            if (auto* p = apvts.getParameter("others_comp_attack")) p->setValueNotifyingHost(p->convertTo0to1(10.0f));
            if (auto* p = apvts.getParameter("others_comp_release")) p->setValueNotifyingHost(p->convertTo0to1(220.0f));
            break;
        }
        case 4: // SYNTH LEAD
        {
            if (auto* p = apvts.getParameter("others_pan_mode")) p->setValueNotifyingHost(p->convertTo0to1(2.0f)); // Mono Solo Focus
            if (auto* p = apvts.getParameter("others_mono_position")) p->setValueNotifyingHost(p->convertTo0to1(1.0f)); // Center
            if (auto* p = apvts.getParameter("others_eq_lowcut")) p->setValueNotifyingHost(p->convertTo0to1(150.0f));
            if (auto* p = apvts.getParameter("others_eq_demud")) p->setValueNotifyingHost(p->convertTo0to1(1.5f));
            if (auto* p = apvts.getParameter("others_eq_highcut")) p->setValueNotifyingHost(p->convertTo0to1(13500.0f));
            if (auto* p = apvts.getParameter("others_comp_density")) p->setValueNotifyingHost(p->convertTo0to1(4.0f));
            if (auto* p = apvts.getParameter("others_comp_attack")) p->setValueNotifyingHost(p->convertTo0to1(25.0f));
            if (auto* p = apvts.getParameter("others_comp_release")) p->setValueNotifyingHost(p->convertTo0to1(90.0f));
            break;
        }
    }
}

void OthersFixAudioProcessor::updateTrackProperties(const TrackProperties& properties)
{
    if (properties.name.isNotEmpty())
    {
        currentTrackName = properties.name;
        AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceTrackName(globalHubInstanceId, currentTrackName);

        if (!hasManualModuleSelection.load(std::memory_order_relaxed) &&
            !isTrackConfigured.load(std::memory_order_relaxed) &&
            !hasAutoRoutedOnce.load(std::memory_order_relaxed))
        {
            auto route = AsanovSound::TrackNameAutoRouter::detectOthersPreset(properties.name);
            if (route.matched)
            {
                hasAutoRoutedOnce.store(true, std::memory_order_relaxed);
                isAutoRoutingInProgress.store(true, std::memory_order_relaxed);

                auto applyAutoRoute = [this, route, trackName = properties.name]()
                {
                    setPreset(route.targetPreset, true);
                    isTrackConfigured.store(true, std::memory_order_relaxed);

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

void OthersFixAudioProcessor::executeOfflineAnalysis(float& outDetectedPeakDb, float& outTargetPeakDb, float& outCalculatedTrimDb)
{
    const float* channelPtrs[2] = { historyL.data(), historyR.data() };
    AsanovSound::InterPluginOfflineScanner::analyzeTrackOffline(
        AsanovSound::PluginSuiteType::OthersFIX,
        currentPreset.load(std::memory_order_relaxed),
        0,
        currentTrackName,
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

void OthersFixAudioProcessor::applyOfflineTrim(float calculatedTrimDb)
{
    isTrackCalibrated.store(true, std::memory_order_relaxed);
    if (auto* p = apvts.getParameter("input_trim_db"))
        p->setValueNotifyingHost(p->convertTo0to1(calculatedTrimDb));
}

void OthersFixAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto* p = apvts.getRawParameterValue("others_preset_idx"))
        currentPreset.store(std::clamp((int)std::round(p->load()), 0, 4), std::memory_order_relaxed);

    auto state = apvts.copyState();
    state.setProperty("hasManualModuleSelection", hasManualModuleSelection.load(std::memory_order_relaxed), nullptr);
    state.setProperty("hasAutoRoutedOnce", hasAutoRoutedOnce.load(std::memory_order_relaxed), nullptr);
    state.setProperty("others_preset_idx", currentPreset.load(std::memory_order_relaxed), nullptr);
    state.setProperty("isConfigured", isTrackConfigured.load(std::memory_order_relaxed), nullptr);
    state.setProperty("currentTrackName", currentTrackName, nullptr);
    state.setProperty("currentPresetIndex", currentPresetIndex.load(std::memory_order_relaxed), nullptr);
    state.setProperty("isUserModified", isUserModified.load(std::memory_order_relaxed), nullptr);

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

void OthersFixAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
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
        if (vt.hasProperty("others_preset_idx"))
        {
            int pIdx = (int)vt.getProperty("others_preset_idx");
            setPreset(pIdx, false);
        }
        else if (auto* p = apvts.getRawParameterValue("others_preset_idx"))
        {
            int pIdx = std::clamp((int)std::round(p->load()), 0, 4);
            setPreset(pIdx, false);
        }
        if (vt.hasProperty("isConfigured"))
        {
            isTrackConfigured.store((bool)vt.getProperty("isConfigured"), std::memory_order_relaxed);
        }
        if (vt.hasProperty("currentTrackName"))
        {
            currentTrackName = vt.getProperty("currentTrackName").toString();
        }
        if (vt.hasProperty("currentPresetIndex"))
        {
            currentPresetIndex.store((int)vt.getProperty("currentPresetIndex"), std::memory_order_relaxed);
        }
        if (vt.hasProperty("isUserModified"))
        {
            isUserModified.store((bool)vt.getProperty("isUserModified"), std::memory_order_relaxed);
        }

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

juce::AudioProcessorEditor* OthersFixAudioProcessor::createEditor()
{
    return new OthersFixAudioProcessorEditor(*this);
}

void OthersFixAudioProcessor::parameterChanged(const juce::String& parameterID, float /*newValue*/)
{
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

void OthersFixAudioProcessor::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property)
{
    if (historyManager.isCurrentlyRestoring() || isRestoringHostState.load(std::memory_order_acquire))
        return;

    if (property == juce::Identifier("value"))
        historyManager.markDirty();
}

bool OthersFixAudioProcessor::isTimbralOrStyleParameter(const juce::String& paramId) noexcept
{
    if (paramId == "master_bypass" ||
        paramId == "output_gain" ||
        paramId == "input_trim_db" ||
        paramId == "others_preset_idx" ||
        paramId == "others_pan_mode" ||
        paramId == "others_mono_position" ||
        paramId == "isConfigured" ||
        paramId.containsIgnoreCase("meter"))
    {
        return false;
    }
    return true;
}

void OthersFixAudioProcessor::applyGenreSnapshot(int genreIndex)
{
    if (genreIndex < 0 || genreIndex >= 6) return;

    if (currentPresetIndex.load(std::memory_order_relaxed) == 6 || isUserModified.load(std::memory_order_relaxed))
    {
        saveCustomPresetState();
    }

    isApplyingGlobalSnapshot.store(true, std::memory_order_relaxed);

    if (genreIndex == 0) // Studio Tight
    {
        if (auto* p = apvts.getParameter("others_eq_lowcut")) p->setValueNotifyingHost(p->convertTo0to1(110.0f));
        if (auto* p = apvts.getParameter("others_eq_demud")) p->setValueNotifyingHost(p->convertTo0to1(2.5f));
        if (auto* p = apvts.getParameter("others_eq_highcut")) p->setValueNotifyingHost(p->convertTo0to1(16000.0f));
        if (auto* p = apvts.getParameter("others_comp_density")) p->setValueNotifyingHost(p->convertTo0to1(3.5f));
        if (auto* p = apvts.getParameter("others_comp_attack")) p->setValueNotifyingHost(p->convertTo0to1(20.0f));
        if (auto* p = apvts.getParameter("others_comp_release")) p->setValueNotifyingHost(p->convertTo0to1(120.0f));
        if (auto* p = apvts.getParameter("others_duck_vocal_enable")) p->setValueNotifyingHost(1.0f);
        if (auto* p = apvts.getParameter("others_duck_snare_enable")) p->setValueNotifyingHost(1.0f);
    }
    else if (genreIndex == 1) // Modern Rock
    {
        if (auto* p = apvts.getParameter("others_eq_lowcut")) p->setValueNotifyingHost(p->convertTo0to1(120.0f));
        if (auto* p = apvts.getParameter("others_eq_demud")) p->setValueNotifyingHost(p->convertTo0to1(3.0f));
        if (auto* p = apvts.getParameter("others_eq_highcut")) p->setValueNotifyingHost(p->convertTo0to1(15000.0f));
        if (auto* p = apvts.getParameter("others_comp_density")) p->setValueNotifyingHost(p->convertTo0to1(4.5f));
        if (auto* p = apvts.getParameter("others_comp_attack")) p->setValueNotifyingHost(p->convertTo0to1(15.0f));
        if (auto* p = apvts.getParameter("others_comp_release")) p->setValueNotifyingHost(p->convertTo0to1(100.0f));
        if (auto* p = apvts.getParameter("others_duck_vocal_enable")) p->setValueNotifyingHost(1.0f);
        if (auto* p = apvts.getParameter("others_duck_snare_enable")) p->setValueNotifyingHost(1.0f);
    }
    else if (genreIndex == 2) // Punchy Metal
    {
        if (auto* p = apvts.getParameter("others_eq_lowcut")) p->setValueNotifyingHost(p->convertTo0to1(140.0f));
        if (auto* p = apvts.getParameter("others_eq_demud")) p->setValueNotifyingHost(p->convertTo0to1(4.0f));
        if (auto* p = apvts.getParameter("others_eq_highcut")) p->setValueNotifyingHost(p->convertTo0to1(13000.0f));
        if (auto* p = apvts.getParameter("others_comp_density")) p->setValueNotifyingHost(p->convertTo0to1(5.5f));
        if (auto* p = apvts.getParameter("others_comp_attack")) p->setValueNotifyingHost(p->convertTo0to1(10.0f));
        if (auto* p = apvts.getParameter("others_comp_release")) p->setValueNotifyingHost(p->convertTo0to1(80.0f));
        if (auto* p = apvts.getParameter("others_duck_vocal_enable")) p->setValueNotifyingHost(1.0f);
        if (auto* p = apvts.getParameter("others_duck_snare_enable")) p->setValueNotifyingHost(1.0f);
    }
    else if (genreIndex == 3) // Pop-Punk
    {
        if (auto* p = apvts.getParameter("others_eq_lowcut")) p->setValueNotifyingHost(p->convertTo0to1(130.0f));
        if (auto* p = apvts.getParameter("others_eq_demud")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
        if (auto* p = apvts.getParameter("others_eq_highcut")) p->setValueNotifyingHost(p->convertTo0to1(17000.0f));
        if (auto* p = apvts.getParameter("others_comp_density")) p->setValueNotifyingHost(p->convertTo0to1(4.0f));
        if (auto* p = apvts.getParameter("others_comp_attack")) p->setValueNotifyingHost(p->convertTo0to1(18.0f));
        if (auto* p = apvts.getParameter("others_comp_release")) p->setValueNotifyingHost(p->convertTo0to1(110.0f));
        if (auto* p = apvts.getParameter("others_duck_vocal_enable")) p->setValueNotifyingHost(1.0f);
        if (auto* p = apvts.getParameter("others_duck_snare_enable")) p->setValueNotifyingHost(1.0f);
    }
    else if (genreIndex == 4) // Vintage Warm
    {
        if (auto* p = apvts.getParameter("others_eq_lowcut")) p->setValueNotifyingHost(p->convertTo0to1(80.0f));
        if (auto* p = apvts.getParameter("others_eq_demud")) p->setValueNotifyingHost(p->convertTo0to1(1.5f));
        if (auto* p = apvts.getParameter("others_eq_highcut")) p->setValueNotifyingHost(p->convertTo0to1(10000.0f));
        if (auto* p = apvts.getParameter("others_comp_density")) p->setValueNotifyingHost(p->convertTo0to1(3.0f));
        if (auto* p = apvts.getParameter("others_comp_attack")) p->setValueNotifyingHost(p->convertTo0to1(30.0f));
        if (auto* p = apvts.getParameter("others_comp_release")) p->setValueNotifyingHost(p->convertTo0to1(180.0f));
        if (auto* p = apvts.getParameter("others_duck_vocal_enable")) p->setValueNotifyingHost(1.0f);
        if (auto* p = apvts.getParameter("others_duck_snare_enable")) p->setValueNotifyingHost(0.0f);
    }
    else if (genreIndex == 5) // Acoustic Ballad
    {
        if (auto* p = apvts.getParameter("others_eq_lowcut")) p->setValueNotifyingHost(p->convertTo0to1(70.0f));
        if (auto* p = apvts.getParameter("others_eq_demud")) p->setValueNotifyingHost(p->convertTo0to1(1.0f));
        if (auto* p = apvts.getParameter("others_eq_highcut")) p->setValueNotifyingHost(p->convertTo0to1(19000.0f));
        if (auto* p = apvts.getParameter("others_comp_density")) p->setValueNotifyingHost(p->convertTo0to1(2.0f));
        if (auto* p = apvts.getParameter("others_comp_attack")) p->setValueNotifyingHost(p->convertTo0to1(35.0f));
        if (auto* p = apvts.getParameter("others_comp_release")) p->setValueNotifyingHost(p->convertTo0to1(220.0f));
        if (auto* p = apvts.getParameter("others_duck_vocal_enable")) p->setValueNotifyingHost(1.0f);
        if (auto* p = apvts.getParameter("others_duck_snare_enable")) p->setValueNotifyingHost(0.0f);
    }

    currentPresetIndex.store(genreIndex, std::memory_order_relaxed);
    isUserModified.store(false, std::memory_order_relaxed);
    lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);
    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    isApplyingGlobalSnapshot.store(false, std::memory_order_relaxed);
    AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(globalHubInstanceId, false, genreIndex);
}

void OthersFixAudioProcessor::saveCustomPresetState()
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

void OthersFixAudioProcessor::restoreCustomPresetState()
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

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AsanovSound::OthersFixAudioProcessor();
}
