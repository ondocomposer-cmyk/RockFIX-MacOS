#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common/KitPresetManager.h"
#include "Common/InstanceRegistry.h"
#include "Common/InterPluginLearnHub.h"
#include "Common/InterPluginRhythmHub.h"

bool GuitarFixAudioProcessor::isTimbralOrStyleParameter(const juce::String& paramId) noexcept
{
    if (paramId == "active_guitar_mode" ||
        paramId == "master_bypass" ||
        paramId == "output_gain" ||
        paramId == "bass_input_trim" ||
        paramId == "rhythm_input_trim" ||
        paramId == "lead_input_trim" ||
        paramId == "ac_input_trim" ||
        paramId == "clean_input_trim" ||
        paramId == "input_trim_db" ||
        paramId == "rhythm_track_mode" ||
        paramId == "ac_gtr_track_mode" ||
        paramId == "clean_track_mode" ||
        paramId == "lead_clean_track_mode" ||
        paramId == "lead_dist_track_mode" ||
        paramId == "limiter_bypass" ||
        paramId == "gate_bypass" ||
        paramId == "comp_bypass" ||
        paramId == "duck_bypass" ||
        paramId == "wizard_completed" ||
        paramId.containsIgnoreCase("amp_sim_on") ||
        paramId.containsIgnoreCase("source_mode") ||
        paramId.containsIgnoreCase("meter"))
    {
        return false;
    }
    return true;
}

void GuitarFixAudioProcessor::applyGenreSnapshot(int genreIndex)
{
    if (genreIndex < 0 || genreIndex >= 6) return;

    if (currentPresetIndex.load(std::memory_order_relaxed) == 6 || isUserModified.load(std::memory_order_relaxed))
    {
        saveCustomPresetState();
    }

    isApplyingGlobalSnapshot.store(true, std::memory_order_relaxed);
    auto pId = static_cast<AsanovSound::KitPresetId>(genreIndex);

    // 1. BASS Guitar
    AsanovSound::KitPresetManager::applyBassPreset(this, pId);

    // 2. RHYTHM DIST Rig & EQ
    int rhyPreset = (genreIndex == 1 ? 2 : (genreIndex == 2 ? 1 : (genreIndex == 3 ? 3 : (genreIndex == 4 ? 5 : (genreIndex == 5 ? 4 : 0)))));
    if (auto* p = apvts.getParameter("rhy_dist_preset"))
        p->setValueNotifyingHost(p->convertTo0to1((float)rhyPreset));

    if (auto* p = apvts.getParameter("rhythm_eq_clarity"))
    {
        float clarity = (genreIndex == 1 ? 1.0f : (genreIndex == 2 ? 1.5f : (genreIndex == 3 ? 1.2f : (genreIndex == 4 ? 0.0f : 0.5f))));
        p->setValueNotifyingHost(p->convertTo0to1(clarity));
    }
    if (auto* p = apvts.getParameter("rhythm_eq_tight"))
    {
        float tight = (genreIndex == 1 ? 1.0f : (genreIndex == 2 ? 2.0f : (genreIndex == 3 ? 1.5f : (genreIndex == 4 ? 0.0f : 0.5f))));
        p->setValueNotifyingHost(p->convertTo0to1(tight));
    }
    if (auto* p = apvts.getParameter("rhythm_eq_bite"))
    {
        float bite = (genreIndex == 1 ? 1.0f : (genreIndex == 2 ? 1.5f : (genreIndex == 3 ? 1.8f : (genreIndex == 4 ? 0.0f : 0.5f))));
        p->setValueNotifyingHost(p->convertTo0to1(bite));
    }
    if (auto* p = apvts.getParameter("rhythm_duck"))
    {
        float duck = (genreIndex == 1 ? 65.0f : (genreIndex == 2 ? 75.0f : (genreIndex == 3 ? 60.0f : (genreIndex == 4 ? 30.0f : (genreIndex == 5 ? 20.0f : 50.0f)))));
        p->setValueNotifyingHost(p->convertTo0to1(duck));
    }
    if (auto* p = apvts.getParameter("rhythm_eq_depth"))
    {
        float depth = (genreIndex == 1 ? 1.0f : (genreIndex == 2 ? 1.5f : (genreIndex == 3 ? 0.8f : (genreIndex == 4 ? -0.5f : (genreIndex == 5 ? -1.0f : 0.0f)))));
        p->setValueNotifyingHost(p->convertTo0to1(depth));
    }

    // 3. ACOUSTIC GUITAR Rig & EQ
    int acPreset = (genreIndex == 1 ? 1 : (genreIndex == 2 ? 4 : (genreIndex == 3 ? 1 : (genreIndex == 4 ? 3 : (genreIndex == 5 ? 2 : 0)))));
    if (auto* p = apvts.getParameter("ac_gtr_preset_idx"))
        p->setValueNotifyingHost(p->convertTo0to1((float)acPreset));

    if (auto* p = apvts.getParameter("ac_body"))
    {
        float body = (genreIndex == 4 ? 1.5f : (genreIndex == 5 ? 1.0f : 0.5f));
        p->setValueNotifyingHost(p->convertTo0to1(body));
    }
    if (auto* p = apvts.getParameter("ac_air"))
    {
        float air = (genreIndex == 2 ? 1.5f : (genreIndex == 3 ? 1.5f : (genreIndex == 1 ? 1.0f : (genreIndex == 5 ? 1.0f : 0.5f))));
        p->setValueNotifyingHost(p->convertTo0to1(air));
    }

    // 4. CLEAN / CRUNCH RHYTHM Rig & EQ
    int cleanPreset = (genreIndex == 1 ? 1 : (genreIndex == 2 ? 4 : (genreIndex == 3 ? 2 : (genreIndex == 4 ? 5 : (genreIndex == 5 ? 0 : 2)))));
    if (auto* p = apvts.getParameter("clean_preset_index"))
        p->setValueNotifyingHost(p->convertTo0to1((float)cleanPreset));

    if (auto* p = apvts.getParameter("clean_eq_body"))
    {
        float body = (genreIndex == 4 ? 40.0f : (genreIndex == 5 ? 30.0f : (genreIndex == 1 ? 20.0f : 0.0f)));
        p->setValueNotifyingHost(p->convertTo0to1(body));
    }
    if (auto* p = apvts.getParameter("clean_eq_bite"))
    {
        float bite = (genreIndex == 3 ? 45.0f : (genreIndex == 2 ? 50.0f : (genreIndex == 1 ? 30.0f : 15.0f)));
        p->setValueNotifyingHost(p->convertTo0to1(bite));
    }

    // 5. LEAD CLEAN / CRUNCH Rig
    int leadCleanPreset = (genreIndex == 1 ? 4 : (genreIndex == 2 ? 4 : (genreIndex == 3 ? 2 : (genreIndex == 4 ? 1 : (genreIndex == 5 ? 5 : 2)))));
    if (auto* p = apvts.getParameter("lead_clean_preset_idx"))
        p->setValueNotifyingHost(p->convertTo0to1((float)leadCleanPreset));

    // 6. LEAD DISTORTION Rig
    int leadDistPreset = (genreIndex == 1 ? 3 : (genreIndex == 2 ? 1 : (genreIndex == 3 ? 3 : (genreIndex == 4 ? 2 : (genreIndex == 5 ? 4 : 0)))));
    if (auto* p = apvts.getParameter("lead_dist_preset"))
        p->setValueNotifyingHost(p->convertTo0to1((float)leadDistPreset));

    currentPresetIndex.store(genreIndex, std::memory_order_relaxed);
    isUserModified.store(false, std::memory_order_relaxed);
    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);
    isApplyingGlobalSnapshot.store(false, std::memory_order_relaxed);
    AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(globalHubInstanceId, false, genreIndex);
}

void GuitarFixAudioProcessor::saveCustomPresetState()
{
    std::map<juce::String, float> map;
    for (auto* param : getParameters())
    {
        if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*>(param))
        {
            map[p->paramID] = p->getValue();
        }
    }
    map["__activeMode"] = (float)activeMode.load(std::memory_order_relaxed);
    map["__bassInputTrimDb"] = bassInputTrimDb.load(std::memory_order_relaxed);
    map["__rhythmInputTrimDb"] = rhythmInputTrimDb.load(std::memory_order_relaxed);

    if (acGtrPresetParam) map["__ac_gtr_preset_idx"] = acGtrPresetParam->load(std::memory_order_relaxed);
    if (acGtrTrackModeParam) map["__ac_gtr_track_mode"] = acGtrTrackModeParam->load(std::memory_order_relaxed);
    if (acGtrDuckParam) map["__ac_gtr_duck"] = acGtrDuckParam->load(std::memory_order_relaxed);
    if (acGtrBodyWarmthParam) map["__ac_gtr_body_warmth"] = acGtrBodyWarmthParam->load(std::memory_order_relaxed);
    if (acGtrBodyNotchParam) map["__ac_gtr_body_notch"] = acGtrBodyNotchParam->load(std::memory_order_relaxed);
    if (acGtrDeboxParam) map["__ac_gtr_debox"] = acGtrDeboxParam->load(std::memory_order_relaxed);
    if (acGtrStrumParam) map["__ac_gtr_strum"] = acGtrStrumParam->load(std::memory_order_relaxed);
    if (acGtrSparkleParam) map["__ac_gtr_sparkle"] = acGtrSparkleParam->load(std::memory_order_relaxed);
    if (acGtrDelayEnableParam) map["__ac_gtr_delay_enable"] = acGtrDelayEnableParam->load(std::memory_order_relaxed);
    if (acGtrDelayMixParam) map["__ac_gtr_delay_mix"] = acGtrDelayMixParam->load(std::memory_order_relaxed);
    if (acGtrHpfTightParam) map["__ac_gtr_hpf_tight"] = acGtrHpfTightParam->load(std::memory_order_relaxed);

    {
        const juce::ScopedLock sl(customStateLock);
        customParamMap = std::move(map);
        hasCustomPresetState.store(true, std::memory_order_release);
    }
}

void GuitarFixAudioProcessor::restoreCustomPresetState()
{
    if (!hasCustomPresetState.load(std::memory_order_relaxed))
        return;

    std::map<juce::String, float> map;
    {
        const juce::ScopedLock sl(customStateLock);
        map = customParamMap;
    }

    isApplyingGlobalSnapshot.store(true, std::memory_order_relaxed);

    for (auto* param : getParameters())
    {
        if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*>(param))
        {
            auto it = map.find(p->paramID);
            if (it != map.end())
            {
                if (p->paramID == "master_bypass" || p->paramID.startsWith("vca_"))
                    continue;

                // Rule #4: Do not touch gate and limit parameters
                if (p->paramID.containsIgnoreCase("gate") || p->paramID.containsIgnoreCase("limit"))
                    continue;

                p->setValueNotifyingHost(it->second);
            }
        }
    }

    if (map.count("__activeMode"))
        setActiveMode((int)map["__activeMode"], false);

    if (map.count("__bassInputTrimDb"))
        setBassInputTrimDb(map["__bassInputTrimDb"]);

    if (map.count("__rhythmInputTrimDb"))
        setRhythmInputTrimDb(map["__rhythmInputTrimDb"]);

    auto restoreAcoustic = [&map, this](const char* key, const juce::String& paramId) {
        if (map.count(key))
        {
            float val = map[key];
            if (auto* p = apvts.getParameter(paramId))
                p->setValueNotifyingHost(p->convertTo0to1(val));
        }
    };
    restoreAcoustic("__ac_gtr_preset_idx", "ac_gtr_preset_idx");
    restoreAcoustic("__ac_gtr_track_mode", "ac_gtr_track_mode");
    restoreAcoustic("__ac_gtr_duck", "ac_gtr_duck");
    restoreAcoustic("__ac_gtr_body_warmth", "ac_gtr_body_warmth");
    restoreAcoustic("__ac_gtr_body_notch", "ac_gtr_body_notch");
    restoreAcoustic("__ac_gtr_debox", "ac_gtr_debox");
    restoreAcoustic("__ac_gtr_strum", "ac_gtr_strum");
    restoreAcoustic("__ac_gtr_sparkle", "ac_gtr_sparkle");
    restoreAcoustic("__ac_gtr_delay_enable", "ac_gtr_delay_enable");
    restoreAcoustic("__ac_gtr_delay_mix", "ac_gtr_delay_mix");
    restoreAcoustic("__ac_gtr_hpf_tight", "ac_gtr_hpf_tight");

    currentPresetIndex.store(6, std::memory_order_relaxed);
    isUserModified.store(true, std::memory_order_relaxed);
    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_relaxed);
    isApplyingGlobalSnapshot.store(false, std::memory_order_relaxed);
    AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(globalHubInstanceId, true, 6);
}

namespace AsanovSound
{

void KitPresetManager::applyBassPreset(GuitarFixAudioProcessor* proc, KitPresetId preset)
{
    if (proc == nullptr || preset == KitPresetId::Custom) return;
    auto& ap = proc->getAPVTS();

    if (preset == KitPresetId::StudioTight)
    {
        setParamNormalized(ap, "bass_recovery", 60.0f);
        setParamNormalized(ap, "bass_clank", 20.0f);
        setParamNormalized(ap, "bass_grit", 25.0f);
        setParamNormalized(ap, "bass_body", 1.0f);
        setParamNormalized(ap, "bass_debox", 1.0f);
        setParamNormalized(ap, "bass_growl", 1.0f);
        setParamNormalized(ap, "bass_bite", 0.5f);
        setParamNormalized(ap, "bass_high_cut", 31.0f);
        setParamNormalized(ap, "bass_density", 4.0f);
        setParamNormalized(ap, "bass_comp_release", 90.0f);
        setParamNormalized(ap, "bass_comp_style", 2.0f);
    }
    else if (preset == KitPresetId::ModernRock)
    {
        setParamNormalized(ap, "bass_recovery", 65.0f);
        setParamNormalized(ap, "bass_clank", 35.0f);
        setParamNormalized(ap, "bass_grit", 40.0f);
        setParamNormalized(ap, "bass_body", 1.5f);
        setParamNormalized(ap, "bass_debox", 1.5f);
        setParamNormalized(ap, "bass_growl", 1.5f);
        setParamNormalized(ap, "bass_bite", 1.0f);
        setParamNormalized(ap, "bass_high_cut", 43.0f);
        setParamNormalized(ap, "bass_density", 4.5f);
        setParamNormalized(ap, "bass_comp_release", 85.0f);
        setParamNormalized(ap, "bass_comp_style", 1.0f);
    }
    else if (preset == KitPresetId::PunchyMetal)
    {
        setParamNormalized(ap, "bass_recovery", 45.0f);
        setParamNormalized(ap, "bass_clank", 65.0f);
        setParamNormalized(ap, "bass_grit", 75.0f);
        setParamNormalized(ap, "bass_body", 0.5f);
        setParamNormalized(ap, "bass_debox", 2.5f);
        setParamNormalized(ap, "bass_growl", 2.5f);
        setParamNormalized(ap, "bass_bite", 2.5f);
        setParamNormalized(ap, "bass_high_cut", 62.0f);
        setParamNormalized(ap, "bass_density", 6.5f);
        setParamNormalized(ap, "bass_comp_release", 70.0f);
        setParamNormalized(ap, "bass_comp_style", 3.0f);
    }
    else if (preset == KitPresetId::VintageWarm)
    {
        setParamNormalized(ap, "bass_recovery", 100.0f);
        setParamNormalized(ap, "bass_clank", 0.0f);
        setParamNormalized(ap, "bass_grit", 15.0f);
        setParamNormalized(ap, "bass_body", 2.5f);
        setParamNormalized(ap, "bass_debox", 0.0f);
        setParamNormalized(ap, "bass_growl", 0.5f);
        setParamNormalized(ap, "bass_bite", 0.0f);
        setParamNormalized(ap, "bass_high_cut", 87.0f);
        setParamNormalized(ap, "bass_density", 3.0f);
        setParamNormalized(ap, "bass_comp_release", 125.0f);
        setParamNormalized(ap, "bass_comp_style", 0.0f);
    }
    else if (preset == KitPresetId::StudioTight)
    {
        setParamNormalized(ap, "bass_recovery", 60.0f);
        setParamNormalized(ap, "bass_clank", 20.0f);
        setParamNormalized(ap, "bass_grit", 25.0f);
        setParamNormalized(ap, "bass_body", 1.0f);
        setParamNormalized(ap, "bass_debox", 1.0f);
        setParamNormalized(ap, "bass_growl", 1.0f);
        setParamNormalized(ap, "bass_bite", 0.5f);
        setParamNormalized(ap, "bass_high_cut", 31.0f);
        setParamNormalized(ap, "bass_density", 4.0f);
        setParamNormalized(ap, "bass_comp_release", 90.0f);
        setParamNormalized(ap, "bass_comp_style", 2.0f);
    }
    else if (preset == KitPresetId::PopPunk)
    {
        setParamNormalized(ap, "bass_recovery", 55.0f);
        setParamNormalized(ap, "bass_clank", 45.0f);
        setParamNormalized(ap, "bass_grit", 45.0f);
        setParamNormalized(ap, "bass_body", 1.0f);
        setParamNormalized(ap, "bass_debox", 2.0f);
        setParamNormalized(ap, "bass_growl", 2.0f);
        setParamNormalized(ap, "bass_bite", 1.5f);
        setParamNormalized(ap, "bass_high_cut", 45.0f);
        setParamNormalized(ap, "bass_density", 5.0f);
        setParamNormalized(ap, "bass_comp_release", 75.0f);
        setParamNormalized(ap, "bass_comp_style", 1.0f);
    }
    else if (preset == KitPresetId::AcousticBallad)
    {
        setParamNormalized(ap, "bass_recovery", 90.0f);
        setParamNormalized(ap, "bass_clank", 5.0f);
        setParamNormalized(ap, "bass_grit", 10.0f);
        setParamNormalized(ap, "bass_body", 2.0f);
        setParamNormalized(ap, "bass_debox", 0.5f);
        setParamNormalized(ap, "bass_growl", 0.5f);
        setParamNormalized(ap, "bass_bite", 0.0f);
        setParamNormalized(ap, "bass_high_cut", 25.0f);
        setParamNormalized(ap, "bass_density", 2.5f);
        setParamNormalized(ap, "bass_comp_release", 120.0f);
        setParamNormalized(ap, "bass_comp_style", 0.0f);
    }
}
} // namespace AsanovSound

