#include "PluginProcessor.h"
// #include "PluginEditor.h"

namespace OverFix
{

OverFixAudioProcessor::OverFixAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    , apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    cymbalsModeParam = apvts.getRawParameterValue("cymbals_mode_index");
    cutKickParam     = apvts.getRawParameterValue("cut_kick");
    cutSnareParam    = apvts.getRawParameterValue("cut_snare");
    widthParam       = apvts.getRawParameterValue("width");
    tightnessParam   = apvts.getRawParameterValue("tightness");

    allSmoothParam  = apvts.getRawParameterValue("all_smooth");
    allAirParam     = apvts.getRawParameterValue("all_air");

    crashWarmthParam  = apvts.getRawParameterValue("crash_warmth");
    crashGongParam    = apvts.getRawParameterValue("crash_gong");
    crashDeharshParam = apvts.getRawParameterValue("crash_deharsh");
    crashShineParam   = apvts.getRawParameterValue("crash_shine");

    rideWashParam = apvts.getRawParameterValue("ride_wash");
    ridePingParam = apvts.getRawParameterValue("ride_ping");
    rideBellParam = apvts.getRawParameterValue("ride_bell");
    rideAirParam  = apvts.getRawParameterValue("ride_air");

    chinaBarkParam   = apvts.getRawParameterValue("china_bark");
    chinaPierceParam = apvts.getRawParameterValue("china_pierce");
    chinaSizzleParam = apvts.getRawParameterValue("china_sizzle");

    compStyleParam  = apvts.getRawParameterValue("comp_style");
    compAttackParam = apvts.getRawParameterValue("compAttack");
    compPumpParam   = apvts.getRawParameterValue("compPump");
    sparkleParam    = apvts.getRawParameterValue("sparkle");
    outputGainParam = apvts.getRawParameterValue("outputGain");
    bypassParam     = apvts.getRawParameterValue("bypass");

    limiterModeParam   = apvts.getRawParameterValue("limiter_mode");
    limiterBypassParam = apvts.getRawParameterValue("limiter_bypass");
}

juce::AudioProcessorValueTreeState::ParameterLayout OverFixAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // 1. Cymbals Mode: 0 = ALL CYMBALS, 1 = CRASH L, 2 = CRASH R, 3 = RIDE, 4 = CHINA / SPLASH
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "cymbals_mode_index", 1 },
        "Cymbals Mode",
        juce::StringArray { "ALL CYMBALS", "CRASH L", "CRASH R", "RIDE", "CHINA / SPLASH" },
        0
    ));

    // 2. Cut Kick (< 140 Hz) and Cut Snare (< 550 Hz)
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "cut_kick", 1 },
        "Cut Kick (< 140 Hz)",
        false
    ));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "cut_snare", 1 },
        "Cut Snare (< 550 Hz)",
        false
    ));

    // 3. Width: 0% to 100% (mapped to max 70% in DSP)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "width", 1 },
        "Stereo Width",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f),
        100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
    ));

    // 4. Tightness: 0% to 100%
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "tightness", 1 },
        "Tightness",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
    ));

    // Profile 0: All Cymbals EQ (2 faders)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "all_smooth", 1 }, "Smooth",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                float db = -(val * 0.01f) * 6.0f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return juce::String(db, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "all_air", 1 }, "Air",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                float db = (val * 0.01f) * 4.5f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(db, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // Profile 1 & 2: Crash EQ (4 faders)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "crash_warmth", 1 }, "Body Warmth",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "crash_gong", 1 }, "Gong Killer",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "crash_deharsh", 1 }, "De-Harsh",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "crash_shine", 1 }, "Shine",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    // Profile 3: Ride EQ (4 faders)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "ride_wash", 1 }, "Wash Tamer",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "ride_ping", 1 }, "Stick Ping",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "ride_bell", 1 }, "Bell Clarity",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "ride_air", 1 }, "Top Air",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    // Profile 4: China EQ (3 faders)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "china_bark", 1 }, "Trash Bark",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "china_pierce", 1 }, "Ear Pierce Cut",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "china_sizzle", 1 }, "Sizzle",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")));

    // Dynamics & Saturation (Synced via OverheadsSyncBus)
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID { "comp_style", 1 },
        "Compression Style",
        0, 2, 1
    ));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "compAttack", 1 },
        "Attack",
        juce::NormalisableRange<float>(
            2.0f, 30.0f,
            [](float start, float end, float prop) { return end - prop * (end - start); },
            [](float start, float end, float val) { return std::clamp((end - val) / (end - start), 0.0f, 1.0f); },
            [](float start, float end, float val) { return std::clamp(std::round(val * 10.0f) * 0.1f, start, end); }
        ),
        15.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")
    ));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "compPump", 1 },
        "Pump / Body",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
    ));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "sparkle", 1 },
        "Sparkle",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
    ));

    // Output Gain: -60.0 dB to +6.0 dB
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "outputGain", 1 },
        "Output Gain",
        juce::NormalisableRange<float>(-60.0f, 6.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
    ));

    // Master Bypass
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "bypass", 1 },
        "Bypass",
        false
    ));

    // Final Limiter Mode: 0 = Smooth, 1 = Hard, 2 = Off
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "limiter_mode", 1 },
        "Limiter Mode",
        juce::StringArray { "Smooth", "Hard", "Off" },
        2
    ));

    // Limiter Bypass (true by default)
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "limiter_bypass", 1 },
        "Limiter Bypass",
        true
    ));

    return { params.begin(), params.end() };
}

void OverFixAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    dsp.prepare(sampleRate, samplesPerBlock);
    finalLimiter.prepare(sampleRate, samplesPerBlock);
    const bool initLimBypass = limiterBypassParam && (limiterBypassParam->load(std::memory_order_relaxed) > 0.5f);
    const int initLimModeIdx = limiterModeParam ? (int)std::round(limiterModeParam->load(std::memory_order_relaxed)) : 2;
    auto initLimMode = initLimBypass ? FinalLimiterDSP::Mode::Off
        : (initLimModeIdx == 0 ? FinalLimiterDSP::Mode::Smooth
        : (initLimModeIdx == 1 ? FinalLimiterDSP::Mode::Hard : FinalLimiterDSP::Mode::Off));
    finalLimiter.setBypassed(initLimBypass || initLimMode == FinalLimiterDSP::Mode::Off);
    finalLimiter.setMode(initLimMode);
    setLatencySamples(finalLimiter.getLatencySamples());
}

void OverFixAudioProcessor::releaseResources()
{
    dsp.reset();
    finalLimiter.reset();
}

void OverFixAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalInChannels  = getTotalNumInputChannels();
    const int totalOutChannels = getTotalNumOutputChannels();
    const int numSamples       = buffer.getNumSamples();

    for (int i = totalInChannels; i < totalOutChannels; ++i)
        buffer.clear(i, 0, numSamples);

    if (numSamples <= 0 || totalInChannels < 2)
        return;

    visualizerBufferIn.push(buffer.getReadPointer(0), buffer.getReadPointer(1), numSamples);

    if (isBypassed())
    {
        visualizerBufferOut.push(buffer.getReadPointer(0), buffer.getReadPointer(1), numSamples);
        return;
    }

    // Read parameter values
    int cMode = (cymbalsModeParam != nullptr) ? (int)std::round(cymbalsModeParam->load(std::memory_order_relaxed)) : 0;
    float widthVal     = (widthParam != nullptr)     ? widthParam->load(std::memory_order_relaxed)     : 100.0f;
    float tightnessVal = (tightnessParam != nullptr) ? tightnessParam->load(std::memory_order_relaxed) : 0.0f;

    bool cutKickVal  = isCutKickActive();
    bool cutSnareVal = isCutSnareActive();

    float allSmoothVal = (allSmoothParam != nullptr)  ? allSmoothParam->load(std::memory_order_relaxed)  : 0.0f;
    float allAirVal    = (allAirParam != nullptr)     ? allAirParam->load(std::memory_order_relaxed)     : 0.0f;

    float crashWarmthVal  = (crashWarmthParam != nullptr)  ? crashWarmthParam->load(std::memory_order_relaxed)  : 0.0f;
    float crashGongVal    = (crashGongParam != nullptr)    ? crashGongParam->load(std::memory_order_relaxed)    : 0.0f;
    float crashDeharshVal = (crashDeharshParam != nullptr) ? crashDeharshParam->load(std::memory_order_relaxed) : 0.0f;
    float crashShineVal   = (crashShineParam != nullptr)   ? crashShineParam->load(std::memory_order_relaxed)   : 0.0f;

    float rideWashVal = (rideWashParam != nullptr) ? rideWashParam->load(std::memory_order_relaxed) : 0.0f;
    float ridePingVal = (ridePingParam != nullptr) ? ridePingParam->load(std::memory_order_relaxed) : 0.0f;
    float rideBellVal = (rideBellParam != nullptr) ? rideBellParam->load(std::memory_order_relaxed) : 0.0f;
    float rideAirVal  = (rideAirParam != nullptr)  ? rideAirParam->load(std::memory_order_relaxed)  : 0.0f;

    float chinaBarkVal   = (chinaBarkParam != nullptr)   ? chinaBarkParam->load(std::memory_order_relaxed)   : 0.0f;
    float chinaPierceVal = (chinaPierceParam != nullptr) ? chinaPierceParam->load(std::memory_order_relaxed) : 0.0f;
    float chinaSizzleVal = (chinaSizzleParam != nullptr) ? chinaSizzleParam->load(std::memory_order_relaxed) : 0.0f;

    int compStyleVal = (compStyleParam != nullptr) ? (int)std::round(compStyleParam->load(std::memory_order_relaxed)) : 1;
    dsp.setCompStyle(compStyleVal);

    float attackVal  = (compAttackParam != nullptr) ? compAttackParam->load(std::memory_order_relaxed) : 15.0f;
    float pumpVal    = (compPumpParam != nullptr)   ? compPumpParam->load(std::memory_order_relaxed)   : 0.0f;
    float sparkleVal = (sparkleParam != nullptr)    ? sparkleParam->load(std::memory_order_relaxed)    : 0.0f;
    float outGainVal = (outputGainParam != nullptr) ? outputGainParam->load(std::memory_order_relaxed) : 0.0f;

    int64_t samplePos = -1;
    if (auto* ph = getPlayHead())
    {
        if (auto posOpt = ph->getPosition())
        {
            if (posOpt->getTimeInSamples().hasValue())
                samplePos = *posOpt->getTimeInSamples();
        }
    }

    dsp.process(buffer,
                cMode, cutKickVal, cutSnareVal, widthVal, tightnessVal,
                allSmoothVal, allAirVal,
                crashWarmthVal, crashGongVal, crashDeharshVal, crashShineVal,
                rideWashVal, ridePingVal, rideBellVal, rideAirVal,
                chinaBarkVal, chinaPierceVal, chinaSizzleVal,
                attackVal, pumpVal, sparkleVal, outGainVal,
                samplePos,
                !isHostedInContainer);

    // Final Smart Limiter (Mode & Bypass synced from APVTS)
    const bool limBypass = limiterBypassParam && (limiterBypassParam->load(std::memory_order_relaxed) > 0.5f);
    const int limModeIdx = limiterModeParam ? (int)std::round(limiterModeParam->load(std::memory_order_relaxed)) : 2;
    auto targetLimMode   = limBypass ? FinalLimiterDSP::Mode::Off
        : (limModeIdx == 0 ? FinalLimiterDSP::Mode::Smooth
        : (limModeIdx == 1 ? FinalLimiterDSP::Mode::Hard : FinalLimiterDSP::Mode::Off));
    if (finalLimiter.getMode() != targetLimMode)
        finalLimiter.setMode(targetLimMode);
    finalLimiter.setBypassed(limBypass || targetLimMode == FinalLimiterDSP::Mode::Off);

    const int copyCount = std::min(numSamples, (int)preLimScratchL.size());
    if (copyCount > 0)
    {
        const float* srcL = buffer.getReadPointer(0);
        const float* srcR = buffer.getNumChannels() > 1 ? buffer.getReadPointer(1) : srcL;
        std::copy_n(srcL, (size_t)copyCount, preLimScratchL.data());
        std::copy_n(srcR, (size_t)copyCount, preLimScratchR.data());
    }

    finalLimiter.process(buffer);

    if (copyCount > 0)
    {
        finalLimiterVisualizerBuffer.push(
            preLimScratchL.data(),
            preLimScratchR.data(),
            buffer.getReadPointer(0),
            buffer.getNumChannels() > 1 ? buffer.getReadPointer(1) : buffer.getReadPointer(0),
            copyCount);
    }

    visualizerBufferOut.push(buffer.getReadPointer(0),
                             buffer.getNumChannels() > 1 ? buffer.getReadPointer(1) : buffer.getReadPointer(0),
                             numSamples);

    float outPeakL = buffer.getMagnitude(0, 0, numSamples);
    float outPeakR = buffer.getNumChannels() > 1 ? buffer.getMagnitude(1, 0, numSamples) : outPeakL;
    if (std::isnan(outPeakL) || std::isinf(outPeakL)) outPeakL = 0.0f;
    if (std::isnan(outPeakR) || std::isinf(outPeakR)) outPeakR = 0.0f;
    float curL = outputPeakMeterL.load(std::memory_order_relaxed);
    float curR = outputPeakMeterR.load(std::memory_order_relaxed);
    if (std::isnan(curL) || std::isinf(curL)) curL = 0.0f;
    if (std::isnan(curR) || std::isinf(curR)) curR = 0.0f;
    outputPeakMeterL.store(curL * 0.85f + outPeakL * 0.15f, std::memory_order_relaxed);
    outputPeakMeterR.store(curR * 0.85f + outPeakR * 0.15f, std::memory_order_relaxed);
}

