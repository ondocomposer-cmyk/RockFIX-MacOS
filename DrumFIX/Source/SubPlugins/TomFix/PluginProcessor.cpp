#include "PluginProcessor.h"
#include "Common/Localization.h"
// #include "PluginEditor.h"

namespace TomFix
{

TomFixAudioProcessor::TomFixAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input",   juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    gateTightnessParam = apvts.getRawParameterValue("gate_tightness");
    gateThresholdParam = apvts.getRawParameterValue("gate_threshold");
    gateTuneParam      = apvts.getRawParameterValue("gate_tune");
    limiterModeParam   = apvts.getRawParameterValue("limiter_mode");
    bodyParam          = apvts.getRawParameterValue("body");
    mudCutParam        = apvts.getRawParameterValue("mud_cut");
    attackParam        = apvts.getRawParameterValue("attack");
    clickParam         = apvts.getRawParameterValue("click");
    satDriveParam      = apvts.getRawParameterValue("sat_drive");
    punchParam         = apvts.getRawParameterValue("comp_punch");
    energyParam        = apvts.getRawParameterValue("comp_energy");
    compStyleParam     = apvts.getRawParameterValue("comp_style");
    outputGainParam    = apvts.getRawParameterValue("output_gain");
    panModeParam       = apvts.getRawParameterValue("pan_mode");

    gateBypassParam    = apvts.getRawParameterValue("gate_bypass");
    limiterBypassParam = apvts.getRawParameterValue("limiter_bypass");
    eqBypassParam      = apvts.getRawParameterValue("eq_bypass");
    satBypassParam     = apvts.getRawParameterValue("sat_bypass");
    compBypassParam    = apvts.getRawParameterValue("comp_bypass");
    outputBypassParam  = apvts.getRawParameterValue("output_bypass");
    bypassParam        = apvts.getRawParameterValue("bypass");

    instanceId = (uint64_t)juce::Random::getSystemRandom().nextInt64();
}

juce::AudioProcessorValueTreeState::ParameterLayout TomFixAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // 0. Gate Threshold: -60.0 to 0.0 dB
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("gate_threshold", 1), "Gate Threshold",
        juce::NormalisableRange<float>(-60.0f, 0.0f, 0.5f), -30.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                return juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 1. Gate Tightness: 0 to 100%
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("gate_tightness", 1), "Gate Tightness",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                if (val <= 0.05f) return juce::String("OFF (Bypass)");
                return juce::String((int)std::round(val)) + " %";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 2. Gate Detector Resonance Tune: 70 to 250 Hz
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("gate_tune", 1), "Gate Resonance (70-250Hz)",
        juce::NormalisableRange<float>(70.0f, 250.0f, 1.0f, 0.7f), 120.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " Hz";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 3. Final Limiter Mode: 0 = Smooth, 1 = Hard, 2 = Off
    juce::StringArray limModeChoices {
        juce::String::fromUTF8(u8"SMOOTH / Мягкий"),
        juce::String::fromUTF8(u8"HARD / Жесткий"),
        juce::String::fromUTF8(u8"OFF / Выкл")
    };
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("limiter_mode", 1), "Limiter Mode", limModeChoices, 2));

    // 4. Equalizer Body: 100 Hz Peak, 0 to +6 dB
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("body", 1), "Body (100Hz)",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 5. Equalizer Mud Cut: narrow notch at 400 Hz, 0 to 6 dB cut (0 to -6 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("mud_cut", 1), "Mud Cut (400Hz)",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "-" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 6. Equalizer Attack: 4.5 kHz Peak, 0 to +6 dB
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("attack", 1), "Attack (4.5kHz)",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 7. Equalizer Click: 8.0 kHz Peak/Shelf, 0 to +6 dB
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("click", 1), "Click (8.0kHz)",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 8. Console Saturation Drive: 0 to 100% (Neve/API style, <550Hz clean)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("sat_drive", 1), "Console Drive",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // 9. FET Compressor Punch (0 to 6 dB GR): 0 to 100%
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("comp_punch", 1), "Punch (Compression)",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // 10. FET Compressor Energy (Release 350 ms down to 35 ms): 0 to 100%
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("comp_energy", 1), "Energy (Release)",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // 10b. Compressor Style (Zero-Guesswork: 0=Natural, 1=Punchy, 2=Thunder, 3=Tight)
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID("comp_style", 1), "Comp Style", 0, 3, 1));

    // 11. Output Volume: 0 to 100% (75% = 0 dB unity, 100% = +12 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("output_gain", 1), "Output Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 75.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                if (val <= 0.5f) return juce::String("0 % (MUTE)");
                if (std::abs(val - 75.0f) < 0.5f) return juce::String("0.0 dB (75%)");
                if (val > 75.0f)
                {
                    float db = (val - 75.0f) / 25.0f * 12.0f;
                    return "+" + juce::String(db, 1) + " dB";
                }
                float norm = val / 75.0f;
                float db = 40.0f * std::log10(std::max(0.001f, norm));
                return juce::String(db, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 12. Tom Panning Selector:
    juce::StringArray panChoices {
        "Stereo Track (No Auto-Pan)",
        AsanovSound::Localization::tr(u8"Малый том / High Tom (45% R)", "High Tom (45% R)"),
        AsanovSound::Localization::tr(u8"Средний том / Mid Tom (15% R)", "Mid Tom (15% R)"),
        AsanovSound::Localization::tr(u8"Напольный том 1 / Floor Tom 1 (25% L)", "Floor Tom 1 (25% L)"),
        AsanovSound::Localization::tr(u8"Напольный том 2 / Floor Tom 2 (60% L)", "Floor Tom 2 (60% L)")
    };
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("pan_mode", 1), "Tom Pan Position", panChoices, 0));

    // Bypass Parameters
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("gate_bypass", 1), "Gate Bypass", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("limiter_bypass", 1), "Limiter Bypass", true));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("eq_bypass", 1), "EQ Bypass", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("sat_bypass", 1), "Saturation Bypass", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("comp_bypass", 1), "Compressor Bypass", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("output_bypass", 1), "Output Bypass", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("bypass", 1), "Master Bypass", false));

    return { params.begin(), params.end() };
}

void TomFixAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    spec.maximumBlockSize = (juce::uint32)std::max(1, samplesPerBlock);
    spec.numChannels = (juce::uint32)std::max(1, getTotalNumOutputChannels());

    gate.prepare(spec.sampleRate, samplesPerBlock);
    finalLimiter.prepare(spec.sampleRate, samplesPerBlock);
    eq.prepare(spec);
    saturation.prepare(spec.sampleRate, samplesPerBlock);
    compressor.prepare(spec.sampleRate, samplesPerBlock);
    outputStrip.prepare(spec.sampleRate, samplesPerBlock);

    const bool initLimBypass = limiterBypassParam && (limiterBypassParam->load(std::memory_order_relaxed) > 0.5f);
    const int initLimModeIdx = limiterModeParam ? (int)std::round(limiterModeParam->load(std::memory_order_relaxed)) : 2;
    auto initLimMode = initLimBypass ? FinalLimiterDSP::Mode::Off
        : (initLimModeIdx == 0 ? FinalLimiterDSP::Mode::Smooth
        : (initLimModeIdx == 1 ? FinalLimiterDSP::Mode::Hard : FinalLimiterDSP::Mode::Off));
    finalLimiter.setBypassed(initLimBypass || initLimMode == FinalLimiterDSP::Mode::Off);
    finalLimiter.setMode(initLimMode);

    // Fixed latency: Gate (1.5 ms) + FinalLimiter (1.5 ms) + OutputStrip (0.740 ms)
    setLatencySamples(gate.getLatencySamples() + finalLimiter.getLatencySamples() + outputStrip.getLatencySamples());

    scratchBuffer.setSize(std::max(2, (int)spec.numChannels), std::max(1, samplesPerBlock));
}

void TomFixAudioProcessor::releaseResources()
{
    gate.reset();
    finalLimiter.reset();
    eq.reset();
    saturation.reset();
    compressor.reset();
    outputStrip.reset();
}

void TomFixAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels <= 0)
        return;

    // Mono In -> Stereo Out handling:
    // If the DAW gives a mono input inside a stereo buffer (or host opened 1 in, 2 out),
    // copy channel 0 into channel 1 so all modules process stereo and OutputStrip can pan!
    if (getMainBusNumInputChannels() == 1 && numChannels > 1)
    {
        buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
    }

    bool masterBypass = bypassParam ? (bypassParam->load(std::memory_order_relaxed) > 0.5f) : false;
    if (masterBypass)
        return;

    float tightness     = gateTightnessParam ? gateTightnessParam->load(std::memory_order_relaxed) : 0.0f;
    float gateTune      = gateTuneParam      ? gateTuneParam->load(std::memory_order_relaxed) : 120.0f;
    float gateThresh    = gateThresholdParam ? gateThresholdParam->load(std::memory_order_relaxed) : -30.0f;
    int limModeIdx      = limiterModeParam   ? (int)std::round(limiterModeParam->load(std::memory_order_relaxed)) : 0;
    float body          = bodyParam          ? bodyParam->load(std::memory_order_relaxed) : 0.0f;
    float mudCut        = mudCutParam        ? -mudCutParam->load(std::memory_order_relaxed) : 0.0f;
    float attack        = attackParam        ? attackParam->load(std::memory_order_relaxed) : 0.0f;
    float click         = clickParam         ? clickParam->load(std::memory_order_relaxed) : 0.0f;
    float satDriveVal   = satDriveParam      ? satDriveParam->load(std::memory_order_relaxed) : 0.0f;
    float punchVal      = punchParam         ? punchParam->load(std::memory_order_relaxed) : 0.0f;
    float energyVal     = energyParam        ? energyParam->load(std::memory_order_relaxed) : 50.0f;
    float outputGainVal = outputGainParam    ? outputGainParam->load(std::memory_order_relaxed) : 75.0f;

    bool gateBypass     = masterBypass || (gateBypassParam    && gateBypassParam->load(std::memory_order_relaxed) > 0.5f);
    bool limiterBypass  = masterBypass || (limiterBypassParam && limiterBypassParam->load(std::memory_order_relaxed) > 0.5f);
    auto targetLimMode  = limiterBypass ? FinalLimiterDSP::Mode::Off
        : (limModeIdx == 0 ? FinalLimiterDSP::Mode::Smooth
        : (limModeIdx == 1 ? FinalLimiterDSP::Mode::Hard : FinalLimiterDSP::Mode::Off));
    if (finalLimiter.getMode() != targetLimMode)
        finalLimiter.setMode(targetLimMode);
    finalLimiter.setBypassed(limiterBypass || targetLimMode == FinalLimiterDSP::Mode::Off);
    bool eqBypass       = masterBypass || (eqBypassParam      && eqBypassParam->load(std::memory_order_relaxed) > 0.5f);
    bool satBypass      = masterBypass || (satBypassParam     && satBypassParam->load(std::memory_order_relaxed) > 0.5f);
    bool compBypass     = masterBypass || (compBypassParam    && compBypassParam->load(std::memory_order_relaxed) > 0.5f);
    bool outputBypass   = masterBypass || (outputBypassParam  && outputBypassParam->load(std::memory_order_relaxed) > 0.5f);

    if (scratchBuffer.getNumSamples() < numSamples || scratchBuffer.getNumChannels() < numChannels)
        scratchBuffer.setSize(std::max(2, numChannels), numSamples, false, false, true);

    // 1. Gate processing (De-Bleed / Cut Tails with 70-250 Hz detector & 250-700 ms release)
    for (int ch = 0; ch < numChannels; ++ch)
        scratchBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

    gate.setDetectorFreq(gateTune);
    gate.setThreshold(gateThresh);
    gate.setTightness(gateBypass ? 0.0f : tightness * 0.01f);
    gate.process(buffer);

    gateVisualizerBuffer.push(
        scratchBuffer.getReadPointer(0),
        numChannels > 1 ? scratchBuffer.getReadPointer(1) : nullptr,
        buffer.getReadPointer(0),
        numChannels > 1 ? buffer.getReadPointer(1) : nullptr,
        numSamples);

    // 2. Final Smart Limiter processing (Leveling + True-Peak Limiter)
    for (int ch = 0; ch < numChannels; ++ch)
        scratchBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

    finalLimiter.process(buffer);

    finalLimiterVisualizerBuffer.push(
        scratchBuffer.getReadPointer(0),
        numChannels > 1 ? scratchBuffer.getReadPointer(1) : nullptr,
        buffer.getReadPointer(0),
        numChannels > 1 ? buffer.getReadPointer(1) : nullptr,
        numSamples);

    // Feed FFT Visualizer buffer
    {
        size_t w = visualizerWritePos.load(std::memory_order_relaxed);
        const float* l = buffer.getReadPointer(0);
        const float* r = numChannels > 1 ? buffer.getReadPointer(1) : l;
        for (int i = 0; i < numSamples; ++i)
        {
            visualizerFifo[(w + (size_t)i) % VisualizerBufferSize] = 0.5f * (l[i] + r[i]);
        }
        visualizerWritePos.store((w + (size_t)numSamples) % VisualizerBufferSize, std::memory_order_release);
    }

    // 3. Equalizer processing (Cleaned and leveled tom into EQ)
    eq.setParameters(body, mudCut, attack, click, eqBypass);
    eq.process(buffer);

    // 4. Console Saturation processing (Neve/API style, <550 Hz clean)
    if (!satBypass)
    {
        for (int ch = 0; ch < numChannels; ++ch)
            scratchBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

        saturation.setParameters(satDriveVal * 0.01f);
        saturation.process(buffer);

        satVisualizerBuffer.push(
            scratchBuffer.getReadPointer(0),
            numChannels > 1 ? scratchBuffer.getReadPointer(1) : nullptr,
            buffer.getReadPointer(0),
            numChannels > 1 ? buffer.getReadPointer(1) : nullptr,
            numSamples);
    }

    // 5. Compressor processing (FET Punch & Energy, 15ms attack, 90Hz HPF)
    if (!compBypass)
    {
        for (int ch = 0; ch < numChannels; ++ch)
            scratchBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

        int compStyle = compStyleParam ? (int)std::round(compStyleParam->load(std::memory_order_relaxed)) : 1;
        compressor.setStyle(compStyle);
        compressor.process(buffer);

        compVisualizerBuffer.push(
            scratchBuffer.getReadPointer(0),
            numChannels > 1 ? scratchBuffer.getReadPointer(1) : nullptr,
            buffer.getReadPointer(0),
            numChannels > 1 ? buffer.getReadPointer(1) : nullptr,
            numSamples);
    }

    // 6. Master Output Strip processing (Volume, Pan & -1.0 dBFS safety ceiling)
    for (int ch = 0; ch < numChannels; ++ch)
        scratchBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

    int panModeIdx = panModeParam ? (int)std::round(panModeParam->load(std::memory_order_relaxed)) : 0;
    outputStrip.setPanMode(static_cast<TomPanMode>(std::clamp(panModeIdx, 0, 4)));
    outputStrip.setBypassed(outputBypass);
    outputStrip.setOutputGainPercent(outputGainVal);
    outputStrip.process(buffer);

    outputVisualizerBuffer.push(
        scratchBuffer.getReadPointer(0),
        numChannels > 1 ? scratchBuffer.getReadPointer(1) : nullptr,
        buffer.getReadPointer(0),
        numChannels > 1 ? buffer.getReadPointer(1) : nullptr,
        numSamples);
}

void TomFixAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    state.setProperty("currentAudioFilePath", currentAudioFilePath, nullptr);
    state.setProperty("limiterMode", (int)finalLimiter.getMode(), nullptr);
    state.setProperty("analyzedPeakMin", finalLimiter.getAnalyzedPeakMin(), nullptr);
    state.setProperty("analyzedPeakAvg", finalLimiter.getAnalyzedPeakAvg(), nullptr);
    state.setProperty("analyzedPeakMax", finalLimiter.getAnalyzedPeakMax(), nullptr);
    state.setProperty("analyzedSmoothGain", finalLimiter.getSmoothGainDb(), nullptr);
    state.setProperty("analyzedHardGain", finalLimiter.getHardGainDb(), nullptr);
    state.setProperty("totalHitsRecorded", finalLimiter.getTotalHitsRecorded(), nullptr);
    state.setProperty("sourceName", finalLimiter.getAnalyzedSourceName(), nullptr);
    state.setProperty("tomSyncEnabled", tomSyncEnabled.load(std::memory_order_relaxed), nullptr);

    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void TomFixAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto loadedState = juce::ValueTree::fromXml(*xmlState);
        apvts.replaceState(loadedState);

        juce::String filePath = loadedState.getProperty("currentAudioFilePath", "");
        int modeVal = loadedState.getProperty("limiterMode", (int)finalLimiter.getMode());
        float pMin = loadedState.getProperty("analyzedPeakMin", -30.0f);
        float pAvg = loadedState.getProperty("analyzedPeakAvg", -18.0f);
        float pMax = loadedState.getProperty("analyzedPeakMax", -6.0f);
        float sGain = loadedState.getProperty("analyzedSmoothGain", 6.0f);
        float hGain = loadedState.getProperty("analyzedHardGain", 10.0f);
        int totalHits = loadedState.getProperty("totalHitsRecorded", 0);
        juce::String srcName = loadedState.getProperty("sourceName", "");

        currentAudioFilePath = filePath;
        if (loadedState.hasProperty("tomSyncEnabled"))
            tomSyncEnabled.store((bool)loadedState.getProperty("tomSyncEnabled"), std::memory_order_relaxed);

        finalLimiter.restoreAnalysisState(srcName, totalHits > 0 || filePath.isNotEmpty(),
                                          pMin, pAvg, pMax, sGain, hGain, totalHits);

        const bool limBypass = limiterBypassParam && (limiterBypassParam->load(std::memory_order_relaxed) > 0.5f);
        const int limModeIdx = limiterModeParam ? (int)std::round(limiterModeParam->load(std::memory_order_relaxed)) : modeVal;
        auto m = limBypass ? FinalLimiterDSP::Mode::Off
            : (limModeIdx == 0 ? FinalLimiterDSP::Mode::Smooth
            : (limModeIdx == 1 ? FinalLimiterDSP::Mode::Hard : FinalLimiterDSP::Mode::Off));
        finalLimiter.setBypassed(limBypass || m == FinalLimiterDSP::Mode::Off);
        finalLimiter.setMode(m);
    }
}

juce::AudioProcessorEditor* TomFixAudioProcessor::createEditor() { return nullptr; }

} // namespace TomFix

#ifndef DRUMFIX_CONTAINER
// JUCE Entry Point
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TomFix::TomFixAudioProcessor();
}
#endif