GuitarFixAudioProcessor::GuitarFixAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    , apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    instanceUniqueId = static_cast<uint32_t>(juce::Random::getSystemRandom().nextInt(0x7fffffff));
    historyL.resize(HistoryLength, 0.0f);
    historyR.resize(HistoryLength, 0.0f);

    GuitarFixCommon::InstanceRegistry::getInstance().registerInstance(this);
    lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);
    globalHubInstanceId = AsanovSound::InterPluginGlobalHub::getInstance().registerPluginInstance(AsanovSound::PluginSuiteType::GuitarFIX, currentTrackName, activeMode.load(std::memory_order_relaxed));
    bool initSc = (activeMode.load(std::memory_order_relaxed) == 0 && AsanovSound::InterPluginKickBus::getInstance().isKickActive());
    AsanovSound::InterPluginGlobalHub::getInstance().updateHealthStatus(
        globalHubInstanceId,
        hasMonoRoutingError.load(std::memory_order_relaxed),
        hasInputOverload.load(std::memory_order_relaxed),
        activeMode.load(std::memory_order_relaxed),
        initSc,
        isTrackCalibrated.load(std::memory_order_relaxed));
    AsanovSound::InterPluginOfflineScanner::getInstance().registerClient(this);

    apvts.addParameterListener("active_guitar_mode", this);
    apvts.addParameterListener("bass_comp_style", this);
    apvts.addParameterListener("bass_input_trim", this);
    apvts.addParameterListener("rhythm_input_trim", this);
    apvts.addParameterListener("output_gain", this);
    apvts.addParameterListener("rhythm_duck", this);
    apvts.addParameterListener("rhythm_eq_clarity", this);
    apvts.addParameterListener("rhythm_eq_tight", this);
    apvts.addParameterListener("rhythm_eq_depth", this);
    apvts.addParameterListener("rhythm_eq_bite", this);
    apvts.addParameterListener("rhythm_eq_smooth", this);
    apvts.addParameterListener("rhy_dist_harsh", this);
    apvts.addParameterListener("rhy_dist_preset", this);
    apvts.addParameterListener("ac_gtr_preset_idx", this);
    apvts.addParameterListener("ac_gtr_duck", this);
    apvts.addParameterListener("ac_gtr_body_warmth", this);
    apvts.addParameterListener("ac_gtr_body_notch", this);
    apvts.addParameterListener("ac_gtr_debox", this);
    apvts.addParameterListener("ac_gtr_strum", this);
    apvts.addParameterListener("ac_gtr_sparkle", this);
    apvts.addParameterListener("ac_gtr_delay_enable", this);
    apvts.addParameterListener("ac_gtr_delay_mix", this);

    // Clean / Crunch Parameter Listeners
    apvts.addParameterListener("clean_preset_index", this);
    apvts.addParameterListener("clean_eq_tight", this);
    apvts.addParameterListener("clean_eq_body", this);
    apvts.addParameterListener("clean_eq_box", this);
    apvts.addParameterListener("clean_eq_bite", this);
    apvts.addParameterListener("clean_eq_sparkle", this);
    apvts.addParameterListener("clean_comp_density", this);
    apvts.addParameterListener("clean_comp_release", this);

    // Lead Clean / Crunch Parameter Listeners
    apvts.addParameterListener("lead_clean_preset_idx", this);
    apvts.addParameterListener("lead_clean_eq_hpf", this);
    apvts.addParameterListener("lead_clean_eq_body", this);
    apvts.addParameterListener("lead_clean_eq_nose", this);
    apvts.addParameterListener("lead_clean_eq_sing", this);
    apvts.addParameterListener("lead_clean_eq_silk", this);
    apvts.addParameterListener("lead_clean_comp_sustain", this);
    apvts.addParameterListener("lead_clean_comp_release", this);
    apvts.addParameterListener("lead_clean_delay_enable", this);
    apvts.addParameterListener("lead_clean_delay_mix", this);
    apvts.addParameterListener("lead_clean_reverb_send", this);
    apvts.addParameterListener("lead_clean_space_duck", this);

    // Lead Distortion Parameter Listeners
    apvts.addParameterListener("lead_dist_preset", this);
    apvts.addParameterListener("lead_dist_eq_hpf", this);
    apvts.addParameterListener("lead_dist_eq_body", this);
    apvts.addParameterListener("lead_dist_eq_aggression", this);
    apvts.addParameterListener("lead_dist_eq_bright", this);
    apvts.addParameterListener("lead_dist_comp_sustain", this);
    apvts.addParameterListener("lead_dist_comp_release", this);
    apvts.addParameterListener("lead_dist_delay_enable", this);
    apvts.addParameterListener("lead_dist_reverb_enable", this);
    apvts.addParameterListener("lead_dist_space_delay", this);
    apvts.addParameterListener("lead_dist_space_reverb", this);
    apvts.addParameterListener("lead_dist_space_duck", this);

    instanceId = (uint64_t)juce::Random::getSystemRandom().nextInt64();
    if (instanceId == 0) instanceId = 1;

    masterBypassParam = apvts.getRawParameterValue("master_bypass");
    outputGainParam   = apvts.getRawParameterValue("output_gain");
    bassBypassParam   = apvts.getRawParameterValue("bass_bypass");
    bassRecoveryParam = apvts.getRawParameterValue("bass_recovery");
    bassClankParam    = apvts.getRawParameterValue("bass_clank");
    bassGritParam     = apvts.getRawParameterValue("bass_grit");
    bassBodyParam     = apvts.getRawParameterValue("bass_body");
    bassDeboxParam    = apvts.getRawParameterValue("bass_debox");
    bassGrowlParam    = apvts.getRawParameterValue("bass_growl");
    bassBiteParam     = apvts.getRawParameterValue("bass_bite");
    bassHighCutParam  = apvts.getRawParameterValue("bass_high_cut");
    bassDensityParam  = apvts.getRawParameterValue("bass_density");
    bassCompRelParam  = apvts.getRawParameterValue("bass_comp_release");
    bassCompStyleParam = apvts.getRawParameterValue("bass_comp_style");
    rhythmTrackModeParam = apvts.getRawParameterValue("rhythm_track_mode");
    rhythmDuckParam      = apvts.getRawParameterValue("rhythm_duck");
    rhythmEqClarityParam = apvts.getRawParameterValue("rhythm_eq_clarity");
    rhythmEqTightParam   = apvts.getRawParameterValue("rhythm_eq_tight");
    rhythmEqDepthParam   = apvts.getRawParameterValue("rhythm_eq_depth");
    rhythmEqBiteParam    = apvts.getRawParameterValue("rhythm_eq_bite");
    rhythmEqSmoothParam  = apvts.getRawParameterValue("rhythm_eq_smooth");
    rhyDistHarshParam    = apvts.getRawParameterValue("rhy_dist_harsh");
    rhythmInputTrimParam = apvts.getRawParameterValue("rhythm_input_trim");
    rhyDistInputModeParam = apvts.getRawParameterValue("rhy_dist_input_mode");
    rhyDistPresetParam    = apvts.getRawParameterValue("rhy_dist_preset");
    rhyDistDriveParam     = apvts.getRawParameterValue("rhy_dist_drive");
    rhyDistWidthParam     = apvts.getRawParameterValue("rhy_dist_width");

    // AC GTR Cached Parameters
    acGtrTrackModeParam   = apvts.getRawParameterValue("ac_gtr_track_mode");
    acGtrPresetParam      = apvts.getRawParameterValue("ac_gtr_preset_idx");
    acGtrDuckParam        = apvts.getRawParameterValue("ac_gtr_duck");
    acGtrInputModeParam   = apvts.getRawParameterValue("ac_gtr_input_mode");
    acGtrSourceChanParam  = apvts.getRawParameterValue("ac_gtr_source_channel");
    acGtrBodyWarmthParam  = apvts.getRawParameterValue("ac_gtr_body_warmth");
    acGtrDelayEnableParam = apvts.getRawParameterValue("ac_gtr_delay_enable");
    acGtrDelayMixParam    = apvts.getRawParameterValue("ac_gtr_delay_mix");
    acGtrHpfTightParam    = apvts.getRawParameterValue("ac_gtr_hpf_tight");
    acGtrBodyNotchParam   = apvts.getRawParameterValue("ac_gtr_body_notch");
    acGtrDeboxParam       = apvts.getRawParameterValue("ac_gtr_debox");
    acGtrStrumParam       = apvts.getRawParameterValue("ac_gtr_strum");
    acGtrSparkleParam     = apvts.getRawParameterValue("ac_gtr_sparkle");
    acGtrBypassParam      = apvts.getRawParameterValue("ac_gtr_bypass");

    // Clean / Crunch Cached Parameters
    cleanModeIndexParam   = apvts.getRawParameterValue("clean_mode_index");
    cleanPresetIndexParam = apvts.getRawParameterValue("clean_preset_index");
    cleanDuckParam        = apvts.getRawParameterValue("clean_duck");
    cleanEqTightParam     = apvts.getRawParameterValue("clean_eq_tight");
    cleanEqBodyParam      = apvts.getRawParameterValue("clean_eq_body");
    cleanEqBoxParam       = apvts.getRawParameterValue("clean_eq_box");
    cleanEqBiteParam      = apvts.getRawParameterValue("clean_eq_bite");
    cleanEqSparkleParam   = apvts.getRawParameterValue("clean_eq_sparkle");
    cleanCompDensityParam = apvts.getRawParameterValue("clean_comp_density");
    cleanCompReleaseParam = apvts.getRawParameterValue("clean_comp_release");
    cleanBypassParam      = apvts.getRawParameterValue("clean_bypass");

    // Lead Clean / Crunch Cached Parameters
    leadCleanVocalModeParam   = apvts.getRawParameterValue("lead_clean_vocal_mode");
    leadCleanPresetIdxParam   = apvts.getRawParameterValue("lead_clean_preset_idx");
    leadCleanEqHpfParam       = apvts.getRawParameterValue("lead_clean_eq_hpf");
    leadCleanEqBodyParam      = apvts.getRawParameterValue("lead_clean_eq_body");
    leadCleanEqNoseParam      = apvts.getRawParameterValue("lead_clean_eq_nose");
    leadCleanEqSingParam      = apvts.getRawParameterValue("lead_clean_eq_sing");
    leadCleanEqSilkParam      = apvts.getRawParameterValue("lead_clean_eq_silk");
    leadCleanCompSustainParam = apvts.getRawParameterValue("lead_clean_comp_sustain");
    leadCleanCompReleaseParam = apvts.getRawParameterValue("lead_clean_comp_release");
    leadCleanDelayEnableParam = apvts.getRawParameterValue("lead_clean_delay_enable");
    leadCleanDelayMixParam    = apvts.getRawParameterValue("lead_clean_delay_mix");
    leadCleanReverbSendParam  = apvts.getRawParameterValue("lead_clean_reverb_send");
    leadCleanSpaceDuckParam   = apvts.getRawParameterValue("lead_clean_space_duck");
    leadCleanBypassParam      = apvts.getRawParameterValue("lead_clean_bypass");

    // Lead Distortion Cached Parameters
    leadDistVocalModeParam    = apvts.getRawParameterValue("lead_dist_vocal_mode");
    leadDistPresetParam       = apvts.getRawParameterValue("lead_dist_preset");
    leadDistEqHpfParam        = apvts.getRawParameterValue("lead_dist_eq_hpf");
    leadDistEqBodyParam       = apvts.getRawParameterValue("lead_dist_eq_body");
    leadDistEqAggressionParam = apvts.getRawParameterValue("lead_dist_eq_aggression");
    leadDistEqBrightParam     = apvts.getRawParameterValue("lead_dist_eq_bright");
    leadDistCompSustainParam  = apvts.getRawParameterValue("lead_dist_comp_sustain");
    leadDistCompReleaseParam  = apvts.getRawParameterValue("lead_dist_comp_release");
    leadDistDelayEnableParam  = apvts.getRawParameterValue("lead_dist_delay_enable");
    leadDistReverbEnableParam = apvts.getRawParameterValue("lead_dist_reverb_enable");
    leadDistSpaceDelayParam   = apvts.getRawParameterValue("lead_dist_space_delay");
    leadDistSpaceReverbParam  = apvts.getRawParameterValue("lead_dist_space_reverb");
    leadDistSpaceDuckParam    = apvts.getRawParameterValue("lead_dist_space_duck");
    leadDistBypassParam       = apvts.getRawParameterValue("lead_dist_bypass");

    // Wizard & Amp Sim Parameters
    wizardCompletedParam     = apvts.getRawParameterValue("wizard_completed");
    rhyDistAmpSimOnParam     = apvts.getRawParameterValue("rhy_dist_amp_sim_on");
    acGtrAmpSimOnParam       = apvts.getRawParameterValue("ac_gtr_amp_sim_on");
    cleanCrunchAmpSimOnParam = apvts.getRawParameterValue("clean_crunch_amp_sim_on");
    leadCleanAmpSimOnParam   = apvts.getRawParameterValue("lead_clean_amp_sim_on");
    leadDistAmpSimOnParam    = apvts.getRawParameterValue("lead_dist_amp_sim_on");

    // 3-Mode Signal Source Parameters
    rhyDistSourceModeParam     = apvts.getRawParameterValue("rhy_dist_source_mode");
    cleanCrunchSourceModeParam = apvts.getRawParameterValue("clean_crunch_source_mode");
    leadCleanSourceModeParam   = apvts.getRawParameterValue("lead_clean_source_mode");
    leadDistSourceModeParam    = apvts.getRawParameterValue("lead_dist_source_mode");

    auto* modeParam = apvts.getRawParameterValue("active_guitar_mode");
    if (modeParam != nullptr)
        activeMode.store((int)modeParam->load(), std::memory_order_relaxed);

    apvts.state.addListener(this);
    historyManager.bind(
        [this](juce::MemoryBlock& mb) { getStateInformation(mb); },
        [this](const void* data, int sizeInBytes) { setStateInformation(data, sizeInBytes); }
    );
}

static AsanovSound::VcaGroupId guitarModeToVcaGroup(int m)
{
    switch (m)
    {
        case 0: return AsanovSound::VcaGroupId::Bass;     // Bass
        case 1: return AsanovSound::VcaGroupId::AcGtr;    // AcGtr
        case 2: return AsanovSound::VcaGroupId::RhyGtr;    // RhyDist
        case 3: return AsanovSound::VcaGroupId::RhyCrunch; // CleanCrunch
        case 4: return AsanovSound::VcaGroupId::LeadGtr;  // LeadCleanCrunch
        case 5: return AsanovSound::VcaGroupId::LeadGtr;  // LeadDist
        default: return AsanovSound::VcaGroupId::None;    // AcBus (6), DistBus (7)
    }
}

GuitarFixAudioProcessor::~GuitarFixAudioProcessor()
{
    historyManager.unbind();
    apvts.state.removeListener(this);
    *aliveToken = false;
    int currentMode = activeMode.load(std::memory_order_relaxed);
    if (currentMode == (int)GuitarMode::LeadCleanCrunch || currentMode == (int)GuitarMode::LeadDist)
    {
        AsanovSound::InterPluginLeadBus::getInstance().unregisterLead();
    }

    auto vcaGrp = guitarModeToVcaGroup(currentMode);
    if (vcaGrp != AsanovSound::VcaGroupId::None)
        AsanovSound::InterPluginGlobalHub::getInstance().unregisterVcaInstance(vcaGrp);

    cancelPendingUpdate();
    AsanovSound::InterPluginOfflineScanner::getInstance().unregisterClient(this);
    GuitarFixCommon::InstanceRegistry::getInstance().unregisterInstance(this);
    AsanovSound::InterPluginGlobalHub::getInstance().unregisterPluginInstance(globalHubInstanceId);
    apvts.removeParameterListener("active_guitar_mode", this);
    apvts.removeParameterListener("bass_comp_style", this);
    apvts.removeParameterListener("bass_input_trim", this);
    apvts.removeParameterListener("rhythm_input_trim", this);
    apvts.removeParameterListener("output_gain", this);
    apvts.removeParameterListener("rhythm_duck", this);
    apvts.removeParameterListener("rhythm_eq_clarity", this);
    apvts.removeParameterListener("rhythm_eq_tight", this);
    apvts.removeParameterListener("rhythm_eq_depth", this);
    apvts.removeParameterListener("rhythm_eq_bite", this);
    apvts.removeParameterListener("rhythm_eq_smooth", this);
    apvts.removeParameterListener("rhy_dist_harsh", this);
    apvts.removeParameterListener("rhy_dist_preset", this);
    apvts.removeParameterListener("ac_gtr_preset_idx", this);
    apvts.removeParameterListener("ac_gtr_duck", this);
    apvts.removeParameterListener("ac_gtr_body_warmth", this);
    apvts.removeParameterListener("ac_gtr_body_notch", this);
    apvts.removeParameterListener("ac_gtr_debox", this);
    apvts.removeParameterListener("ac_gtr_strum", this);
    apvts.removeParameterListener("ac_gtr_sparkle", this);
    apvts.removeParameterListener("ac_gtr_delay_enable", this);
    apvts.removeParameterListener("ac_gtr_delay_mix", this);

    apvts.removeParameterListener("clean_preset_index", this);
    apvts.removeParameterListener("clean_eq_tight", this);
    apvts.removeParameterListener("clean_eq_body", this);
    apvts.removeParameterListener("clean_eq_box", this);
    apvts.removeParameterListener("clean_eq_bite", this);
    apvts.removeParameterListener("clean_eq_sparkle", this);
    apvts.removeParameterListener("clean_comp_density", this);
    apvts.removeParameterListener("clean_comp_release", this);

    apvts.removeParameterListener("lead_clean_preset_idx", this);
    apvts.removeParameterListener("lead_clean_eq_hpf", this);
    apvts.removeParameterListener("lead_clean_eq_body", this);
    apvts.removeParameterListener("lead_clean_eq_nose", this);
    apvts.removeParameterListener("lead_clean_eq_sing", this);
    apvts.removeParameterListener("lead_clean_eq_silk", this);
    apvts.removeParameterListener("lead_clean_comp_sustain", this);
    apvts.removeParameterListener("lead_clean_comp_release", this);
    apvts.removeParameterListener("lead_clean_delay_enable", this);
    apvts.removeParameterListener("lead_clean_delay_mix", this);
    apvts.removeParameterListener("lead_clean_reverb_send", this);
    apvts.removeParameterListener("lead_clean_space_duck", this);

    // Lead Distortion Parameter Listeners
    apvts.removeParameterListener("lead_dist_preset", this);
    apvts.removeParameterListener("lead_dist_eq_hpf", this);
    apvts.removeParameterListener("lead_dist_eq_body", this);
    apvts.removeParameterListener("lead_dist_eq_aggression", this);
    apvts.removeParameterListener("lead_dist_eq_bright", this);
    apvts.removeParameterListener("lead_dist_comp_sustain", this);
    apvts.removeParameterListener("lead_dist_comp_release", this);
    apvts.removeParameterListener("lead_dist_delay_enable", this);
    apvts.removeParameterListener("lead_dist_reverb_enable", this);
    apvts.removeParameterListener("lead_dist_space_delay", this);
    apvts.removeParameterListener("lead_dist_space_reverb", this);
    apvts.removeParameterListener("lead_dist_space_duck", this);
}