juce::AudioProcessorEditor* OverFixAudioProcessor::createEditor() { return nullptr; }

void OverFixAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    bool limByp = isLimiterBypassed() || (finalLimiter.getMode() == FinalLimiterDSP::Mode::Off);
    state.setProperty("limiterBypass", limByp, nullptr);
    state.setProperty("limiterMode", limByp ? 2 : (int)finalLimiter.getMode(), nullptr);
    state.setProperty("audioFilePath", getCurrentAudioFilePath(), nullptr);
    state.setProperty("analyzedPeakMin", finalLimiter.getAnalyzedPeakMin(), nullptr);
    state.setProperty("analyzedPeakAvg", finalLimiter.getAnalyzedPeakAvg(), nullptr);
    state.setProperty("analyzedPeakMax", finalLimiter.getAnalyzedPeakMax(), nullptr);
    state.setProperty("analyzedSmoothGain", finalLimiter.getSmoothGainDb(), nullptr);
    state.setProperty("analyzedHardGain", finalLimiter.getHardGainDb(), nullptr);
    state.setProperty("totalHitsRecorded", finalLimiter.getTotalHitsRecorded(), nullptr);
    state.setProperty("sourceName", finalLimiter.getAnalyzedSourceName(), nullptr);
    state.setProperty("overheadSyncEnabled", overheadSyncEnabled.load(std::memory_order_relaxed), nullptr);

    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void OverFixAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto loadedState = juce::ValueTree::fromXml(*xmlState);
        apvts.replaceState(loadedState);

        if (loadedState.hasProperty("overheadSyncEnabled"))
            overheadSyncEnabled.store((bool)loadedState.getProperty("overheadSyncEnabled"), std::memory_order_relaxed);

        setCurrentAudioFilePath(loadedState.getProperty("audioFilePath", ""));
        int savedMode = loadedState.getProperty("limiterMode", 2);
        float pMin = loadedState.getProperty("analyzedPeakMin", -18.0f);
        float pAvg = loadedState.getProperty("analyzedPeakAvg", -8.0f);
        float pMax = loadedState.getProperty("analyzedPeakMax", -2.0f);
        float sGain = loadedState.getProperty("analyzedSmoothGain", 4.0f);
        float hGain = loadedState.getProperty("analyzedHardGain", 8.0f);
        int totalHits = loadedState.getProperty("totalHitsRecorded", 0);
        juce::String srcName = loadedState.getProperty("sourceName", "");

        finalLimiter.restoreAnalysisState(srcName, totalHits > 0 || getCurrentAudioFilePath().isNotEmpty(),
                                          pMin, pAvg, pMax, sGain, hGain, totalHits);

        const bool limBypass = limiterBypassParam && (limiterBypassParam->load(std::memory_order_relaxed) > 0.5f);
        const int limModeIdx = limiterModeParam ? (int)std::round(limiterModeParam->load(std::memory_order_relaxed)) : savedMode;
        auto m = limBypass ? FinalLimiterDSP::Mode::Off
            : (limModeIdx == 0 ? FinalLimiterDSP::Mode::Smooth
            : (limModeIdx == 1 ? FinalLimiterDSP::Mode::Hard : FinalLimiterDSP::Mode::Off));
        finalLimiter.setBypassed(limBypass || m == FinalLimiterDSP::Mode::Off);
        finalLimiter.setMode(m);
    }
}

} // namespace OverFix

#ifndef DRUMFIX_CONTAINER
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OverFix::OverFixAudioProcessor();
}
#endif
