#include "PluginProcessor.h"
// #include "PluginEditor.h"

namespace HatFix
{

HatFixAudioProcessor::HatFixAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input",   juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    limiterModeParam   = apvts.getRawParameterValue("limiter_mode");
    limiterLevelParam  = apvts.getRawParameterValue("limiter_level");
    lowCutFreqParam    = apvts.getRawParameterValue("low_cut_freq");
    cutKickParam       = apvts.getRawParameterValue("cut_kick");
    cutSnareParam      = apvts.getRawParameterValue("cut_snare");
    eqBodyParam        = apvts.getRawParameterValue("eq_body");
    eqClickParam       = apvts.getRawParameterValue("eq_click");
    eqRingParam        = apvts.getRawParameterValue("eq_ring");
    eqOpenDynParam     = apvts.getRawParameterValue("eq_open_dyn");
    stickSoftParam     = apvts.getRawParameterValue("stick_soft");
    ringTamerParam     = apvts.getRawParameterValue("ring_tamer");
    brightGainParam    = apvts.getRawParameterValue("bright_gain");
    compFaderParam     = apvts.getRawParameterValue("comp_fader");
    compStyleParam     = apvts.getRawParameterValue("comp_style");
    outputGainParam    = apvts.getRawParameterValue("output_gain");

    limiterBypassParam = apvts.getRawParameterValue("limiter_bypass");
    eqBypassParam      = apvts.getRawParameterValue("eq_bypass");
    compBypassParam    = apvts.getRawParameterValue("comp_bypass");
    outputBypassParam  = apvts.getRawParameterValue("output_bypass");
    bypassParam        = apvts.getRawParameterValue("bypass");
}

juce::AudioProcessorValueTreeState::ParameterLayout HatFixAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // 1. Final Limiter Mode: 0 = Smooth, 1 = Hard, 2 = Off
    juce::StringArray limModeChoices {
        juce::String::fromUTF8(u8"SMOOTH / Мягкий"),
        juce::String::fromUTF8(u8"HARD / Жесткий"),
        juce::String::fromUTF8(u8"OFF / Выкл")
    };
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("limiter_mode", 1), "Limiter Mode", limModeChoices, 2));

    // 1b. Limiter Level / Gain (0 to 100%)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("limiter_level", 1), "Level / Gain",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 2. Cut Kick (< 350 Hz) and Cut Snare (220 Hz Notch)
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("cut_kick", 1), "Cut Kick (< 350 Hz)", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("cut_snare", 1), "Cut Snare (220 Hz Notch)", false));

    // 2a. Equalizer Low Cut: sweepable from 50 to 700 Hz (bottom = 50 Hz neutral, top = 700 Hz cut)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("low_cut_freq", 1), "Low Cut (50-700Hz)",
        juce::NormalisableRange<float>(50.0f, 700.0f, 1.0f, 0.7f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " Hz";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 2b. Equalizer Body: 0% to 100% (bottom = 0 dB neutral, top = -6.0 dB boxiness cut)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("eq_body", 1), "Body Cut (900 Hz)",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                float db = -(val * 0.01f) * 6.0f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return juce::String(db, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 2c. Equalizer Click (Legacy parameter kept for APVTS compatibility)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("eq_click", 1), "Stick Click (1.3 kHz)",
        juce::NormalisableRange<float>(-6.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return (val > 0.0f ? "+" : "") + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 2d. Equalizer Ring Notch: 0% to 100% (bottom = 0 dB neutral, top = -6.0 dB ring cut)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("eq_ring", 1), "Ring Notch (4kHz)",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                float db = -(val * 0.01f) * 6.0f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return juce::String(db, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 2e. Equalizer Open Hat Dynamic EQ: 0% to 100% (bottom = 0% neutral, top = 100% max dynamic taming)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("eq_open_dyn", 1), "Open Hat Dyn-EQ",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 2f. Stick Soft (Transient Shaper: 0..100% -> 0..-3.5 dB stick click attenuation)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("stick_soft", 1), "Stick Soft",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 2g. Ring Tamer (Dynamic 5.5 kHz De-Esser Q=1.2: 0..100% -> 0..-5.0 dB cut)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("ring_tamer", 1), "Ring Tamer (5.5 kHz)",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 3. Equalizer 12 kHz Air: 0% to 100% (bottom = 0 dB neutral, top = +6.0 dB brilliance boost)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("bright_gain", 1), "12 kHz Air (High Shelf)",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                float db = (val * 0.01f) * 6.0f;
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(db, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 4. Softube-Style FET Compressor Single Fader: 0 to 100% (Sweet spot 3-6 dB GR at 50-70%)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("comp_fader", 1), "FET Compression",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // 4b. Compressor Style (Zero-Guesswork: 0=Smooth, 1=Crisp, 2=Locked)
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID("comp_style", 1), "Comp Style", 0, 2, 1));

    // 5. Output Gain: 0 to 100% (75% = 0.0 dB unity)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("output_gain", 1), "Output Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 75.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                if (val <= 0.5f) return juce::String("-inf dB");
                if (std::abs(val - 75.0f) < 0.6f) return juce::String("0.0 dB (Unity)");
                if (val < 75.0f) {
                    float norm = val / 75.0f;
                    float db = 40.0f * std::log10(std::max(0.001f, norm));
                    return juce::String(db, 1) + " dB";
                }
                float db = (val - 75.0f) / 25.0f * 12.0f;
                return "+" + juce::String(db, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return text.getFloatValue();
            })));

    // Bypasses
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("limiter_bypass", 1), "Limiter Bypass", true));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("eq_bypass", 1), "EQ Bypass", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("comp_bypass", 1), "Compressor Bypass", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("output_bypass", 1), "Output Bypass", false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("bypass", 1), "Master Bypass", false));

    return { params.begin(), params.end() };
}

void HatFixAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    spec.maximumBlockSize = (juce::uint32)std::max(1, samplesPerBlock);
    spec.numChannels = (juce::uint32)std::max(1, getTotalNumOutputChannels());

    finalLimiter.prepare(spec.sampleRate, samplesPerBlock);
    const bool initLimBypass = limiterBypassParam && (limiterBypassParam->load(std::memory_order_relaxed) > 0.5f);
    const int initLimModeIdx = limiterModeParam ? (int)std::round(limiterModeParam->load(std::memory_order_relaxed)) : 2;
    auto initLimMode = initLimBypass ? FinalLimiterDSP::Mode::Off
        : (initLimModeIdx == 0 ? FinalLimiterDSP::Mode::Smooth
        : (initLimModeIdx == 1 ? FinalLimiterDSP::Mode::Hard : FinalLimiterDSP::Mode::Off));
    finalLimiter.setBypassed(initLimBypass || initLimMode == FinalLimiterDSP::Mode::Off);
    finalLimiter.setMode(initLimMode);
    eq.prepare(spec);
    compressor.prepare(spec.sampleRate, samplesPerBlock);
    outputStrip.prepare(spec.sampleRate, samplesPerBlock);

    // Fixed latency: OutputStrip lookahead (0.740 ms)
    setLatencySamples(outputStrip.getLatencySamples());

    scratchBuffer.setSize(std::max(2, (int)spec.numChannels), std::max(1, samplesPerBlock));
}

void HatFixAudioProcessor::releaseResources()
{
    finalLimiter.reset();
    eq.reset();
    compressor.reset();
    outputStrip.reset();
}

void HatFixAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels <= 0)
        return;

    // Mono In -> Stereo Out handling:
    // If the DAW gives a mono input inside a stereo buffer (or host opened 1 in, 2 out),
    // copy channel 0 into channel 1 so all modules process stereo and 52% R pan functions correctly!
    if (getMainBusNumInputChannels() == 1 && numChannels > 1)
    {
        buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
    }

    bool masterBypass = bypassParam ? (bypassParam->load(std::memory_order_relaxed) > 0.5f) : false;
    if (masterBypass)
        return;

    int limModeIdx      = limiterModeParam ? (int)std::round(limiterModeParam->load(std::memory_order_relaxed)) : 0;
    float limLevelVal   = limiterLevelParam ? limiterLevelParam->load(std::memory_order_relaxed) : 50.0f;
    bool cutKickVal     = cutKickParam     ? (cutKickParam->load(std::memory_order_relaxed) > 0.5f) : false;
    bool cutSnareVal    = cutSnareParam    ? (cutSnareParam->load(std::memory_order_relaxed) > 0.5f) : false;
    float bodyVal       = eqBodyParam      ? eqBodyParam->load(std::memory_order_relaxed) : 0.0f;
    float clickVal      = eqClickParam     ? eqClickParam->load(std::memory_order_relaxed) : 0.0f;
    float ringVal       = eqRingParam      ? eqRingParam->load(std::memory_order_relaxed) : 0.0f;
    float openDynVal    = eqOpenDynParam   ? eqOpenDynParam->load(std::memory_order_relaxed) : 50.0f;
    float stickSoftVal  = stickSoftParam   ? stickSoftParam->load(std::memory_order_relaxed) : 0.0f;
    float ringTamerVal  = ringTamerParam   ? ringTamerParam->load(std::memory_order_relaxed) : 0.0f;
    float brightVal     = brightGainParam  ? brightGainParam->load(std::memory_order_relaxed) : 0.0f;
    float compVal       = compFaderParam   ? compFaderParam->load(std::memory_order_relaxed) : 0.0f;
    float outputGainVal = outputGainParam  ? outputGainParam->load(std::memory_order_relaxed) : 75.0f;

    const bool limBypass = limiterBypassParam && (limiterBypassParam->load(std::memory_order_relaxed) > 0.5f);
    auto targetLimMode   = limBypass ? FinalLimiterDSP::Mode::Off
        : (limModeIdx == 0 ? FinalLimiterDSP::Mode::Smooth
        : (limModeIdx == 1 ? FinalLimiterDSP::Mode::Hard : FinalLimiterDSP::Mode::Off));
    if (finalLimiter.getMode() != targetLimMode)
        finalLimiter.setMode(targetLimMode);
    finalLimiter.setBypassed(limBypass || targetLimMode == FinalLimiterDSP::Mode::Off);
    finalLimiter.setLevelPercent(limLevelVal);

    bool eqBypass       = masterBypass || (eqBypassParam      && eqBypassParam->load(std::memory_order_relaxed) > 0.5f);
    bool compBypass     = masterBypass || (compBypassParam    && compBypassParam->load(std::memory_order_relaxed) > 0.5f);
    bool outputBypass   = masterBypass || (outputBypassParam  && outputBypassParam->load(std::memory_order_relaxed) > 0.5f);

    if (scratchBuffer.getNumSamples() < numSamples || scratchBuffer.getNumChannels() < numChannels)
        scratchBuffer.setSize(std::max(2, numChannels), numSamples, false, false, true);

    // Track input peak meter
    float inPeak = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        inPeak = std::max(inPeak, buffer.getMagnitude(ch, 0, numSamples));
    float currentInPeak = inputPeakMeter.load(std::memory_order_relaxed);
    inputPeakMeter.store(currentInPeak * 0.85f + inPeak * 0.15f, std::memory_order_relaxed);

    // 1. Final Limiter / Hi-Hat Leveling Chain
    for (int ch = 0; ch < numChannels; ++ch)
        scratchBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

    finalLimiter.process(buffer);

    limiterVisualizerBuffer.push(
        scratchBuffer.getReadPointer(0),
        numChannels > 1 ? scratchBuffer.getReadPointer(1) : nullptr,
        buffer.getReadPointer(0),
        numChannels > 1 ? buffer.getReadPointer(1) : nullptr,
        numSamples);

    // 2. Equalizer processing (Cut Kick 350 Hz, Cut Snare 220 Hz, Low Cut 50-700 Hz, Body 900 Hz, Ring 4 kHz, Open Dyn 6 kHz, Stick Soft, 5.5 kHz Ring Tamer, Air 12 kHz, High Cut 17 kHz)
    float lowCutVal  = lowCutFreqParam ? lowCutFreqParam->load(std::memory_order_relaxed) : 50.0f;
    float bodyCutDb  = -std::clamp(bodyVal * 0.01f, 0.0f, 1.0f) * 6.0f;
    float ringCutDb  = -std::clamp(ringVal * 0.01f, 0.0f, 1.0f) * 6.0f;
    float openDynPct = std::clamp(openDynVal, 0.0f, 100.0f);
    float stickSoft  = std::clamp(stickSoftVal, 0.0f, 100.0f);
    float ringTamer  = std::clamp(ringTamerVal, 0.0f, 100.0f);
    float airBoostDb = std::clamp(brightVal * 0.01f, 0.0f, 1.0f) * 6.0f;

    eq.setParameters(cutKickVal, cutSnareVal, lowCutVal, bodyCutDb, ringCutDb, openDynPct, airBoostDb, eqBypass, stickSoft, ringTamer);
    eq.process(buffer);

    // Push audio sample into EQ FFT buffer for live spectrum analyzer
    for (int i = 0; i < numSamples; ++i)
    {
        float s = buffer.getSample(0, i);
        if (numChannels > 1) s = 0.5f * (s + buffer.getSample(1, i));
        pushEqFftSample(s);
    }

    // 3. Compressor processing (Softube-Style Fast FET Compressor 1176 character)
    for (int ch = 0; ch < numChannels; ++ch)
        scratchBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

    int compStyle = compStyleParam ? (int)std::round(compStyleParam->load(std::memory_order_relaxed)) : 1;
    if (compBypass)
        compressor.setParameters(0.0f, true);
    else
        compressor.setStyle(compStyle);
    compressor.process(buffer);

    compVisualizerBuffer.push(
        scratchBuffer.getReadPointer(0),
        numChannels > 1 ? scratchBuffer.getReadPointer(1) : nullptr,
        buffer.getReadPointer(0),
        numChannels > 1 ? buffer.getReadPointer(1) : nullptr,
        numSamples);

    // 4. Output Strip processing (Output Volume, permanent 52% Right Panning, -1.0 dBFS safety ceiling)
    outputStrip.setOutputGainPercent(outputGainVal);
    outputStrip.setBypassed(outputBypass);
    outputStrip.process(buffer);

    outputVisualizerBuffer.push(
        buffer.getReadPointer(0),
        numChannels > 1 ? buffer.getReadPointer(1) : nullptr,
        buffer.getReadPointer(0),
        numChannels > 1 ? buffer.getReadPointer(1) : nullptr,
        numSamples);

    // Track output peak meters
    float outPeakL = buffer.getMagnitude(0, 0, numSamples);
    float outPeakR = numChannels > 1 ? buffer.getMagnitude(1, 0, numSamples) : outPeakL;
    float currentL = outputPeakMeterL.load(std::memory_order_relaxed);
    float currentR = outputPeakMeterR.load(std::memory_order_relaxed);
    outputPeakMeterL.store(currentL * 0.85f + outPeakL * 0.15f, std::memory_order_relaxed);
    outputPeakMeterR.store(currentR * 0.85f + outPeakR * 0.15f, std::memory_order_relaxed);

    float outPeak = std::max(outPeakL, outPeakR);
    float currentOutPeak = outputPeakMeter.load(std::memory_order_relaxed);
    outputPeakMeter.store(currentOutPeak * 0.85f + outPeak * 0.15f, std::memory_order_relaxed);
}

void HatFixAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("currentAudioFilePath", currentAudioFilePath, nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void HatFixAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState.get() != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto loadedState = juce::ValueTree::fromXml(*xmlState);
        apvts.replaceState(loadedState);

        currentAudioFilePath = loadedState.getProperty("currentAudioFilePath", "");
        const bool limBypass = limiterBypassParam && (limiterBypassParam->load(std::memory_order_relaxed) > 0.5f);
        const int limModeIdx = limiterModeParam ? (int)std::round(limiterModeParam->load(std::memory_order_relaxed)) : 2;
        auto m = limBypass ? FinalLimiterDSP::Mode::Off
            : (limModeIdx == 0 ? FinalLimiterDSP::Mode::Smooth
            : (limModeIdx == 1 ? FinalLimiterDSP::Mode::Hard : FinalLimiterDSP::Mode::Off));
        finalLimiter.setBypassed(limBypass || m == FinalLimiterDSP::Mode::Off);
        finalLimiter.setMode(m);
    }
}

juce::AudioProcessorEditor* HatFixAudioProcessor::createEditor() { return nullptr; }

} // namespace HatFix

#ifndef DRUMFIX_CONTAINER
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HatFix::HatFixAudioProcessor();
}
#endif