void GuitarFixAudioProcessor::updateTrackProperties(const TrackProperties& properties)
{
    if (properties.name.isNotEmpty())
    {
        currentTrackName = properties.name;
        AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceTrackName(globalHubInstanceId, currentTrackName);

        if (!hasManualModuleSelection.load(std::memory_order_relaxed) &&
            !welcomeDismissed.load(std::memory_order_relaxed) &&
            !hasAutoRoutedOnce.load(std::memory_order_relaxed))
        {
            auto route = AsanovSound::TrackNameAutoRouter::detectGuitarMode(properties.name);
            if (route.matched)
            {
                hasAutoRoutedOnce.store(true, std::memory_order_relaxed);
                isAutoRoutingInProgress.store(true, std::memory_order_relaxed);

                auto applyAutoRoute = [this, route, trackName = properties.name]()
                {
                    setActiveMode(route.targetMode, true);
                    welcomeDismissed.store(true, std::memory_order_relaxed);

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

void GuitarFixAudioProcessor::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& property)
{
    if (isRestoringState.load(std::memory_order_relaxed) || historyManager.isCurrentlyRestoring())
        return;

    if (property == juce::Identifier("value"))
        historyManager.markDirty();
}

void GuitarFixAudioProcessor::parameterChanged(const juce::String& parameterID, float newValue)
{
    if (isRestoringState.load(std::memory_order_relaxed) || historyManager.isCurrentlyRestoring())
        return;

    historyManager.markDirty();

    int64_t now = juce::Time::currentTimeMillis();
    if (now - lastPresetAppliedTimeMs.load(std::memory_order_relaxed) < 800)
        return;

    if (!isApplyingGlobalSnapshot.load(std::memory_order_relaxed) && !isRestoringState.load(std::memory_order_relaxed))
    {
        if (isTimbralOrStyleParameter(parameterID))
        {
            isUserModified.store(true, std::memory_order_relaxed);
            currentPresetIndex.store(6, std::memory_order_relaxed);
            saveCustomPresetState();
            AsanovSound::InterPluginGlobalHub::getInstance().updateInstanceStatus(globalHubInstanceId, true, 6);
        }
    }

    if (parameterID == "bass_comp_style")
    {
        comp.setStyle((int)std::round(newValue));
    }
    else if (parameterID == "bass_input_trim")
    {
        bassInputTrimDb.store(newValue, std::memory_order_relaxed);
        bassInputTrimSmoothed.setTargetValue(juce::Decibels::decibelsToGain(newValue));
    }
    else if (parameterID == "rhythm_input_trim")
    {
        rhythmInputTrimDb.store(newValue, std::memory_order_relaxed);
        rhythmInputTrimSmoothed.setTargetValue(juce::Decibels::decibelsToGain(newValue));
    }
    else if (parameterID == "active_guitar_mode")
    {
        activeMode.store((int)newValue, std::memory_order_relaxed);
        if (!hasRestoredProjectState.load(std::memory_order_relaxed))
        {
            if ((int)newValue == (int)GuitarMode::RhyDist)
            {
                auto& hub = AsanovSound::InterPluginRhythmHub::getInstance();
                if (hub.getRhythmPresetEpoch() > 0)
                {
                    int hubPreset = hub.getRhythmPresetIndex();
                    applySyncedRhythmParam("rhy_dist_preset", (float)hubPreset);
                }
            }
            else if ((int)newValue == (int)GuitarMode::AcGtr)
            {
                auto& acHub = AsanovSound::InterPluginAcousticHub::getInstance();
                if (acHub.getAcousticPresetEpoch() > 0)
                {
                    int hubPreset = acHub.getAcousticPresetIndex();
                    applySyncedAcousticParam("ac_gtr_preset_idx", (float)hubPreset);
                }
                if (acHub.getSyncEpoch() > 0)
                {
                    applySyncedAcousticParam("output_gain", acHub.getMasterOutputGain());
                    applySyncedAcousticParam("ac_gtr_duck", acHub.getAcousticDuck());
                    applySyncedAcousticParam("ac_gtr_body_warmth", acHub.getEqBodyWarmth());
                    applySyncedAcousticParam("ac_gtr_body_notch", acHub.getEqBodyNotch());
                    applySyncedAcousticParam("ac_gtr_debox", acHub.getEqDebox());
                    applySyncedAcousticParam("ac_gtr_strum", acHub.getEqStrum());
                    applySyncedAcousticParam("ac_gtr_sparkle", acHub.getEqSparkle());
                    applySyncedAcousticParam("ac_gtr_delay_enable", acHub.getDelayEnable());
                    applySyncedAcousticParam("ac_gtr_delay_mix", acHub.getDelayMix());
                }
            }
            else if ((int)newValue == (int)GuitarMode::CleanCrunch)
            {
                auto& syncHub = AsanovSound::CleanCrunchSyncHub::getInstance();
                if (syncHub.getSyncEpoch() > 0)
                {
                    auto state = syncHub.getState();
                    applyCleanCrunchSyncedState(state);
                }
            }
            else if ((int)newValue == (int)GuitarMode::LeadCleanCrunch)
            {
                auto& syncHub = AsanovSound::LeadCleanCrunchSyncHub::getInstance();
                if (syncHub.getSyncEpoch() > 0)
                {
                    auto state = syncHub.getState();
                    applyLeadCleanCrunchSyncedState(state);
                }
            }
            else if ((int)newValue == (int)GuitarMode::LeadDist)
            {
                auto& syncHub = AsanovSound::LeadDistSyncHub::getInstance();
                if (syncHub.getSyncEpoch() > 0)
                {
                    auto state = syncHub.getState();
                    applyLeadDistSyncedState(state);
                }
            }
        }
    }
    else if (activeMode.load(std::memory_order_relaxed) == (int)GuitarMode::RhyDist)
    {
        if (parameterID == "output_gain" ||
            parameterID == "rhythm_duck" ||
            parameterID == "rhythm_eq_clarity" ||
            parameterID == "rhythm_eq_tight" ||
            parameterID == "rhythm_eq_depth" ||
            parameterID == "rhythm_eq_bite" ||
            parameterID == "rhythm_eq_smooth" ||
            parameterID == "rhy_dist_harsh" ||
            parameterID == "rhy_dist_preset")
        {
            if (!isSyncingRhythmParam.load(std::memory_order_relaxed))
            {
                syncRhythmParamToOtherInstances(parameterID, newValue);
            }
        }
    }
    else if (activeMode.load(std::memory_order_relaxed) == (int)GuitarMode::AcGtr)
    {
        if (parameterID == "output_gain" ||
            parameterID == "ac_gtr_preset_idx" ||
            parameterID == "ac_gtr_duck" ||
            parameterID == "ac_gtr_body_warmth" ||
            parameterID == "ac_gtr_body_notch" ||
            parameterID == "ac_gtr_debox" ||
            parameterID == "ac_gtr_strum" ||
            parameterID == "ac_gtr_sparkle" ||
            parameterID == "ac_gtr_delay_enable" ||
            parameterID == "ac_gtr_delay_mix")
        {
            if (!isSyncingAcousticParam.load(std::memory_order_relaxed))
            {
                syncAcousticParamToOtherInstances(parameterID, newValue);
            }
        }
    }
    else if (activeMode.load(std::memory_order_relaxed) == (int)GuitarMode::CleanCrunch)
    {
        if (parameterID == "output_gain" ||
            parameterID == "clean_preset_index" ||
            parameterID == "clean_eq_tight" ||
            parameterID == "clean_eq_body" ||
            parameterID == "clean_eq_box" ||
            parameterID == "clean_eq_bite" ||
            parameterID == "clean_eq_sparkle" ||
            parameterID == "clean_comp_density" ||
            parameterID == "clean_comp_release")
        {
            if (!isUpdatingCleanCrunchProgrammatically.load(std::memory_order_relaxed))
            {
                syncCleanCrunchToOtherInstances();
            }
        }
    }
    else if (activeMode.load(std::memory_order_relaxed) == (int)GuitarMode::LeadCleanCrunch)
    {
        if (parameterID == "lead_clean_preset_idx" ||
            parameterID == "lead_clean_eq_hpf" ||
            parameterID == "lead_clean_eq_body" ||
            parameterID == "lead_clean_eq_nose" ||
            parameterID == "lead_clean_eq_sing" ||
            parameterID == "lead_clean_eq_silk" ||
            parameterID == "lead_clean_comp_sustain" ||
            parameterID == "lead_clean_comp_release" ||
            parameterID == "lead_clean_delay_enable" ||
            parameterID == "lead_clean_delay_mix" ||
            parameterID == "lead_clean_reverb_send")
        {
            if (!isUpdatingLeadCleanProgrammatically.load(std::memory_order_relaxed))
            {
                syncLeadCleanCrunchToOtherInstances();
            }
        }
    }
    else if (activeMode.load(std::memory_order_relaxed) == (int)GuitarMode::LeadDist)
    {
        if (parameterID == "lead_dist_preset" ||
            parameterID == "lead_dist_eq_hpf" ||
            parameterID == "lead_dist_eq_body" ||
            parameterID == "lead_dist_eq_aggression" ||
            parameterID == "lead_dist_eq_bright" ||
            parameterID == "lead_dist_comp_sustain" ||
            parameterID == "lead_dist_comp_release" ||
            parameterID == "lead_dist_space_delay" ||
            parameterID == "lead_dist_space_reverb" ||
            parameterID == "lead_dist_space_duck")
        {
            if (!isUpdatingLeadDistProgrammatically.load(std::memory_order_relaxed))
            {
                syncLeadDistToOtherInstances();
            }
        }
    }
}

void GuitarFixAudioProcessor::syncRhythmParamToOtherInstances(const juce::String& paramID, float newValue)
{
    if (isRestoringState.load(std::memory_order_relaxed))
        return;

    isSyncingRhythmParam.store(true, std::memory_order_relaxed);

    // Broadcast to process-wide IPC shared memory
    AsanovSound::InterPluginRhythmHub::getInstance().broadcastParam(paramID, newValue);

    // Direct in-process notification to other GuitarFIX instances in Rhythm mode
    auto instances = GuitarFixCommon::InstanceRegistry::getInstance().getAllInstances();
    for (auto* proc : instances)
    {
        if (proc != nullptr && proc != this && proc->getActiveMode() == (int)GuitarMode::RhyDist)
        {
            proc->applySyncedRhythmParam(paramID, newValue);
        }
    }

    isSyncingRhythmParam.store(false, std::memory_order_relaxed);
}

void GuitarFixAudioProcessor::applySyncedRhythmParam(const juce::String& paramID, float newValue)
{
    isSyncingRhythmParam.store(true, std::memory_order_relaxed);
    if (auto* param = apvts.getParameter(paramID))
    {
        param->setValueNotifyingHost(param->convertTo0to1(newValue));
    }
    isSyncingRhythmParam.store(false, std::memory_order_relaxed);
}

void GuitarFixAudioProcessor::syncAcousticParamToOtherInstances(const juce::String& paramID, float newValue)
{
    if (isRestoringState.load(std::memory_order_relaxed))
        return;

    isSyncingAcousticParam.store(true, std::memory_order_relaxed);

    // Broadcast to process-wide IPC shared memory with sender instanceId
    AsanovSound::InterPluginAcousticHub::getInstance().broadcastParam(paramID, newValue, instanceId);

    // Direct in-process notification to other GuitarFIX instances in Acoustic Guitar mode
    auto instances = GuitarFixCommon::InstanceRegistry::getInstance().getAllInstances();
    for (auto* proc : instances)
    {
        if (proc != nullptr && proc != this && proc->getActiveMode() == (int)GuitarMode::AcGtr)
        {
            proc->applySyncedAcousticParam(paramID, newValue);
        }
    }

    isSyncingAcousticParam.store(false, std::memory_order_relaxed);
}

void GuitarFixAudioProcessor::applySyncedAcousticParam(const juce::String& paramID, float newValue)
{
    isSyncingAcousticParam.store(true, std::memory_order_relaxed);
    if (auto* param = apvts.getParameter(paramID))
    {
        param->setValueNotifyingHost(param->convertTo0to1(newValue));
    }
    isSyncingAcousticParam.store(false, std::memory_order_relaxed);
}

void GuitarFixAudioProcessor::syncCleanCrunchToOtherInstances()
{
    if (isRestoringState.load(std::memory_order_relaxed))
        return;

    if (isUpdatingCleanCrunchProgrammatically.load(std::memory_order_relaxed))
        return;

    AsanovSound::CleanCrunchSyncHub::SharedState state;
    state.presetIndex = cleanPresetIndexParam ? (int)std::round(cleanPresetIndexParam->load(std::memory_order_relaxed)) : 0;
    state.hpfTight    = cleanEqTightParam     ? cleanEqTightParam->load(std::memory_order_relaxed) : 0.0f;
    state.bodyWarmth  = cleanEqBodyParam      ? cleanEqBodyParam->load(std::memory_order_relaxed) : 0.0f;
    state.boxDip      = cleanEqBoxParam       ? cleanEqBoxParam->load(std::memory_order_relaxed) : 0.0f;
    state.biteAttack  = cleanEqBiteParam      ? cleanEqBiteParam->load(std::memory_order_relaxed) : 0.0f;
    state.sparkleAir  = cleanEqSparkleParam   ? cleanEqSparkleParam->load(std::memory_order_relaxed) : 0.0f;
    state.compDensity = cleanCompDensityParam ? cleanCompDensityParam->load(std::memory_order_relaxed) : 0.0f;
    state.compRelease = cleanCompReleaseParam ? cleanCompReleaseParam->load(std::memory_order_relaxed) : 120.0f;
    state.outputGainDb = outputGainParam      ? outputGainParam->load(std::memory_order_relaxed) : 0.0f;

    AsanovSound::CleanCrunchSyncHub::getInstance().broadcastChange(state, instanceId);

    // Direct in-process notification to other GuitarFIX instances in Clean / Crunch mode
    auto instances = GuitarFixCommon::InstanceRegistry::getInstance().getAllInstances();
    for (auto* proc : instances)
    {
        if (proc != nullptr && proc != this && proc->getActiveMode() == (int)GuitarMode::CleanCrunch)
        {
            proc->applyCleanCrunchSyncedState(state);
        }
    }
}

void GuitarFixAudioProcessor::applyCleanCrunchSyncedState(const AsanovSound::CleanCrunchSyncHub::SharedState& state)
{
    isUpdatingCleanCrunchProgrammatically.store(true, std::memory_order_relaxed);

    if (auto* p = apvts.getParameter("clean_preset_index"))
        p->setValueNotifyingHost(p->convertTo0to1((float)state.presetIndex));
    if (auto* p = apvts.getParameter("clean_eq_tight"))
        p->setValueNotifyingHost(p->convertTo0to1(state.hpfTight));
    if (auto* p = apvts.getParameter("clean_eq_body"))
        p->setValueNotifyingHost(p->convertTo0to1(state.bodyWarmth));
    if (auto* p = apvts.getParameter("clean_eq_box"))
        p->setValueNotifyingHost(p->convertTo0to1(state.boxDip));
    if (auto* p = apvts.getParameter("clean_eq_bite"))
        p->setValueNotifyingHost(p->convertTo0to1(state.biteAttack));
    if (auto* p = apvts.getParameter("clean_eq_sparkle"))
        p->setValueNotifyingHost(p->convertTo0to1(state.sparkleAir));
    if (auto* p = apvts.getParameter("clean_comp_density"))
        p->setValueNotifyingHost(p->convertTo0to1(state.compDensity));
    if (auto* p = apvts.getParameter("clean_comp_release"))
        p->setValueNotifyingHost(p->convertTo0to1(state.compRelease));
    if (auto* p = apvts.getParameter("output_gain"))
        p->setValueNotifyingHost(p->convertTo0to1(state.outputGainDb));

    isUpdatingCleanCrunchProgrammatically.store(false, std::memory_order_relaxed);
}

void GuitarFixAudioProcessor::syncLeadCleanCrunchToOtherInstances()
{
    if (isRestoringState.load(std::memory_order_relaxed))
        return;

    if (isUpdatingLeadCleanProgrammatically.load(std::memory_order_relaxed))
        return;

    AsanovSound::LeadCleanCrunchSyncHub::SharedState state;
    state.presetIndex = leadCleanPresetIdxParam   ? (int)std::round(leadCleanPresetIdxParam->load(std::memory_order_relaxed)) : 0;
    state.hpfLowCut   = leadCleanEqHpfParam       ? leadCleanEqHpfParam->load(std::memory_order_relaxed)       : 0.0f;
    state.leadBody    = leadCleanEqBodyParam      ? leadCleanEqBodyParam->load(std::memory_order_relaxed)      : 0.0f;
    state.noseCut     = leadCleanEqNoseParam      ? leadCleanEqNoseParam->load(std::memory_order_relaxed)      : 0.0f;
    state.vocalSing   = leadCleanEqSingParam      ? leadCleanEqSingParam->load(std::memory_order_relaxed)      : 0.0f;
    state.airSilk     = leadCleanEqSilkParam      ? leadCleanEqSilkParam->load(std::memory_order_relaxed)      : 0.0f;
    state.compSustain = leadCleanCompSustainParam ? leadCleanCompSustainParam->load(std::memory_order_relaxed) : 50.0f;
    state.compRelease = leadCleanCompReleaseParam ? leadCleanCompReleaseParam->load(std::memory_order_relaxed) : 280.0f;
    state.delayEnable = leadCleanDelayEnableParam ? (leadCleanDelayEnableParam->load(std::memory_order_relaxed) > 0.5f) : false;
    state.delayMix    = leadCleanDelayMixParam    ? leadCleanDelayMixParam->load(std::memory_order_relaxed) : 25.0f;
    state.reverbSend  = leadCleanReverbSendParam  ? (leadCleanReverbSendParam->load(std::memory_order_relaxed) > 0.5f) : false;

    AsanovSound::LeadCleanCrunchSyncHub::getInstance().broadcastChange(state, instanceId);

    // Direct in-process notification to other GuitarFIX instances in Lead Clean mode
    auto instances = GuitarFixCommon::InstanceRegistry::getInstance().getAllInstances();
    for (auto* proc : instances)
    {
        if (proc != nullptr && proc != this && proc->getActiveMode() == (int)GuitarMode::LeadCleanCrunch)
        {
            proc->applyLeadCleanCrunchSyncedState(state);
        }
    }
}

void GuitarFixAudioProcessor::applyLeadCleanCrunchSyncedState(const AsanovSound::LeadCleanCrunchSyncHub::SharedState& state)
{
    isUpdatingLeadCleanProgrammatically.store(true, std::memory_order_relaxed);

    if (auto* p = apvts.getParameter("lead_clean_preset_idx"))
        p->setValueNotifyingHost(p->convertTo0to1((float)state.presetIndex));
    if (auto* p = apvts.getParameter("lead_clean_eq_hpf"))
        p->setValueNotifyingHost(p->convertTo0to1(state.hpfLowCut));
    if (auto* p = apvts.getParameter("lead_clean_eq_body"))
        p->setValueNotifyingHost(p->convertTo0to1(state.leadBody));
    if (auto* p = apvts.getParameter("lead_clean_eq_nose"))
        p->setValueNotifyingHost(p->convertTo0to1(state.noseCut));
    if (auto* p = apvts.getParameter("lead_clean_eq_sing"))
        p->setValueNotifyingHost(p->convertTo0to1(state.vocalSing));
    if (auto* p = apvts.getParameter("lead_clean_eq_silk"))
        p->setValueNotifyingHost(p->convertTo0to1(state.airSilk));
    if (auto* p = apvts.getParameter("lead_clean_comp_sustain"))
        p->setValueNotifyingHost(p->convertTo0to1(state.compSustain));
    if (auto* p = apvts.getParameter("lead_clean_comp_release"))
        p->setValueNotifyingHost(p->convertTo0to1(state.compRelease));
    if (auto* p = apvts.getParameter("lead_clean_delay_enable"))
        p->setValueNotifyingHost(state.delayEnable ? 1.0f : 0.0f);
    if (auto* p = apvts.getParameter("lead_clean_delay_mix"))
        p->setValueNotifyingHost(p->convertTo0to1(state.delayMix));
    if (auto* p = apvts.getParameter("lead_clean_reverb_send"))
        p->setValueNotifyingHost(state.reverbSend ? 1.0f : 0.0f);

    isUpdatingLeadCleanProgrammatically.store(false, std::memory_order_relaxed);
}

void GuitarFixAudioProcessor::syncLeadDistToOtherInstances()
{
    if (isRestoringState.load(std::memory_order_relaxed))
        return;

    AsanovSound::LeadDistSyncHub::SharedState state;
    state.presetIndex  = leadDistPresetParam       ? (int)leadDistPresetParam->load(std::memory_order_relaxed)       : 0;
    state.eqHpf        = leadDistEqHpfParam        ? leadDistEqHpfParam->load(std::memory_order_relaxed)        : 140.0f;
    state.eqBody       = leadDistEqBodyParam       ? leadDistEqBodyParam->load(std::memory_order_relaxed)       : 0.0f;
    state.eqAggression = leadDistEqAggressionParam ? leadDistEqAggressionParam->load(std::memory_order_relaxed) : 0.0f;
    state.eqBright     = leadDistEqBrightParam     ? leadDistEqBrightParam->load(std::memory_order_relaxed)     : 0.0f;
    state.compSustain  = leadDistCompSustainParam  ? leadDistCompSustainParam->load(std::memory_order_relaxed)  : 0.0f;
    state.compRelease  = leadDistCompReleaseParam  ? leadDistCompReleaseParam->load(std::memory_order_relaxed)  : 180.0f;
    state.spaceDelay   = leadDistSpaceDelayParam   ? leadDistSpaceDelayParam->load(std::memory_order_relaxed)   : 30.0f;
    state.spaceReverb  = leadDistSpaceReverbParam  ? leadDistSpaceReverbParam->load(std::memory_order_relaxed)  : 15.0f;
    state.spaceDuck    = leadDistSpaceDuckParam    ? (leadDistSpaceDuckParam->load(std::memory_order_relaxed) > 0.5f) : true;

    AsanovSound::LeadDistSyncHub::getInstance().broadcastChange(state, instanceId);

    // Direct in-process notification to other GuitarFIX instances in Lead Dist mode
    auto instances = GuitarFixCommon::InstanceRegistry::getInstance().getAllInstances();
    for (auto* proc : instances)
    {
        if (proc != nullptr && proc != this && proc->getActiveMode() == (int)GuitarMode::LeadDist)
        {
            proc->applyLeadDistSyncedState(state);
        }
    }
}

void GuitarFixAudioProcessor::applyLeadDistSyncedState(const AsanovSound::LeadDistSyncHub::SharedState& state)
{
    isUpdatingLeadDistProgrammatically.store(true, std::memory_order_relaxed);

    if (auto* p = apvts.getParameter("lead_dist_preset"))
        p->setValueNotifyingHost(p->convertTo0to1((float)state.presetIndex));
    if (auto* p = apvts.getParameter("lead_dist_eq_hpf"))
        p->setValueNotifyingHost(p->convertTo0to1(state.eqHpf));
    if (auto* p = apvts.getParameter("lead_dist_eq_body"))
        p->setValueNotifyingHost(p->convertTo0to1(state.eqBody));
    if (auto* p = apvts.getParameter("lead_dist_eq_aggression"))
        p->setValueNotifyingHost(p->convertTo0to1(state.eqAggression));
    if (auto* p = apvts.getParameter("lead_dist_eq_bright"))
        p->setValueNotifyingHost(p->convertTo0to1(state.eqBright));
    if (auto* p = apvts.getParameter("lead_dist_comp_sustain"))
        p->setValueNotifyingHost(p->convertTo0to1(state.compSustain));
    if (auto* p = apvts.getParameter("lead_dist_comp_release"))
        p->setValueNotifyingHost(p->convertTo0to1(state.compRelease));
    if (auto* p = apvts.getParameter("lead_dist_space_delay"))
        p->setValueNotifyingHost(p->convertTo0to1(state.spaceDelay));
    if (auto* p = apvts.getParameter("lead_dist_space_reverb"))
        p->setValueNotifyingHost(p->convertTo0to1(state.spaceReverb));
    if (auto* p = apvts.getParameter("lead_dist_space_duck"))
        p->setValueNotifyingHost(state.spaceDuck ? 1.0f : 0.0f);

    isUpdatingLeadDistProgrammatically.store(false, std::memory_order_relaxed);
}

void GuitarFixAudioProcessor::setActiveMode(int modeIndex, bool notifyHost)
{
    if (modeIndex < 0 || modeIndex >= (int)GuitarMode::Count)
        return;

    if (notifyHost && !isRestoringState.load(std::memory_order_relaxed) && !historyManager.isCurrentlyRestoring())
        historyManager.flushPendingChange();

    int oldMode = activeMode.load(std::memory_order_relaxed);
    if (oldMode != modeIndex)
    {
        if (oldMode == (int)GuitarMode::LeadCleanCrunch || oldMode == (int)GuitarMode::LeadDist)
            AsanovSound::InterPluginLeadBus::getInstance().unregisterLead();
        if (modeIndex == (int)GuitarMode::LeadCleanCrunch || modeIndex == (int)GuitarMode::LeadDist)
            AsanovSound::InterPluginLeadBus::getInstance().registerLeadActive();

        auto oldVcaGrp = guitarModeToVcaGroup(oldMode);
        auto newVcaGrp = guitarModeToVcaGroup(modeIndex);
        if (oldVcaGrp != newVcaGrp)
        {
            if (oldVcaGrp != AsanovSound::VcaGroupId::None)
                AsanovSound::InterPluginGlobalHub::getInstance().unregisterVcaInstance(oldVcaGrp);
            if (newVcaGrp != AsanovSound::VcaGroupId::None)
                AsanovSound::InterPluginGlobalHub::getInstance().registerVcaInstance(newVcaGrp);
        }
    }

    activeMode.store(modeIndex, std::memory_order_relaxed);

    if (notifyHost)
    {
        if (auto* param = apvts.getParameter("active_guitar_mode"))
            param->setValueNotifyingHost(param->convertTo0to1((float)modeIndex));
        historyManager.markDirty();
    }

    bool scLinked = (modeIndex == 0 && AsanovSound::InterPluginKickBus::getInstance().isKickActive());
    AsanovSound::InterPluginGlobalHub::getInstance().updateHealthStatus(
        globalHubInstanceId,
        hasMonoRoutingError.load(std::memory_order_relaxed),
        hasInputOverload.load(std::memory_order_relaxed),
        modeIndex,
        scLinked,
        isTrackCalibrated.load(std::memory_order_relaxed));
}

void GuitarFixAudioProcessor::setWizardCompleted(bool completed)
{
    if (auto* p = apvts.getParameter("wizard_completed"))
        p->setValueNotifyingHost(completed ? 1.0f : 0.0f);
}

int GuitarFixAudioProcessor::getSourceMode(GuitarMode mode) const noexcept
{
    switch (mode)
    {
        case GuitarMode::RhyDist:
            return rhyDistSourceModeParam ? (int)std::round(rhyDistSourceModeParam->load(std::memory_order_relaxed)) : 0;
        case GuitarMode::CleanCrunch:
            return cleanCrunchSourceModeParam ? (int)std::round(cleanCrunchSourceModeParam->load(std::memory_order_relaxed)) : 0;
        case GuitarMode::LeadCleanCrunch:
            return leadCleanSourceModeParam ? (int)std::round(leadCleanSourceModeParam->load(std::memory_order_relaxed)) : 0;
        case GuitarMode::LeadDist:
            return leadDistSourceModeParam ? (int)std::round(leadDistSourceModeParam->load(std::memory_order_relaxed)) : 0;
        case GuitarMode::AcGtr:
            return (acGtrAmpSimOnParam && acGtrAmpSimOnParam->load(std::memory_order_relaxed) < 0.5f) ? 2 : 0;
        default:
            return 0;
    }
}

void GuitarFixAudioProcessor::setSourceMode(GuitarMode mode, int sourceModeIndex)
{
    int sm = std::clamp(sourceModeIndex, 0, 2);
    juce::String paramId;
    switch (mode)
    {
        case GuitarMode::RhyDist:         paramId = "rhy_dist_source_mode"; break;
        case GuitarMode::CleanCrunch:     paramId = "clean_crunch_source_mode"; break;
        case GuitarMode::LeadCleanCrunch: paramId = "lead_clean_source_mode"; break;
        case GuitarMode::LeadDist:        paramId = "lead_dist_source_mode"; break;
        case GuitarMode::AcGtr:
            setAmpSimOn(mode, sm != 2);
            return;
        default: return;
    }

    if (auto* p = apvts.getParameter(paramId))
        p->setValueNotifyingHost(p->convertTo0to1((float)sm));

    // Also sync the legacy amp_sim_on parameter for bidirectional compatibility
    setAmpSimOn(mode, sm != 2);
}

bool GuitarFixAudioProcessor::isAmpSimOn(GuitarMode mode) const noexcept
{
    switch (mode)
    {
        case GuitarMode::RhyDist:
        case GuitarMode::CleanCrunch:
        case GuitarMode::LeadCleanCrunch:
        case GuitarMode::LeadDist:
            return getSourceMode(mode) != 2;
        case GuitarMode::AcGtr:
            return acGtrAmpSimOnParam ? (acGtrAmpSimOnParam->load(std::memory_order_relaxed) > 0.5f) : true;
        default:
            return true;
    }
}

void GuitarFixAudioProcessor::setAmpSimOn(GuitarMode mode, bool enabled)
{
    juce::String paramId;
    switch (mode)
    {
        case GuitarMode::RhyDist:         paramId = "rhy_dist_amp_sim_on"; break;
        case GuitarMode::AcGtr:           paramId = "ac_gtr_amp_sim_on"; break;
        case GuitarMode::CleanCrunch:     paramId = "clean_crunch_amp_sim_on"; break;
        case GuitarMode::LeadCleanCrunch: paramId = "lead_clean_amp_sim_on"; break;
        case GuitarMode::LeadDist:        paramId = "lead_dist_amp_sim_on"; break;
        default: return;
    }

    if (auto* p = apvts.getParameter(paramId))
        p->setValueNotifyingHost(enabled ? 1.0f : 0.0f);
}

juce::AudioProcessorValueTreeState::ParameterLayout GuitarFixAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    // 1. Active Guitar Mode (0..7)
    juce::StringArray modes = { "BASS", "AC GTR", "RHY DIST", "CLEAN / CRUNCH RHYTHM", "LEAD CLEAN / CRUNCH", "LEAD DIST", "AC BUS", "DIST BUS" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "active_guitar_mode", "Active Guitar Mode", modes, 0));

    // 2. Master Bypass & Output Gain
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "master_bypass", "Master Bypass", false));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "output_gain", "Output Gain",
        juce::NormalisableRange<float>(-60.0f, 12.0f, 0.1f), 0.0f));

    // 3. BASS Parameters
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "bass_bypass", "Bass Bypass", false));

    // Tab 0: SIDECHAIN
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "bass_recovery", "Bass SC Recovery",
        juce::NormalisableRange<float>(25.0f, 200.0f, 1.0f), 75.0f));

    // Tab 1: SAT
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "bass_clank", "Bass Clank",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "bass_grit", "Bass Grit",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f));

    // Tab 2: EQ (All faders 0 at bottom = no cut / no boost; top = max cut / max boost)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("bass_body", 1), "Bass Body",
        juce::NormalisableRange<float>(0.0f, 3.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("bass_debox", 1), "Bass De-Box",
        juce::NormalisableRange<float>(0.0f, 3.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "-" + juce::String(val, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("bass_growl", 1), "Bass Growl",
        juce::NormalisableRange<float>(0.0f, 3.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("bass_bite", 1), "Bass Bite",
        juce::NormalisableRange<float>(0.0f, 3.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("bass_high_cut", 1), "Bass High Cut",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                if (val < 1.0f) return juce::String("0% (12k)");
                float khz = 12.0f - (val * 0.01f) * 8.0f;
                return juce::String((int)std::round(val)) + "% (" + juce::String(khz, 1) + "k)";
            })));

    // Tab 3: COMP
    juce::StringArray bassStyles = { "NATURAL", "PUNCHY", "SOLID", "SMASH" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "bass_comp_style", "Bass Comp Style", bassStyles, 1));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "bass_density", "Bass Density",
        juce::NormalisableRange<float>(0.0f, 10.0f, 0.1f), 0.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "bass_comp_release", "Bass Comp Release",
        juce::NormalisableRange<float>(60.0f, 140.0f, 1.0f), 85.0f));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "bass_input_trim", "Bass Input Trim",
        juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f));

    // 4. RHYTHM DISTORTION Parameters
    juce::StringArray rhythmModes = { "Left (90% L)", "Right (90% R)", "Single Track (Stereo)" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "rhythm_track_mode", "Rhythm Track Mode", rhythmModes, 0));

    // Tab 1: SIDECHAIN (Snare Ducker 0% to 100%)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("rhythm_duck", 1), "Rhythm Snare Duck",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // Tab 2: EQ (4 Surgical Bands)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("rhythm_eq_clarity", 1), "Rhythm EQ Clarity",
        juce::NormalisableRange<float>(0.0f, 4.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (val < 0.05f) return juce::String("0.0 dB");
                return "-" + juce::String(val, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("rhythm_eq_tight", 1), "Rhythm EQ Tight",
        juce::NormalisableRange<float>(0.0f, 5.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (val < 0.05f) return juce::String("0.0 dB");
                return "-" + juce::String(val, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("rhythm_eq_depth", 1), "Rhythm EQ Depth",
        juce::NormalisableRange<float>(-3.0f, 3.5f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return (val > 0.0f ? "+" : "") + juce::String(val, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("rhythm_eq_bite", 1), "Rhythm EQ Bite",
        juce::NormalisableRange<float>(0.0f, 3.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (val < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("rhythm_eq_smooth", 1), "Rhythm EQ Smooth",
        juce::NormalisableRange<float>(0.0f, 5.5f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (val < 0.05f) return juce::String("0.0 dB");
                return "-" + juce::String(val, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("rhy_dist_harsh", 1), "Rhythm Dist Harsh",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val * 100.0f)) + " %";
            })));

    // Rhythm Input Trim (-18 to +18 dB, calibrated to -12 dBFS DI sweet spot)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("rhythm_input_trim", 1), "Rhythm Input Trim",
        juce::NormalisableRange<float>(-18.0f, 18.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return (val > 0.0f ? "+" : "") + juce::String(val, 1) + " dB";
            })));

    // RHYTHM START Tab: Input Mode, Preset Matrix, Drive & Width
    juce::StringArray inputModes = { "Stereo Double (L/R)", "Mono -> Auto Doubler" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("rhy_dist_input_mode", 1), "Rhythm Input Mode", inputModes, 0));

    juce::StringArray presets = { "Modern Metal", "Heavy / Thrash", "Classic Rock", "Punk / Alt Rock", "Indie / Garage", "Doom / Stoner" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("rhy_dist_preset", 1), "Rhythm Preset", presets, 0));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("rhy_dist_drive", 1), "Rhythm Drive",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("rhy_dist_width", 1), "Rhythm Stereo Width",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // 5. AC GTR (Acoustic Rhythm Guitar) Parameters
    juce::StringArray acTrackModes = { "Left Guitar (75% L)", "Right Guitar (75% R)", "Single Track (Auto-Doubler)" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("ac_gtr_track_mode", 1), "Acoustic Track Mode", acTrackModes, 2));

    juce::StringArray acPresets = {
        "Studio Recording",
        "Rock / Pop Wall",
        "Fingerstyle / 3D",
        "Vintage Wood & Air",
        "Modern Percussive",
        "Piezo + Mic Hybrid"
    };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("ac_gtr_preset_idx", 1), "Acoustic Tone Preset", acPresets, 0));

    juce::StringArray acInputModes = { "Stereo Double (L/R)", "Mono -> Neural Doubler" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("ac_gtr_input_mode", 1), "Acoustic Input Mode", acInputModes, 1));

    juce::StringArray acSourceChannels = { "Left Guitar (L In)", "Right Guitar (R In)" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("ac_gtr_source_channel", 1), "Acoustic Mono Source Channel", acSourceChannels, 0));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("ac_gtr_body_warmth", 1), "Acoustic Body Warmth (140 Hz)",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                float db = +(val * 0.01f) * 3.5f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(db, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("ac_gtr_delay_enable", 1), "Acoustic Ping-Pong Delay Enable", false));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("ac_gtr_delay_mix", 1), "Acoustic Ping-Pong Delay Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 25.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // Tab 1: SIDECHAIN (Snare Ducker 3.8 kHz Dynamic Pocket)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("ac_gtr_duck", 1), "Acoustic Snare Duck Depth",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // Tab 2: EQ (5 Studio Acoustic Bands)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("ac_gtr_hpf_tight", 1), "Acoustic Low Cut Tight",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")
            .withStringFromValueFunction([](float val, int) {
                float hz = 90.0f + (val * 0.01f) * 90.0f;
                return juce::String((int)std::round(hz)) + " Hz";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("ac_gtr_body_notch", 1), "Acoustic Body Notch",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                float db = -(val * 0.01f) * 5.0f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return juce::String(db, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("ac_gtr_debox", 1), "Acoustic De-Box",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                float db = -(val * 0.01f) * 4.0f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return juce::String(db, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("ac_gtr_strum", 1), "Acoustic Bark Strum",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                float db = +(val * 0.01f) * 3.5f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(db, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("ac_gtr_sparkle", 1), "Acoustic Sparkle Air",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                float db = +(val * 0.01f) * 4.0f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(db, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("ac_gtr_bypass", 1), "Acoustic Bypass", false));

    // 6. CLEAN / CRUNCH Parameters
    // Tab 0: STYLE
    juce::StringArray cleanModes = { "LEFT GUITAR (55% L)", "RIGHT GUITAR (55% R)", "MONO -> NEURAL DOUBLER" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("clean_mode_index", 1), "Clean Track Mode", cleanModes, 2));

    juce::StringArray cleanPresets = {
        "1. NASHVILLE TWANG",
        "2. TEXAS BLUES CRUNCH",
        "3. BRITISH CHIME",
        "4. FUNK COMPRESSED STRUM",
        "5. BOUTIQUE EDGE-BREAK",
        "6. CALI JAZZ WARMTH"
    };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("clean_preset_index", 1), "Clean Studio Preset", cleanPresets, 0));

    // Tab 1: SIDECHAIN (Snare Ducker 3.9 kHz Dynamic Pocket)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("clean_duck", 1), "Clean Snare Duck",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // Tab 2: EQ (5 Clean / Crunch Bands)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("clean_eq_tight", 1), "Clean Low Cut Tight",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")
            .withStringFromValueFunction([](float val, int) {
                float hz = 100.0f + (val * 0.01f) * 40.0f;
                return juce::String((int)std::round(hz)) + " Hz";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("clean_eq_body", 1), "Clean Body Warmth",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                float db = +(val * 0.01f) * 4.0f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(db, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("clean_eq_box", 1), "Clean Box Dip",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                float db = -(val * 0.01f) * 4.0f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return juce::String(db, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("clean_eq_bite", 1), "Clean Bite Attack",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                float db = +(val * 0.01f) * 4.0f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(db, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("clean_eq_sparkle", 1), "Clean Sparkle Air",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                float db = +(val * 0.01f) * 4.0f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(db, 1) + " dB";
            })));

    // Tab 2: COMP (Optical Tube Leveler)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("clean_comp_density", 1), "Clean Comp Density",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("clean_comp_release", 1), "Clean Comp Release",
        juce::NormalisableRange<float>(80.0f, 160.0f, 1.0f), 120.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " ms";
            })));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("clean_bypass", 1), "Clean Bypass", false));

    // 7. LEAD CLEAN / CRUNCH Parameters
    // Tab 0: START
    juce::StringArray leadCleanVocalModes = {
        "SOLO CLEAR OF VOCALS (CENTER 0%)",
        "VOCAL & SOLO DUET (DOUBLE SOLO 45% L/R)"
    };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("lead_clean_vocal_mode", 1), "Lead Clean Vocal Mode", leadCleanVocalModes, 1));

    juce::StringArray leadCleanPresets = {
        "1. NASHVILLE TWANG LEAD",
        "2. TEXAS BLUES SWELL",
        "3. BRITISH TOP-LEAD",
        "4. COMPRESSED FUNK LEAD",
        "5. BOUTIQUE DUMBLE EDGE",
        "6. SWEET JAZZ-MELLOW"
    };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("lead_clean_preset_idx", 1), "Lead Clean Studio Preset", leadCleanPresets, 0));

    // Tab 1: EQ (5 Surgical Bands)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_clean_eq_hpf", 1), "Lead Clean Low Cut Tight",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")
            .withStringFromValueFunction([](float val, int) {
                float hz = 120.0f + (val * 0.01f) * 50.0f;
                return juce::String((int)std::round(hz)) + " Hz";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_clean_eq_body", 1), "Lead Clean Body Warmth",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                float db = +(val * 0.01f) * 4.5f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(db, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_clean_eq_nose", 1), "Lead Clean Nose Cut",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                float db = -(val * 0.01f) * 4.0f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return juce::String(db, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_clean_eq_sing", 1), "Lead Clean Vocal Sing",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                float db = +(val * 0.01f) * 4.0f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(db, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_clean_eq_silk", 1), "Lead Clean Air Silk",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                float db = +(val * 0.01f) * 3.5f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(db, 1) + " dB";
            })));

    // Tab 2: COMP (Opto Tube Sustain Leveler)
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_clean_comp_sustain", 1), "Lead Clean Sustain Pump",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_clean_comp_release", 1), "Lead Clean Comp Release",
        juce::NormalisableRange<float>(140.0f, 450.0f, 1.0f), 280.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " ms";
            })));

    // Tab 0 Space Macro: Ping-Pong Delay & MasterFIX Reverb Send
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("lead_clean_delay_enable", 1), "Lead Clean Delay Enable", false));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_clean_delay_mix", 1), "Lead Clean Delay Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 25.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("lead_clean_reverb_send", 1), "Lead Clean MasterFIX Reverb Send", true));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("lead_clean_space_duck", 1), "Lead Clean Auto-Duck FX", true));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("lead_clean_bypass", 1), "Lead Clean Bypass", false));

    // =========================================================================
    // Slot 5: LEAD DISTORTION (ASANOV-SOUND.RU High-Gain Suite)
    // =========================================================================
    // Tab 0: START
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("lead_dist_vocal_mode", 1), "Lead Dist Vocal Mode",
        juce::StringArray { "SOLO CLEAR OF VOCALS (CENTER 0%)", "VOCAL & SOLO DUET (DOUBLE SOLO 45% L/R)" }, 1));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("lead_dist_preset", 1), "Lead Dist Genre Rig",
        juce::StringArray {
            "1. MODERN LEAD (5150 III / V30)",
            "2. LIQUID HIGH-GAIN (Mesa Mark V)",
            "3. VINTAGE PLEXI (Marshall 1959)",
            "4. HOT-ROD 80s (JCM800 + TS9)",
            "5. BOUTIQUE DRIVE (Dumble ODS / Klon)",
            "6. FUZZ SUSTAINER (Muff / Silvertone)"
        }, 0));

    // Tab 1: EQ
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_dist_eq_hpf", 1), "Lead Dist Low Cut HPF",
        juce::NormalisableRange<float>(120.0f, 200.0f, 1.0f), 140.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " Hz";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_dist_eq_body", 1), "Lead Dist Body Warmth",
        juce::NormalisableRange<float>(0.0f, 4.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_dist_eq_aggression", 1), "Lead Dist Aggression Bite",
        juce::NormalisableRange<float>(0.0f, 4.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_dist_eq_bright", 1), "Lead Dist Bright Cut",
        juce::NormalisableRange<float>(0.0f, 4.5f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })));

    // Tab 2: COMP
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_dist_comp_sustain", 1), "Lead Dist Comp Sustain",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_dist_comp_release", 1), "Lead Dist Comp Release",
        juce::NormalisableRange<float>(60.0f, 350.0f, 1.0f), 180.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " ms";
            })));

    // Space & Delay Macro Controls
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("lead_dist_delay_enable", 1), "Lead Dist Delay Enable", true));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("lead_dist_reverb_enable", 1), "Lead Dist Reverb Enable", true));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_dist_space_delay", 1), "Lead Dist Space Delay",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 30.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("lead_dist_space_reverb", 1), "Lead Dist Space Reverb",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 15.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("lead_dist_space_duck", 1), "Lead Dist Auto-Duck FX", true));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("lead_dist_bypass", 1), "Lead Dist Bypass", false));

    // =========================================================================
    // Setup Wizard & Amp/Mic Emulation Bypass Controls
    // =========================================================================
    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("wizard_completed", 1), "Setup Wizard Completed", false));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("rhy_dist_amp_sim_on", 1), "Rhythm Dist Amp & Mic Sim", true));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("ac_gtr_amp_sim_on", 1), "Acoustic Amp & Mic Sim", true));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("clean_crunch_amp_sim_on", 1), "Clean / Crunch Amp & Mic Sim", true));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("lead_clean_amp_sim_on", 1), "Lead Clean Amp & Mic Sim", true));

    layout.add(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("lead_dist_amp_sim_on", 1), "Lead Dist Amp & Mic Sim", true));

    // 3-Mode Signal Source Choice Parameters (0: RAW DI + PEDALS, 1: PEDAL IN LINE, 2: MIC'D AMP / PROCESSOR)
    juce::StringArray srcModes = { "RAW DI + PEDALS", "PEDAL IN LINE", "MIC'D AMP / PROCESSOR" };
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("rhy_dist_source_mode", 1), "Rhythm Dist Source Mode", srcModes, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("clean_crunch_source_mode", 1), "Clean Crunch Source Mode", srcModes, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("lead_clean_source_mode", 1), "Lead Clean Source Mode", srcModes, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("lead_dist_source_mode", 1), "Lead Dist Source Mode", srcModes, 0));

    return layout;
}

void GuitarFixAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    currentSamplesPerBlock = samplesPerBlock;

    bassInputTrimSmoothed.reset(sampleRate, 0.05); // 50 ms smoothing for input trim
    bassInputTrimSmoothed.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(bassInputTrimDb.load(std::memory_order_relaxed)));

    rhythmInputTrimSmoothed.reset(sampleRate, 0.05); // 50 ms smoothing for rhythm input trim
    rhythmInputTrimSmoothed.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(rhythmInputTrimDb.load(std::memory_order_relaxed)));

    vcaGainSmoothed.reset(sampleRate, 0.020);
    vcaGainSmoothed.setCurrentAndTargetValue(1.0f);
    auto initVcaGrp = guitarModeToVcaGroup(activeMode.load(std::memory_order_relaxed));
    if (initVcaGrp != AsanovSound::VcaGroupId::None)
        AsanovSound::InterPluginGlobalHub::getInstance().registerVcaInstance(initVcaGrp);

    ducker.prepare(sampleRate, samplesPerBlock);
    sat.prepare(sampleRate, samplesPerBlock);
    satDryBuffer.setSize(2, samplesPerBlock);
    eq.prepare(sampleRate, samplesPerBlock);
    comp.prepare(sampleRate, samplesPerBlock);
    int initBassStyle = bassCompStyleParam ? (int)std::round(bassCompStyleParam->load(std::memory_order_relaxed)) : 1;
    comp.setStyle(initBassStyle, true);
    finishingChain.prepare(sampleRate, samplesPerBlock);
    rhythmRigMatrix.prepare(sampleRate, samplesPerBlock);
    rhythmPanDSP.prepare(sampleRate, samplesPerBlock);
    rhythmLevelBalancer.prepare(sampleRate, samplesPerBlock);
    rhythmSnareDucker.prepare(sampleRate, samplesPerBlock);
    rhythmEqualizer.prepare(sampleRate, samplesPerBlock);
    rhythmDynamicTight.prepare(sampleRate, samplesPerBlock);
    rhythmVocalDucker.prepare(sampleRate, samplesPerBlock);
    rhythmBusGlueComp.prepare(sampleRate, samplesPerBlock);
    rhythmConsoleSaturation.prepare(sampleRate, samplesPerBlock);

    acousticRigMatrix.prepare(sampleRate, samplesPerBlock);
    acousticPingPongDelay.prepare(sampleRate, samplesPerBlock);
    acousticEqualizer.prepare(sampleRate, samplesPerBlock);
    acousticSnareDucker.prepare(sampleRate, samplesPerBlock);
    acousticVocalDucker.configure(2400.0f, 1.2f, 1.8f, 15.0f, 90.0f);
    acousticVocalDucker.prepare(sampleRate, samplesPerBlock);
    acousticBusCompressor.prepare(sampleRate, samplesPerBlock);
    acousticSubHpf.prepare(sampleRate, samplesPerBlock);

    cleanRigMatrix.prepare(sampleRate, samplesPerBlock);
    cleanEqualizer.prepare(sampleRate, samplesPerBlock);
    cleanCompressor.prepare(sampleRate, samplesPerBlock);
    cleanFinishingChain.prepare(sampleRate, samplesPerBlock);
    cleanSnareDucker.prepare(sampleRate, samplesPerBlock);
    cleanVocalDucker.configure(2400.0f, 1.2f, 1.8f, 15.0f, 90.0f);
    cleanVocalDucker.prepare(sampleRate, samplesPerBlock);

    leadCleanRigMatrix.prepare(sampleRate, samplesPerBlock);
    leadCleanEqualizer.prepare(sampleRate, samplesPerBlock);
    leadCleanCompressor.prepare(sampleRate, samplesPerBlock);
    leadCleanDelay.prepare(sampleRate, samplesPerBlock);
    leadCleanReverbSend.prepare(sampleRate, samplesPerBlock);
    leadCleanFinishingChain.prepare(sampleRate, samplesPerBlock);

    leadDistRigMatrix.prepare(sampleRate, samplesPerBlock);
    leadDistEqualizer.prepare(sampleRate, samplesPerBlock);
    leadDistCompressor.prepare(sampleRate, samplesPerBlock);
    leadDistSpace.prepare(sampleRate, samplesPerBlock);
    rhythmLeadDucker.prepare(sampleRate, samplesPerBlock);
    cleanLeadDucker.prepare(sampleRate, samplesPerBlock);

    rhythmStompbox.prepare(sampleRate, samplesPerBlock);
    cleanCrunchStompbox.prepare(sampleRate, samplesPerBlock);
    leadCleanStompbox.prepare(sampleRate, samplesPerBlock);
    leadDistStompbox.prepare(sampleRate, samplesPerBlock);

    std::fill(historyL.begin(), historyL.end(), 0.0f);
    std::fill(historyR.begin(), historyR.end(), 0.0f);
    historyWritePos.store(0, std::memory_order_relaxed);

    isPrepared = true;
}

void GuitarFixAudioProcessor::triggerBassInputCalibration()
{
    AsanovSound::InterPluginLearnHub::getInstance().startLearnTrigger();
}

void GuitarFixAudioProcessor::setBassInputTrimDb(float deltaDb)
{
    bassInputTrimDb.store(deltaDb, std::memory_order_relaxed);
    bassInputTrimSmoothed.setTargetValue(juce::Decibels::decibelsToGain(deltaDb));
    if (auto* param = apvts.getParameter("bass_input_trim"))
    {
        param->setValue(param->convertTo0to1(deltaDb));
    }
    pendingBassTrimNotify.store(deltaDb, std::memory_order_relaxed);
    hasPendingBassTrimNotify.store(true, std::memory_order_release);
    triggerAsyncUpdate();
}

void GuitarFixAudioProcessor::triggerRhythmInputCalibration()
{
    AsanovSound::InterPluginLearnHub::getInstance().startLearnTrigger();
}

void GuitarFixAudioProcessor::setRhythmInputTrimDb(float deltaDb)
{
    rhythmInputTrimDb.store(deltaDb, std::memory_order_relaxed);
    rhythmInputTrimSmoothed.setTargetValue(juce::Decibels::decibelsToGain(deltaDb));
    if (auto* param = apvts.getParameter("rhythm_input_trim"))
    {
        param->setValue(param->convertTo0to1(deltaDb));
    }
    pendingRhythmTrimNotify.store(deltaDb, std::memory_order_relaxed);
    hasPendingRhythmTrimNotify.store(true, std::memory_order_release);
    triggerAsyncUpdate();
}

void GuitarFixAudioProcessor::handleAsyncUpdate()
{
    if (hasPendingBassTrimNotify.exchange(false, std::memory_order_acq_rel))
    {
        float val = pendingBassTrimNotify.load(std::memory_order_relaxed);
        if (auto* param = apvts.getParameter("bass_input_trim"))
            param->setValueNotifyingHost(param->convertTo0to1(val));
    }
    if (hasPendingRhythmTrimNotify.exchange(false, std::memory_order_acq_rel))
    {
        float val = pendingRhythmTrimNotify.load(std::memory_order_relaxed);
        if (auto* param = apvts.getParameter("rhythm_input_trim"))
            param->setValueNotifyingHost(param->convertTo0to1(val));
    }
}

void GuitarFixAudioProcessor::releaseResources()
{
    ducker.reset();
    sat.reset();
    eq.reset();
    comp.reset();
    finishingChain.reset();
    rhythmRigMatrix.reset();
    rhythmPanDSP.reset();
    rhythmLevelBalancer.reset();
    rhythmSnareDucker.reset();
    rhythmEqualizer.reset();
    rhythmDynamicTight.reset();
    rhythmVocalDucker.reset();
    rhythmBusGlueComp.reset();
    rhythmConsoleSaturation.reset();
    acousticRigMatrix.reset();
    acousticPingPongDelay.reset();
    acousticEqualizer.reset();
    acousticSnareDucker.reset();
    acousticVocalDucker.reset();
    acousticBusCompressor.reset();
    acousticSubHpf.reset();
    cleanRigMatrix.reset();
    cleanEqualizer.reset();
    cleanCompressor.reset();
    cleanFinishingChain.reset();
    cleanSnareDucker.reset();
    cleanVocalDucker.reset();
    leadCleanRigMatrix.reset();
    leadCleanEqualizer.reset();
    leadCleanCompressor.reset();
    leadCleanDelay.reset();
    leadCleanReverbSend.reset();
    leadCleanFinishingChain.reset();
    leadDistRigMatrix.reset();
    leadDistEqualizer.reset();
    leadDistCompressor.reset();
    leadDistSpace.reset();
    rhythmLeadDucker.reset();
    cleanLeadDucker.reset();

    rhythmStompbox.reset();
    cleanCrunchStompbox.reset();
    leadCleanStompbox.reset();
    leadDistStompbox.reset();
}

bool GuitarFixAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainInputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void GuitarFixAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    if (auto* mem = AsanovSound::InterPluginOfflineScanner::getInstance().getSharedMemory())
    {
        if (mem->state == static_cast<int>(AsanovSound::OfflineScannerState::Scanning))
            AsanovSound::InterPluginOfflineScanner::getInstance().checkAndPerformScanIfNeeded();
    }

    const int totalNumInputChannels  = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || totalNumInputChannels <= 0 || numChannels <= 0)
        return;

    // Check mono output routing error & input overload
    const int currentModeInt = getActiveMode();
    const bool requiresStereo = (currentModeInt >= 1);
    hasMonoRoutingError.store(requiresStereo && (totalNumOutputChannels < 2), std::memory_order_relaxed);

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
        bool isScLinked = (currentModeInt == 0 && AsanovSound::InterPluginKickBus::getInstance().isKickActive());
        AsanovSound::InterPluginGlobalHub::getInstance().updateHealthStatus(
            globalHubInstanceId,
            hasMonoRoutingError.load(std::memory_order_relaxed),
            hasInputOverload.load(std::memory_order_relaxed),
            currentModeInt,
            isScLinked,
            isTrackCalibrated.load(std::memory_order_relaxed));
    }

    // Protection against host NaN / Inf
    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* chData = buffer.getWritePointer(ch);
        for (int i = 0; i < numSamples; ++i)
        {
            if (std::isnan(chData[i]) || std::isinf(chData[i]))
                chData[i] = 0.0f;
        }
    }

    // Mono-in handling: if host input is mono and output is stereo, duplicate channel 0 to channel 1
    if (totalNumInputChannels == 1 && totalNumOutputChannels >= 2)
    {
        buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
    }
    else
    {
        for (int i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
            buffer.clear(i, 0, numSamples);
    }

    // Master Bypass Check
    const bool masterBypass = masterBypassParam != nullptr && masterBypassParam->load(std::memory_order_relaxed) > 0.5f;
    if (masterBypass)
    {
        float pL = buffer.getMagnitude(0, 0, numSamples);
        float pR = (totalNumInputChannels > 1) ? buffer.getMagnitude(1, 0, numSamples) : pL;
        outputPeakL.store(pL, std::memory_order_relaxed);
        outputPeakR.store(pR, std::memory_order_relaxed);
        return;
    }

    // Record incoming audio into rolling history ring buffer for zero-playback offline analysis
    {
        int writePos = historyWritePos.load(std::memory_order_relaxed);
        const float* inL = buffer.getReadPointer(0);
        const float* inR = (totalNumInputChannels > 1) ? buffer.getReadPointer(1) : inL;
        for (int i = 0; i < numSamples; ++i)
        {
            int idx = (writePos + i) % HistoryLength;
            historyL[(size_t)idx] = inL[i];
            historyR[(size_t)idx] = inR[i];
        }
        historyWritePos.store((writePos + numSamples) % HistoryLength, std::memory_order_relaxed);
    }

    const int mode = activeMode.load(std::memory_order_relaxed);

    // Query DAW transport play state for process-wide LearnHub calibration
    bool isPlaying = false;
    if (auto* hostPlayHead = getPlayHead())
    {
        if (auto posOpt = hostPlayHead->getPosition())
            isPlaying = posOpt->getIsPlaying();
    }

    auto& learnHub = AsanovSound::InterPluginLearnHub::getInstance();
    learnHub.reportPlayback(isPlaying);

    const auto learnState = learnHub.getState();
    const uint32_t currentEpoch = learnHub.getSessionEpoch();

    // Bass Input Auto-Calibration state machine
    if (mode == (int)GuitarMode::Bass)
    {
        if (learnState == AsanovSound::LearnState::Listening)
        {
            if (activeSessionEpoch != currentEpoch)
            {
                activeSessionEpoch = currentEpoch;
                isAnalyzingSession = true;
                analyzedSamples = 0;
                sessionMaxPeak = 0.0f;
            }

            if (isAnalyzingSession && isPlaying)
            {
                const float* chL = buffer.getReadPointer(0);
                const float* chR = (totalNumInputChannels > 1) ? buffer.getReadPointer(1) : chL;
                for (int i = 0; i < numSamples; ++i)
                {
                    float peak = std::max(std::abs(chL[i]), std::abs(chR[i]));
                    sessionMaxPeak = std::max(sessionMaxPeak, peak);
                }
                analyzedSamples += numSamples;
            }
        }
        else if (learnState == AsanovSound::LearnState::Calibrated || learnState == AsanovSound::LearnState::Idle)
        {
            if (isAnalyzingSession)
            {
                isAnalyzingSession = false;
                if (sessionMaxPeak > 0.0001f)
                {
                    float detectedPeakDb = juce::Decibels::gainToDecibels(sessionMaxPeak);
                    if (detectedPeakDb > -60.0f)
                    {
                        // Target nominal peak for bass guitar into DI/B7K/Comp sweet spot: -12.0 dBFS
                        float targetDb = -12.0f;
                        float deltaDb = std::clamp(targetDb - detectedPeakDb, -18.0f, +18.0f);
                        setBassInputTrimDb(deltaDb);
                    }
                }
            }
        }
    }
    else if (mode == (int)GuitarMode::RhyDist)
    {
        if (learnState == AsanovSound::LearnState::Listening)
        {
            if (activeRhythmSessionEpoch != currentEpoch)
            {
                activeRhythmSessionEpoch = currentEpoch;
                isAnalyzingRhythmSession = true;
                rhythmAnalyzedSamples = 0;
                rhythmSessionMaxPeak = 0.0f;
            }

            if (isAnalyzingRhythmSession && isPlaying)
            {
                const float* chL = buffer.getReadPointer(0);
                const float* chR = (totalNumInputChannels > 1) ? buffer.getReadPointer(1) : chL;
                for (int i = 0; i < numSamples; ++i)
                {
                    float peak = std::max(std::abs(chL[i]), std::abs(chR[i]));
                    rhythmSessionMaxPeak = std::max(rhythmSessionMaxPeak, peak);
                }
                rhythmAnalyzedSamples += numSamples;
            }
        }
        else if (learnState == AsanovSound::LearnState::Calibrated || learnState == AsanovSound::LearnState::Idle)
        {
            if (isAnalyzingRhythmSession)
            {
                isAnalyzingRhythmSession = false;
                if (rhythmSessionMaxPeak > 0.0001f)
                {
                    float detectedPeakDb = juce::Decibels::gainToDecibels(rhythmSessionMaxPeak);
                    if (detectedPeakDb > -60.0f)
                    {
                        // Target nominal peak for rhythm guitar into 5150 / TS808 sweet spot: -12.0 dBFS
                        float targetDb = -12.0f;
                        float deltaDb = std::clamp(targetDb - detectedPeakDb, -18.0f, +18.0f);
                        setRhythmInputTrimDb(deltaDb);
                    }
                }
            }
        }
    }

    // 0% CPU Overhead: Process only the selected instrument mode
    switch (mode)
    {
        case (int)GuitarMode::Bass:
        {
            const bool bassBypass = bassBypassParam != nullptr && bassBypassParam->load(std::memory_order_relaxed) > 0.5f;
            if (!bassBypass)
            {
                // Apply calibrated bass input trim (Zero Heap Allocation)
                float currentTrim = bassInputTrimDb.load(std::memory_order_relaxed);
                bassInputTrimSmoothed.setTargetValue(juce::Decibels::decibelsToGain(currentTrim));
                bassInputTrimSmoothed.applyGain(buffer, numSamples);

                // Capture first sample for waveform telemetry
                const float firstSample = buffer.getSample(0, 0);
                latestWaveSample.store(firstSample, std::memory_order_relaxed);
                latestFftSample.store(firstSample, std::memory_order_relaxed);

                // 1. Tab 0: SIDECHAIN (65 Hz Dynamic Resonance Ducker via InterPluginKickBus)
                auto& kickBus = AsanovSound::InterPluginKickBus::getInstance();
                const bool kickConnected = kickBus.isKickActive();
                kickConnectedFlag.store(kickConnected, std::memory_order_relaxed);

                bool kickHit = false;
                float kickPeak = 0.0f;
                if (kickConnected)
                {
                    AsanovSound::KickTriggerEvent kickEvt;
                    kickBus.pullKickAudioBlock(nullptr, numSamples, kickEvt);
                    kickHit = kickEvt.isHit;
                    kickPeak = kickEvt.peakAmplitude;
                }

                float recMs = bassRecoveryParam ? bassRecoveryParam->load(std::memory_order_relaxed) : 75.0f;
                ducker.setRecoveryTimeMs(recMs);
                ducker.process(buffer.getWritePointer(0), numSamples, kickConnected, kickHit, kickPeak);
                if (buffer.getNumChannels() > 1)
                    buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);

                // 2. Tab 1: SAT (Parallel Drive + Clank + 50% Stereo Width + Sub Mono Lock)
                float clank = bassClankParam ? bassClankParam->load(std::memory_order_relaxed) : 0.0f;
                float grit  = bassGritParam  ? bassGritParam->load(std::memory_order_relaxed)  : 0.0f;

                // Capture dry buffer for dual visualizer before saturation
                for (int ch = 0; ch < std::min(numChannels, satDryBuffer.getNumChannels()); ++ch)
                    satDryBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

                sat.setParameters(clank, grit);
                sat.process(buffer);

                satVisualizerBuffer.push(satDryBuffer.getReadPointer(0),
                                         numChannels > 1 ? satDryBuffer.getReadPointer(1) : nullptr,
                                         buffer.getReadPointer(0),
                                         numChannels > 1 ? buffer.getReadPointer(1) : nullptr,
                                         numSamples);

                // Telemetry from saturation engine
                satClankRms.store(sat.getClankRms(), std::memory_order_relaxed);
                satGritRms.store(sat.getGritRms(),   std::memory_order_relaxed);
                satSubRms.store(sat.getSubRms(),     std::memory_order_relaxed);

                // 3. Tab 2: EQ (Hidden 20 Hz Sub HPF + 5 Surgical Bands)
                float body    = bassBodyParam    ? bassBodyParam->load(std::memory_order_relaxed)    : 0.0f;
                float debox   = bassDeboxParam   ? -bassDeboxParam->load(std::memory_order_relaxed)  : 0.0f;
                float growl   = bassGrowlParam   ? bassGrowlParam->load(std::memory_order_relaxed)   : 0.0f;
                float bite    = bassBiteParam    ? bassBiteParam->load(std::memory_order_relaxed)    : 0.0f;
                float hcVal   = bassHighCutParam ? bassHighCutParam->load(std::memory_order_relaxed) : 0.0f;
                float highCut = 12000.0f - (hcVal * 0.01f) * 8000.0f;
                eq.process(buffer, body, debox, growl, bite, highCut);

                // 4. Tab 3: COMP (Zero-Guesswork Studio Bass Compressor: Natural / Punchy / Solid / Smash)
                int bStyle = bassCompStyleParam ? (int)std::round(bassCompStyleParam->load(std::memory_order_relaxed)) : 1;
                comp.setStyle(bStyle);
                comp.process(buffer);

                // 5. Hidden Finishing Chain (Sub HPF 22Hz, Mud Bell 450Hz, LPF 7.2kHz, Mono-Maker 110Hz, Soft-Clipper -1.0 dBFS)
                finishingChain.process(buffer);
            }
            break;
        }

        case (int)GuitarMode::RhyDist:
        {
            // Apply calibrated rhythm input trim (Zero Heap Allocation)
            float currentTrim = rhythmInputTrimDb.load(std::memory_order_relaxed);
            rhythmInputTrimSmoothed.setTargetValue(juce::Decibels::decibelsToGain(currentTrim));
            rhythmInputTrimSmoothed.applyGain(buffer, numSamples);

            // Capture telemetry sample for waveform
            latestWaveSample.store(buffer.getSample(0, 0), std::memory_order_relaxed);
            latestFftSample.store(buffer.getSample(0, 0), std::memory_order_relaxed);

            // 1. Tab 0: START (Studio Panning / Tone Rig Matrix + Auto-Doubler + Band Limit)
            int trackMode = rhythmTrackModeParam ? (int)rhythmTrackModeParam->load(std::memory_order_relaxed) : 0;
            int presetIdx = rhyDistPresetParam ? (int)rhyDistPresetParam->load(std::memory_order_relaxed) : 0;
            float drivePct = rhyDistDriveParam ? rhyDistDriveParam->load(std::memory_order_relaxed) : 50.0f;
            float widthPct = rhyDistWidthParam ? rhyDistWidthParam->load(std::memory_order_relaxed) : 100.0f;

            int sourceMode = getSourceMode(GuitarMode::RhyDist);
            rhythmStompbox.setSourceMode(sourceMode);
            rhythmStompbox.setGenrePreset(presetIdx);
            rhythmStompbox.process(buffer, numSamples);

            bool rhyAmpOn = (sourceMode != 2);
            rhythmRigMatrix.setAmpSimEnabled(rhyAmpOn);
            rhythmRigMatrix.setParameters(trackMode, presetIdx, drivePct, widthPct);
            rhythmRigMatrix.process(buffer, numSamples);

            // 2. Tab 2: 5-Band Surgical EQ (Tight, Clarity, Depth, Bite, Harsh)
            float clarity  = rhythmEqClarityParam ? rhythmEqClarityParam->load(std::memory_order_relaxed) : 0.0f;
            float tight    = rhythmEqTightParam   ? rhythmEqTightParam->load(std::memory_order_relaxed) : 0.0f;
            float depth    = rhythmEqDepthParam   ? rhythmEqDepthParam->load(std::memory_order_relaxed) : 0.0f;
            float bite     = rhythmEqBiteParam    ? rhythmEqBiteParam->load(std::memory_order_relaxed) : 0.0f;
            float harshAmt = rhyDistHarshParam    ? rhyDistHarshParam->load(std::memory_order_relaxed) : 0.0f;
            rhythmEqualizer.setParameters(clarity, tight, depth, bite, harshAmt);
            rhythmEqualizer.process(buffer, numSamples);

            // 3. Tab 1: Sidechain Snare Ducker (3.9 kHz dynamic pocket)
            float duckDepth = rhythmDuckParam ? rhythmDuckParam->load(std::memory_order_relaxed) : 50.0f;
            rhythmSnareDucker.setDuckDepthPercent(duckDepth);
            rhythmSnareDucker.process(buffer, numSamples);

            // 4. Hidden Dynamic TIGHT (Cascade 1: 105 Hz Dynamic Bell Q=1.8, Attack 8ms, Release 45ms, GR max 3.5 dB)
            rhythmDynamicTight.process(buffer, numSamples);

            // 5. Hidden Vocal Sidechain Ducker (Cascade 2: InterPluginVocalBus 2.2 kHz, Q=1.0, GR max 2.0 dB)
            rhythmVocalDucker.process(buffer, numSamples);

            // 5b. Lead Solo Inter-Plugin Priority Ducker (Mid-channel Formant Bell 2.2 kHz up to -2.2 dB + Mid micro-duck -1.0 dB with Safe Cap)
            const float vocalDuckDb = -rhythmVocalDucker.getCurrentGainReductionDb();
            const float snareDuckDb = -rhythmSnareDucker.getCurrentGainReductionDb();
            rhythmLeadDucker.process(buffer, numSamples, vocalDuckDb, snareDuckDb);

            // 6. Hidden Bus Glue Compressor (Cascade 3: VCA/SSL 2.5:1, Atk 30ms, Rel 80ms, SC HPF 90 Hz, Auto-Makeup)
            rhythmBusGlueComp.process(buffer, numSamples);

            // 7. Hidden Console Saturation & Peak Soft-Clipper (Cascade 4: Neve/API transformer warmth + -1.5 dBFS soft-clipper)
            rhythmConsoleSaturation.process(buffer, numSamples);

            break;
        }

        case (int)GuitarMode::AcGtr:
        {
            const bool acBypass = acGtrBypassParam != nullptr && acGtrBypassParam->load(std::memory_order_relaxed) > 0.5f;
            if (!acBypass)
            {
                // Capture incoming telemetry sample
                latestWaveSample.store(buffer.getSample(0, 0), std::memory_order_relaxed);
                latestFftSample.store(buffer.getSample(0, 0), std::memory_order_relaxed);

                // 1. Tab 0: START (Acoustic Track Mode & Studio Acoustic Rig: 75% L / 75% R Panning)
                int trackMode = acGtrTrackModeParam  ? (int)acGtrTrackModeParam->load(std::memory_order_relaxed)  : 2;
                int presetIdx = acGtrPresetParam     ? (int)acGtrPresetParam->load(std::memory_order_relaxed)     : 0;

                bool acAmpOn = acGtrAmpSimOnParam ? (acGtrAmpSimOnParam->load(std::memory_order_relaxed) > 0.5f) : true;
                acousticRigMatrix.setAmpSimEnabled(acAmpOn);
                acousticRigMatrix.setParameters(trackMode, presetIdx, 0.0f);
                acousticRigMatrix.process(buffer, numSamples);

                // Ping-Pong Delay (1/8 L / 1/4 R Space Macro)
                double hostBpm = 120.0;
                if (auto* ph = getPlayHead())
                {
                    if (auto posOpt = ph->getPosition())
                        if (auto bpmOpt = posOpt->getBpm())
                            hostBpm = *bpmOpt;
                }
                acousticPingPongDelay.setBpm(hostBpm);
                const bool delayEnabled = acGtrDelayEnableParam != nullptr && acGtrDelayEnableParam->load(std::memory_order_relaxed) > 0.5f;
                const float delayMix = acGtrDelayMixParam != nullptr ? acGtrDelayMixParam->load(std::memory_order_relaxed) : 25.0f;
                acousticPingPongDelay.setParameters(delayEnabled, delayMix);
                acousticPingPongDelay.process(buffer, numSamples);

                // 2. Tab 1: SIDECHAIN (Snare Ducker 3.8 kHz Dynamic Pocket)
                float duckDepth = acGtrDuckParam ? acGtrDuckParam->load(std::memory_order_relaxed) : 50.0f;
                acousticSnareDucker.setDuckDepthPercent(duckDepth);
                acousticSnareDucker.process(buffer, numSamples);

                // 3. Tab 2: EQ (5 Studio Acoustic Bands: Body Warmth 140 Hz, Body Notch 190 Hz, De-Box 420 Hz, Strum 3.5 kHz, Sparkle 10.5 kHz)
                float warmth     = acGtrBodyWarmthParam ? acGtrBodyWarmthParam->load(std::memory_order_relaxed) : 0.0f;
                float bodyNotch  = acGtrBodyNotchParam  ? acGtrBodyNotchParam->load(std::memory_order_relaxed)  : 0.0f;
                float debox      = acGtrDeboxParam      ? acGtrDeboxParam->load(std::memory_order_relaxed)      : 0.0f;
                float strum      = acGtrStrumParam      ? acGtrStrumParam->load(std::memory_order_relaxed)      : 0.0f;
                float sparkle    = acGtrSparkleParam    ? acGtrSparkleParam->load(std::memory_order_relaxed)    : 0.0f;

                acousticEqualizer.setParameters(warmth, bodyNotch, debox, strum, sparkle);
                acousticEqualizer.process(buffer, numSamples);

                // 3b. Dynamic Vocal Sidechain Pocket (2.4 kHz, Q=1.2, max -1.8 dB before bus compressor)
                acousticVocalDucker.process(buffer, numSamples);

                // 4. Hidden Studio Acoustic Bus Compressor (Zero-UI: 3:1 Opto/VCA leveler)
                acousticBusCompressor.process(buffer, numSamples);

                // 5. Finishing Chain (Zero-UI, Under the Hood):
                // Stage 1: HPF 30 Hz (18 dB/oct Butterworth) — DC-offset & pick slap subsonic rumble elimination
                // Stage 2: Side-HPF 120 Hz (12 dB/oct Butterworth) — Mid/Side Acoustic Mono-Maker centering low-end in Mid
                acousticSubHpf.process(buffer, numSamples);

                // 6. Inter-Plugin Invisible Summing Hub (broadcast to AC BUS)
                int64_t timePos = -1;
                if (auto* ph = getPlayHead())
                {
                    if (auto posOpt = ph->getPosition())
                        if (auto timeInSamples = posOpt->getTimeInSamples())
                            timePos = *timeInSamples;
                }
                const float* pL = buffer.getReadPointer(0);
                const float* pR = (buffer.getNumChannels() > 1) ? buffer.getReadPointer(1) : pL;
                AsanovSound::InterPluginAcousticSummingBus::getInstance().pushAcousticBus(pL, pR, numSamples, 1.0f, timePos);
            }
            break;
        }

        case (int)GuitarMode::CleanCrunch:
        {
            const bool cleanBypass = cleanBypassParam != nullptr && cleanBypassParam->load(std::memory_order_relaxed) > 0.5f;
            if (!cleanBypass)
            {
                // Capture incoming telemetry sample for waveform/visualizer
                latestWaveSample.store(buffer.getSample(0, 0), std::memory_order_relaxed);
                latestFftSample.store(buffer.getSample(0, 0), std::memory_order_relaxed);

                // 1. Tab 0: STYLE (Studio Panning Corridor 55° / Rig Matrix + Neural Doubler)
                int trackMode = cleanModeIndexParam ? (int)cleanModeIndexParam->load(std::memory_order_relaxed) : 2;
                int presetIdx = cleanPresetIndexParam ? (int)cleanPresetIndexParam->load(std::memory_order_relaxed) : 0;

                int sourceMode = getSourceMode(GuitarMode::CleanCrunch);
                cleanCrunchStompbox.setSourceMode(sourceMode);
                cleanCrunchStompbox.setGenrePreset(presetIdx);
                cleanCrunchStompbox.process(buffer, numSamples);

                bool cleanAmpOn = (sourceMode != 2);
                cleanRigMatrix.setAmpSimEnabled(cleanAmpOn);
                cleanRigMatrix.setParameters(trackMode, presetIdx);
                cleanRigMatrix.process(buffer, numSamples);

                // Sidechain Snare Ducker (3.9 kHz dynamic pocket)
                float duckDepth = cleanDuckParam ? cleanDuckParam->load(std::memory_order_relaxed) : 50.0f;
                cleanSnareDucker.setDuckDepthPercent(duckDepth);
                cleanSnareDucker.process(buffer, numSamples);

                // 2. Tab 2: EQ (4 Surgical Bands + 100 Hz Under the Hood HPF)
                float body    = cleanEqBodyParam    ? cleanEqBodyParam->load(std::memory_order_relaxed)    : 0.0f;
                float box     = cleanEqBoxParam     ? cleanEqBoxParam->load(std::memory_order_relaxed)     : 0.0f;
                float bite    = cleanEqBiteParam    ? cleanEqBiteParam->load(std::memory_order_relaxed)    : 0.0f;
                float sparkle = cleanEqSparkleParam ? cleanEqSparkleParam->load(std::memory_order_relaxed) : 0.0f;

                cleanEqualizer.setParameters(0.0f, body, box, bite, sparkle); // 0.0f = 100 Hz fixed HPF
                cleanEqualizer.process(buffer, numSamples);

                // 2b. Dynamic Vocal Sidechain Pocket (2.4 kHz, Q=1.2, max -1.8 dB before optical compressor)
                cleanVocalDucker.process(buffer, numSamples);

                // 3. Zero-UI Studio Optical Tube Leveler (calibrated under the hood: Density 45%, Release 120ms)
                cleanCompressor.setParameters(45.0f, 120.0f);
                cleanCompressor.process(buffer, numSamples);

                // 3b. Lead Solo Inter-Plugin Priority Ducker for Clean/Crunch (Stereo 2.0 kHz Q=1.3 up to -2.0 dB + -0.8 dB broadband)
                const float cleanVocalDuckDb = -cleanVocalDucker.getCurrentGainReductionDb();
                const float cleanSnareDuckDb = -cleanSnareDucker.getCurrentGainReductionDb();
                cleanLeadDucker.process(buffer, numSamples, cleanVocalDuckDb, cleanSnareDuckDb);

                // 4. Hidden Finishing Chain:
                // Stage 1: Sub HPF 30 Hz (18 dB/oct Butterworth) — DC offset & sub rumble elimination
                // Stage 2: Side-HPF 110 Hz (12 dB/oct Butterworth) — Clean Mono-Maker centering low-end in Mid
                cleanFinishingChain.process(buffer, numSamples);
            }
            break;
        }

        case (int)GuitarMode::LeadCleanCrunch:
        {
            const bool leadBypass = leadCleanBypassParam != nullptr && leadCleanBypassParam->load(std::memory_order_relaxed) > 0.5f;
            if (!leadBypass)
            {
                // Capture incoming telemetry sample for waveform/visualizer
                latestWaveSample.store(buffer.getSample(0, 0), std::memory_order_relaxed);
                latestFftSample.store(buffer.getSample(0, 0), std::memory_order_relaxed);

                // 1. Tab 0: START (Solo Vocal Role / Rig Matrix + Neural Doubler / 45° Pan)
                int vocalMode = leadCleanVocalModeParam ? (int)leadCleanVocalModeParam->load(std::memory_order_relaxed) : 1;
                int presetIdx = leadCleanPresetIdxParam ? (int)leadCleanPresetIdxParam->load(std::memory_order_relaxed) : 0;

                int sourceMode = getSourceMode(GuitarMode::LeadCleanCrunch);
                leadCleanStompbox.setSourceMode(sourceMode);
                leadCleanStompbox.setGenrePreset(presetIdx);
                leadCleanStompbox.process(buffer, numSamples);

                bool leadCleanAmpOn = (sourceMode != 2);
                leadCleanRigMatrix.setAmpSimEnabled(leadCleanAmpOn);
                leadCleanRigMatrix.setParameters(vocalMode, presetIdx);
                leadCleanRigMatrix.process(buffer, numSamples);

                // 2. Tab 1: EQ (4 Bands + 120 Hz Under the Hood HPF)
                float body = leadCleanEqBodyParam ? leadCleanEqBodyParam->load(std::memory_order_relaxed) : 0.0f;
                float nose = leadCleanEqNoseParam ? leadCleanEqNoseParam->load(std::memory_order_relaxed) : 0.0f;
                float sing = leadCleanEqSingParam ? leadCleanEqSingParam->load(std::memory_order_relaxed) : 0.0f;
                float silk = leadCleanEqSilkParam ? leadCleanEqSilkParam->load(std::memory_order_relaxed) : 0.0f;

                leadCleanEqualizer.setParameters(0.0f, body, nose, sing, silk); // 0.0f = 120 Hz fixed HPF
                leadCleanEqualizer.process(buffer, numSamples);

                // 3. Zero-UI Studio Opto Tube Sustain Leveler (calibrated under the hood: Sustain 50%, Release 280ms)
                leadCleanCompressor.setParameters(50.0f, 280.0f);
                leadCleanCompressor.process(buffer, numSamples);

                // Pre-FX Lead Envelope tap for InterPluginLeadBus
                const float leadPeak = buffer.getMagnitude(0, numSamples);
                const float leadRms = buffer.getRMSLevel(0, 0, numSamples);
                AsanovSound::InterPluginLeadBus::getInstance().pushLeadBlock(leadPeak, leadRms);

                // 4. Ping-Pong Delay (1/8 L + 1/4 R Space Macro)
                double hostBpm = 120.0;
                int64_t samplePos = -1;
                bool isPlaying = false;
                if (auto* ph = getPlayHead())
                {
                    if (auto posOpt = ph->getPosition())
                    {
                        isPlaying = posOpt->getIsPlaying();
                        if (auto bpmOpt = posOpt->getBpm())
                            hostBpm = *bpmOpt;
                        if (auto timeInSamples = posOpt->getTimeInSamples())
                            samplePos = *timeInSamples;
                    }
                }
                leadCleanDelay.setBpm(hostBpm);
                const bool delayEnabled = leadCleanDelayEnableParam != nullptr && leadCleanDelayEnableParam->load(std::memory_order_relaxed) > 0.5f;
                const float delayMix = leadCleanDelayMixParam != nullptr ? leadCleanDelayMixParam->load(std::memory_order_relaxed) : 25.0f;
                const bool autoDuck = leadCleanSpaceDuckParam == nullptr || leadCleanSpaceDuckParam->load(std::memory_order_relaxed) > 0.5f;
                leadCleanDelay.setParameters(delayEnabled, delayMix, autoDuck);
                leadCleanDelay.process(buffer, numSamples);

                // 5. Inter-Plugin MasterFIX Reverb Send (Snare/Long Plate Reverb Bus)
                // Filtered through 120 Hz HPF + 3.8 kHz LPF with micro-send gain 0.16f (-15 dB)
                // Only push when DAW transport is actively playing and send is enabled
                const bool revSendEnabled = leadCleanReverbSendParam != nullptr && leadCleanReverbSendParam->load(std::memory_order_relaxed) > 0.5f;
                leadCleanReverbSend.setEnabled(revSendEnabled);
                if (revSendEnabled && (isPlaying || buffer.getMagnitude(0, numSamples) > 0.001f))
                {
                    leadCleanReverbSend.processAndPush(buffer, numSamples, samplePos);
                }

                // 6. Hidden Finishing Chain:
                // Stage 1: Sub HPF 30 Hz (18 dB/oct Butterworth) — DC offset & sub rumble elimination
                // Stage 2: Smoothing LPF 12.5 kHz (18 dB/oct Butterworth) — Harsh fizz smoothing
                leadCleanFinishingChain.process(buffer, numSamples);
            }
            break;
        }

        case (int)GuitarMode::LeadDist:
        {
            const bool leadBypass = leadDistBypassParam != nullptr && leadDistBypassParam->load(std::memory_order_relaxed) > 0.5f;
            if (!leadBypass)
            {
                // Capture incoming telemetry sample for waveform/visualizer
                latestWaveSample.store(buffer.getSample(0, 0), std::memory_order_relaxed);
                latestFftSample.store(buffer.getSample(0, 0), std::memory_order_relaxed);

                // 1. Tab 0: START (Solo Vocal Role / Rig Matrix + Neural Doubler / 45° Pan)
                int vocalMode = leadDistVocalModeParam ? (int)leadDistVocalModeParam->load(std::memory_order_relaxed) : 1;
                int presetIdx = leadDistPresetParam    ? (int)leadDistPresetParam->load(std::memory_order_relaxed) : 0;

                int sourceMode = getSourceMode(GuitarMode::LeadDist);
                leadDistStompbox.setSourceMode(sourceMode);
                leadDistStompbox.setGenrePreset(presetIdx);
                leadDistStompbox.process(buffer, numSamples);

                bool leadDistAmpOn = (sourceMode != 2);
                leadDistRigMatrix.setAmpSimEnabled(leadDistAmpOn);
                leadDistRigMatrix.setParameters(vocalMode, presetIdx);
                leadDistRigMatrix.process(buffer, numSamples);

                // 2. Tab 1: EQ (3 Bands + 120 Hz Under the Hood HPF)
                float body  = leadDistEqBodyParam       ? leadDistEqBodyParam->load(std::memory_order_relaxed)       : 0.0f;
                float agg   = leadDistEqAggressionParam ? leadDistEqAggressionParam->load(std::memory_order_relaxed) : 0.0f;
                float brt   = leadDistEqBrightParam     ? leadDistEqBrightParam->load(std::memory_order_relaxed)     : 0.0f;

                leadDistEqualizer.setParameters(120.0f, body, agg, brt); // 120 Hz fixed HPF
                leadDistEqualizer.process(buffer, numSamples);

                // 3. Zero-UI Opto/FET 4:1 Soft-Knee Solo Sustain Leveler (calibrated under the hood: Sustain 45%, Release 180ms)
                leadDistCompressor.setParameters(45.0f, 180.0f);
                leadDistCompressor.process(buffer, numSamples);

                // Pre-FX Lead Envelope tap for InterPluginLeadBus
                const float leadPeak = buffer.getMagnitude(0, numSamples);
                const float leadRms = buffer.getRMSLevel(0, 0, numSamples);
                AsanovSound::InterPluginLeadBus::getInstance().pushLeadBlock(leadPeak, leadRms);

                // 4. Tab 3: SPACE (Ping-Pong Delay 1/8 + 1/4 + Ambient Plate 25ms Pre-delay + Auto-Duck FX)
                double hostBpm = 120.0;
                if (auto* ph = getPlayHead())
                {
                    if (auto posOpt = ph->getPosition())
                    {
                        if (auto bpmOpt = posOpt->getBpm())
                            hostBpm = *bpmOpt;
                    }
                }
                leadDistSpace.setBpm(hostBpm);
                const bool delayEnabled = leadDistDelayEnableParam == nullptr || leadDistDelayEnableParam->load(std::memory_order_relaxed) > 0.5f;
                const bool reverbEnabled = leadDistReverbEnableParam == nullptr || leadDistReverbEnableParam->load(std::memory_order_relaxed) > 0.5f;
                const float spaceMix = leadDistSpaceDelayParam != nullptr ? leadDistSpaceDelayParam->load(std::memory_order_relaxed) : 30.0f;
                const bool autoDuck = leadDistSpaceDuckParam == nullptr || leadDistSpaceDuckParam->load(std::memory_order_relaxed) > 0.5f;

                const float effDelay = delayEnabled ? spaceMix : 0.0f;
                const float effReverb = reverbEnabled ? (spaceMix * 0.5f) : 0.0f;

                leadDistSpace.setParameters(effDelay, effReverb, autoDuck);
                leadDistSpace.process(buffer, numSamples);
            }
            break;
        }

        default:
            // Placeholder instruments (AC GTR, LEAD DIST, AC BUS, DIST BUS):
            // 0% CPU Overhead — audio passes straight through!
            latestWaveSample.store(buffer.getSample(0, 0), std::memory_order_relaxed);
            break;
    }

    // -------------------------------------------------------------------------
    // Final Master Output Stage (Persistent across all modes & tabs)
    // -------------------------------------------------------------------------
    float masterGainDb = outputGainParam ? outputGainParam->load(std::memory_order_relaxed) : 0.0f;
    float masterGainLin = (masterGainDb <= -59.5f) ? 0.0f : std::pow(10.0f, masterGainDb / 20.0f);
    buffer.applyGain(masterGainLin);

    // MasterFIX Smart VCA Group Trim Offset & Telemetry
    auto vcaGrp = guitarModeToVcaGroup(activeMode.load(std::memory_order_relaxed));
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

    // Final True-Peak Soft-Clipper (-2.5 dBFS knee to -1.0 dBFS ceiling: 0.8912509f)
    // Applied strictly AFTER masterGainLin and VCA group trim with zero intermediate hard clamps.
    constexpr float kTruePeakCeiling = 0.8912509f; // -1.0 dBFS
    constexpr float kSoftKnee        = 0.7498942f; // -2.5 dBFS
    constexpr float kClipRange       = kTruePeakCeiling - kSoftKnee;
    const int channelsToClip = std::min(2, numChannels);

    for (int ch = 0; ch < channelsToClip; ++ch)
    {
        float* data = buffer.getWritePointer(ch);
        for (int i = 0; i < numSamples; ++i)
        {
            float x = data[i];
            if (!std::isfinite(x))
            {
                data[i] = 0.0f;
                continue;
            }
            const float absX = std::abs(x);
            if (absX > kSoftKnee)
            {
                const float compressed = kSoftKnee + kClipRange * std::tanh((absX - kSoftKnee) / kClipRange);
                data[i] = std::copysign(std::min(kTruePeakCeiling, compressed), x);
            }
        }
    }

    // Output Peak Metering for Master Output Card
    float peakL = buffer.getMagnitude(0, 0, numSamples);
    float peakR = (numChannels > 1) ? buffer.getMagnitude(1, 0, numSamples) : peakL;
    if (std::isnan(peakL) || std::isinf(peakL)) peakL = 0.0f;
    if (std::isnan(peakR) || std::isinf(peakR)) peakR = 0.0f;
    outputPeakL.store(peakL, std::memory_order_relaxed);
    outputPeakR.store(peakR, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* GuitarFixAudioProcessor::createEditor()
{
    return new GuitarFixAudioProcessorEditor(*this);
}

void GuitarFixAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (auto* p = apvts.getRawParameterValue("bass_input_trim"))
        bassInputTrimDb.store(p->load(), std::memory_order_relaxed);
    if (auto* p = apvts.getRawParameterValue("rhythm_input_trim"))
        rhythmInputTrimDb.store(p->load(), std::memory_order_relaxed);

    auto state = apvts.copyState();
    state.setProperty("hasManualModuleSelection", hasManualModuleSelection.load(std::memory_order_relaxed), nullptr);
    state.setProperty("hasAutoRoutedOnce", hasAutoRoutedOnce.load(std::memory_order_relaxed), nullptr);
    state.setProperty("welcomeDismissed", welcomeDismissed.load(std::memory_order_relaxed), nullptr);
    state.setProperty("activeMode", activeMode.load(std::memory_order_relaxed), nullptr);
    state.setProperty("currentPresetIndex", currentPresetIndex.load(std::memory_order_relaxed), nullptr);
    state.setProperty("isUserModified", isUserModified.load(std::memory_order_relaxed), nullptr);
    state.setProperty("bassInputTrimDb", bassInputTrimDb.load(std::memory_order_relaxed), nullptr);
    state.setProperty("rhythmInputTrimDb", rhythmInputTrimDb.load(std::memory_order_relaxed), nullptr);
    state.setProperty("wizard_completed", isWizardCompleted(), nullptr);
    state.setProperty("rhy_dist_amp_sim_on", isAmpSimOn(GuitarMode::RhyDist), nullptr);
    state.setProperty("ac_gtr_amp_sim_on", isAmpSimOn(GuitarMode::AcGtr), nullptr);
    state.setProperty("clean_crunch_amp_sim_on", isAmpSimOn(GuitarMode::CleanCrunch), nullptr);
    state.setProperty("lead_clean_amp_sim_on", isAmpSimOn(GuitarMode::LeadCleanCrunch), nullptr);
    state.setProperty("lead_dist_amp_sim_on", isAmpSimOn(GuitarMode::LeadDist), nullptr);

    state.setProperty("rhy_dist_source_mode", getSourceMode(GuitarMode::RhyDist), nullptr);
    state.setProperty("clean_crunch_source_mode", getSourceMode(GuitarMode::CleanCrunch), nullptr);
    state.setProperty("lead_clean_source_mode", getSourceMode(GuitarMode::LeadCleanCrunch), nullptr);
    state.setProperty("lead_dist_source_mode", getSourceMode(GuitarMode::LeadDist), nullptr);

    // Explicit persistence for Acoustic Guitar (AC GTR) parameters
    state.setProperty("ac_gtr_preset_idx", acGtrPresetParam ? acGtrPresetParam->load(std::memory_order_relaxed) : 0.0f, nullptr);
    state.setProperty("ac_gtr_track_mode", acGtrTrackModeParam ? acGtrTrackModeParam->load(std::memory_order_relaxed) : 2.0f, nullptr);
    state.setProperty("ac_gtr_duck", acGtrDuckParam ? acGtrDuckParam->load(std::memory_order_relaxed) : 50.0f, nullptr);
    state.setProperty("ac_gtr_body_warmth", acGtrBodyWarmthParam ? acGtrBodyWarmthParam->load(std::memory_order_relaxed) : 0.0f, nullptr);
    state.setProperty("ac_gtr_body_notch", acGtrBodyNotchParam ? acGtrBodyNotchParam->load(std::memory_order_relaxed) : 0.0f, nullptr);
    state.setProperty("ac_gtr_debox", acGtrDeboxParam ? acGtrDeboxParam->load(std::memory_order_relaxed) : 0.0f, nullptr);
    state.setProperty("ac_gtr_strum", acGtrStrumParam ? acGtrStrumParam->load(std::memory_order_relaxed) : 0.0f, nullptr);
    state.setProperty("ac_gtr_sparkle", acGtrSparkleParam ? acGtrSparkleParam->load(std::memory_order_relaxed) : 0.0f, nullptr);
    state.setProperty("ac_gtr_delay_enable", acGtrDelayEnableParam ? acGtrDelayEnableParam->load(std::memory_order_relaxed) : 0.0f, nullptr);
    state.setProperty("ac_gtr_delay_mix", acGtrDelayMixParam ? acGtrDelayMixParam->load(std::memory_order_relaxed) : 25.0f, nullptr);
    state.setProperty("ac_gtr_hpf_tight", acGtrHpfTightParam ? acGtrHpfTightParam->load(std::memory_order_relaxed) : 0.0f, nullptr);

    if (hasCustomPresetState.load(std::memory_order_relaxed))
    {
        std::map<juce::String, float> map;
        {
            const juce::ScopedLock sl(customStateLock);
            map = customParamMap;
        }
        juce::ValueTree customTree("CUSTOM_PRESET_MAP");
        for (const auto& kv : map)
        {
            juce::ValueTree item("P");
            item.setProperty("id", kv.first, nullptr);
            item.setProperty("v", kv.second, nullptr);
            customTree.addChild(item, -1, nullptr);
        }
        state.addChild(customTree, -1, nullptr);
    }

    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void GuitarFixAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const bool fromHistory = historyManager.isCurrentlyRestoring();
    isRestoringState.store(true, std::memory_order_release);
    lastPresetAppliedTimeMs.store(juce::Time::currentTimeMillis(), std::memory_order_release);

    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto vt = juce::ValueTree::fromXml(*xmlState);
        apvts.replaceState(vt);

        if (vt.hasProperty("welcomeDismissed"))
            welcomeDismissed.store((bool)vt.getProperty("welcomeDismissed"), std::memory_order_relaxed);

        if (vt.hasProperty("wizard_completed"))
            setWizardCompleted((bool)vt.getProperty("wizard_completed"));
        if (vt.hasProperty("rhy_dist_amp_sim_on"))
            setAmpSimOn(GuitarMode::RhyDist, (bool)vt.getProperty("rhy_dist_amp_sim_on"));
        if (vt.hasProperty("ac_gtr_amp_sim_on"))
            setAmpSimOn(GuitarMode::AcGtr, (bool)vt.getProperty("ac_gtr_amp_sim_on"));
        if (vt.hasProperty("clean_crunch_amp_sim_on"))
            setAmpSimOn(GuitarMode::CleanCrunch, (bool)vt.getProperty("clean_crunch_amp_sim_on"));
        if (vt.hasProperty("lead_clean_amp_sim_on"))
            setAmpSimOn(GuitarMode::LeadCleanCrunch, (bool)vt.getProperty("lead_clean_amp_sim_on"));
        if (vt.hasProperty("lead_dist_amp_sim_on"))
            setAmpSimOn(GuitarMode::LeadDist, (bool)vt.getProperty("lead_dist_amp_sim_on"));

        if (vt.hasProperty("rhy_dist_source_mode"))
            setSourceMode(GuitarMode::RhyDist, (int)vt.getProperty("rhy_dist_source_mode"));
        if (vt.hasProperty("clean_crunch_source_mode"))
            setSourceMode(GuitarMode::CleanCrunch, (int)vt.getProperty("clean_crunch_source_mode"));
        if (vt.hasProperty("lead_clean_source_mode"))
            setSourceMode(GuitarMode::LeadCleanCrunch, (int)vt.getProperty("lead_clean_source_mode"));
        if (vt.hasProperty("lead_dist_source_mode"))
            setSourceMode(GuitarMode::LeadDist, (int)vt.getProperty("lead_dist_source_mode"));

        hasManualModuleSelection.store(vt.getProperty("hasManualModuleSelection", false), std::memory_order_relaxed);
        hasAutoRoutedOnce.store(vt.getProperty("hasAutoRoutedOnce", false), std::memory_order_relaxed);

        if (vt.hasProperty("activeMode"))
            setActiveMode((int)vt.getProperty("activeMode"), false);
        else if (auto* modeParam = apvts.getRawParameterValue("active_guitar_mode"))
            setActiveMode((int)modeParam->load(), false);

        if (vt.hasProperty("currentPresetIndex"))
            currentPresetIndex.store((int)vt.getProperty("currentPresetIndex"), std::memory_order_relaxed);
        if (vt.hasProperty("isUserModified"))
            isUserModified.store((bool)vt.getProperty("isUserModified"), std::memory_order_relaxed);
        lastSeenGlobalSnapshotEpoch.store(AsanovSound::InterPluginGlobalHub::getInstance().getSnapshotEpoch(), std::memory_order_relaxed);

        if (vt.hasProperty("bassInputTrimDb"))
            setBassInputTrimDb((float)vt.getProperty("bassInputTrimDb"));
        else if (auto* trimParam = apvts.getRawParameterValue("bass_input_trim"))
            setBassInputTrimDb(trimParam->load());

        if (vt.hasProperty("rhythmInputTrimDb"))
            setRhythmInputTrimDb((float)vt.getProperty("rhythmInputTrimDb"));
        else if (auto* rhythmTrimParam = apvts.getRawParameterValue("rhythm_input_trim"))
            setRhythmInputTrimDb(rhythmTrimParam->load());

        auto restoreParam = [this](const juce::ValueTree& tree, const juce::Identifier& id, const juce::String& paramId) {
            if (tree.hasProperty(id))
            {
                float val = static_cast<float>(tree.getProperty(id));
                if (auto* p = apvts.getParameter(paramId))
                    p->setValueNotifyingHost(p->convertTo0to1(val));
            }
        };

        restoreParam(vt, "ac_gtr_preset_idx", "ac_gtr_preset_idx");
        restoreParam(vt, "ac_gtr_track_mode", "ac_gtr_track_mode");
        restoreParam(vt, "ac_gtr_duck", "ac_gtr_duck");
        restoreParam(vt, "ac_gtr_body_warmth", "ac_gtr_body_warmth");
        restoreParam(vt, "ac_gtr_body_notch", "ac_gtr_body_notch");
        restoreParam(vt, "ac_gtr_debox", "ac_gtr_debox");
        restoreParam(vt, "ac_gtr_strum", "ac_gtr_strum");
        restoreParam(vt, "ac_gtr_sparkle", "ac_gtr_sparkle");
        restoreParam(vt, "ac_gtr_delay_enable", "ac_gtr_delay_enable");
        restoreParam(vt, "ac_gtr_delay_mix", "ac_gtr_delay_mix");
        restoreParam(vt, "ac_gtr_hpf_tight", "ac_gtr_hpf_tight");

        auto customTree = vt.getChildWithName("CUSTOM_PRESET_MAP");
        if (customTree.isValid())
        {
            std::map<juce::String, float> map;
            for (int i = 0; i < customTree.getNumChildren(); ++i)
            {
                auto item = customTree.getChild(i);
                juce::String id = item.getProperty("id").toString();
                float v = static_cast<float>(item.getProperty("v"));
                map[id] = v;
            }
            {
                const juce::ScopedLock sl(customStateLock);
                customParamMap = std::move(map);
                hasCustomPresetState.store(true, std::memory_order_release);
            }
        }

        hasRestoredProjectState.store(true, std::memory_order_release);
    }

    isRestoringState.store(false, std::memory_order_release);
    if (!fromHistory)
        historyManager.resetBaseline();
}

juce::String GuitarFixAudioProcessor::getTrackDisplayName() const
{
    switch (static_cast<GuitarMode>(getActiveMode()))
    {
        case GuitarMode::Bass: return "Bass Track";
        case GuitarMode::AcGtr:
        {
            int tMode = getAcousticTrackMode();
            if (tMode == 0) return "Acoustic Guitar (Left)";
            if (tMode == 1) return "Acoustic Guitar (Right)";
            return "Acoustic Guitar (Doubler)";
        }
        case GuitarMode::RhyDist:
        {
            int tMode = getRhythmTrackMode();
            if (tMode == 1) return "Rhythm Guitar (Left)";
            if (tMode == 2) return "Rhythm Guitar (Right)";
            return "Rhythm Guitar";
        }
        case GuitarMode::CleanCrunch:
        {
            int tMode = getCleanCrunchTrackMode();
            if (tMode == 0) return "Clean Guitar (Left 55% L)";
            if (tMode == 1) return "Clean Guitar (Right 55% R)";
            return "Clean Guitar (Neural Doubler)";
        }
        case GuitarMode::LeadCleanCrunch:
        {
            int vMode = getLeadCleanCrunchVocalMode();
            if (vMode == 0) return "Lead Clean (Solo Center)";
            return "Lead Clean (Solo + Vocal Duet 45°)";
        }
        case GuitarMode::LeadDist:
        {
            int vMode = getLeadDistVocalMode();
            if (vMode == 0) return "Lead Distortion (Solo Center)";
            return "Lead Distortion (Solo + Vocal Duet 45°)";
        }
        case GuitarMode::AcBus: return "Acoustic Bus";
        case GuitarMode::DistBus: return "Guitar Bus";
        case GuitarMode::Count:
        default: return "Guitar Track";
    }
}

void GuitarFixAudioProcessor::executeOfflineAnalysis(float& outDetectedPeakDb, float& outTargetPeakDb, float& outCalculatedTrimDb)
{
    const float* channelPtrs[2] = { historyL.data(), historyR.data() };
    AsanovSound::InterPluginOfflineScanner::analyzeTrackOffline(
        AsanovSound::PluginSuiteType::GuitarFIX, getActiveMode(), getRhythmTrackMode(),
        currentTrackName, channelPtrs, 2, HistoryLength,
        static_cast<float>(currentSampleRate), 1,
        outDetectedPeakDb, outTargetPeakDb, outCalculatedTrimDb,
        instanceUniqueId
    );
}

void GuitarFixAudioProcessor::applyOfflineTrim(float calculatedTrimDb)
{
    isTrackCalibrated.store(true, std::memory_order_relaxed);
    int mode = getActiveMode();
    if (mode == static_cast<int>(GuitarMode::Bass))
    {
        setBassInputTrimDb(calculatedTrimDb);
    }
    else if (mode == static_cast<int>(GuitarMode::RhyDist))
    {
        setRhythmInputTrimDb(calculatedTrimDb);
    }
}

// Juce C++ Factory
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GuitarFixAudioProcessor();
}
