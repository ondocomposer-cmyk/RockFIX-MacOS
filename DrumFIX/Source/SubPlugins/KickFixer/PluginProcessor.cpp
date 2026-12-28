#include "PluginProcessor.h"
// #include "PluginEditor.h"

namespace KickFixer
{

KickFixerAudioProcessor::KickFixerAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    gateTightnessParam    = apvts.getRawParameterValue("gate_tightness");
    gateThresholdParam    = apvts.getRawParameterValue("gate_threshold");
    limiterModeParam      = apvts.getRawParameterValue("limiter_mode");
    limiterBypassParam    = apvts.getRawParameterValue("limiter_bypass");
    finalLimiterGainParam = apvts.getRawParameterValue("final_limiter_gain");
    bodyParam             = apvts.getRawParameterValue("body");
    mudParam              = apvts.getRawParameterValue("mud");
    plasticParam          = apvts.getRawParameterValue("plastic");
    attackParam           = apvts.getRawParameterValue("attack");
    clickParam            = apvts.getRawParameterValue("click");
    tapeParam             = apvts.getRawParameterValue("tape");
    subParam              = apvts.getRawParameterValue("sub");
    punchParam            = apvts.getRawParameterValue("comp_punch");
    energyParam           = apvts.getRawParameterValue("comp_energy");
    compStyleParam        = apvts.getRawParameterValue("comp_style");
    outputGainParam       = apvts.getRawParameterValue("output_gain");
    gateBypassParam       = apvts.getRawParameterValue("gate_bypass");
    eqBypassParam         = apvts.getRawParameterValue("eq_bypass");
    satBypassParam        = apvts.getRawParameterValue("sat_bypass");
    compBypassParam       = apvts.getRawParameterValue("comp_bypass");
    outputBypassParam     = apvts.getRawParameterValue("output_bypass");
    bypassParam           = apvts.getRawParameterValue("bypass");

}

KickFixerAudioProcessor::~KickFixerAudioProcessor() = default;

juce::AudioProcessorValueTreeState::ParameterLayout KickFixerAudioProcessor::createParameterLayout()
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

    // 0b. Gate De-Bleed / Tail Cut: 0 to 100%
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("gate_tightness", 1), "De-Bleed / Cut Tails",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // 1. Body: 60 Hz Peak, range 0 to +3 dB (boost)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("body", 1), "Body (60Hz)",
        juce::NormalisableRange<float>(0.0f, 3.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 2. Mud: 250 Hz Peak Cut, range 0 to 6 dB (cut amount)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("mud", 1), "Mud (250Hz)",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "-" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 3. Plastic: 800 Hz Peak Cut, range 0 to 6 dB (cut amount)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("plastic", 1), "Plastic (800Hz)",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "-" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 4. Attack: 3.5 kHz Peak, range 0 to +6 dB (boost)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("attack", 1), "Attack (3.5kHz)",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 5. Click: 8.0 kHz Shelf, range 0 to +6 dB (boost)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("click", 1), "Click (8kHz)",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 6. Tape Saturation Drive: 0 to 100%
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("tape", 1), "Tape Saturation",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // 7. Sub Energy Generator: 0 to 100%
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("sub", 1), "Sub Generator",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // 8. FET Compressor Punch (0 to 6 dB GR): 0 to 100%
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("comp_punch", 1), "Punch (Compression)",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // 9. FET Compressor Energy (Release 250 ms to 25 ms): 0 to 100%
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("comp_energy", 1), "Energy (Release)",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 50.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // 9b. Compressor Style (Zero-Guesswork: 0=Natural, 1=Punchy, 2=Fat, 3=Smash)
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID("comp_style", 1), "Comp Style", 0, 3, 1));

    // 10. Master Brickwall Limiter Mode & Gain
    juce::StringArray limModeChoices {
        juce::String::fromUTF8(u8"SMOOTH / Мягкий"),
        juce::String::fromUTF8(u8"HARD / Жесткий"),
        juce::String::fromUTF8(u8"OFF / Выкл")
    };
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("limiter_mode", 1), "Limiter Mode", limModeChoices, 2));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("final_limiter_gain", 1), "Master Limiter Gain",
        juce::NormalisableRange<float>(0.0f, 60.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 11. Final Output Strip Volume: 0.0 to 100.0% (75% = 0.0 dB unity, 100% = +12.0 dB)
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

void KickFixerAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    spec.maximumBlockSize = (juce::uint32)std::max(1, samplesPerBlock);
    spec.numChannels = (juce::uint32)std::max(1, getTotalNumOutputChannels());

    gate.prepare(spec.sampleRate, samplesPerBlock);
    dsp.prepare(spec);
    saturation.prepare(spec.sampleRate, samplesPerBlock);
    compressor.prepare(spec.sampleRate, samplesPerBlock);
    finalLimiter.prepare(spec.sampleRate, samplesPerBlock);
    outputStrip.prepare(spec.sampleRate, samplesPerBlock);

    const bool initLimBypass = limiterBypassParam && (limiterBypassParam->load(std::memory_order_relaxed) > 0.5f);
    const int initLimModeIdx = limiterModeParam ? (int)std::round(limiterModeParam->load(std::memory_order_relaxed)) : 2;
    auto initLimMode = initLimBypass ? FinalLimiterDSP::Mode::Off
        : (initLimModeIdx == 0 ? FinalLimiterDSP::Mode::Smooth
        : (initLimModeIdx == 1 ? FinalLimiterDSP::Mode::Hard : FinalLimiterDSP::Mode::Off));
    finalLimiter.setBypassed(initLimBypass || initLimMode == FinalLimiterDSP::Mode::Off);
    finalLimiter.setMode(initLimMode);

    // Fixed latency: Gate (1.5 ms) + FinalLimiter (0.740 ms) + OutputStrip (0.740 ms)
    setLatencySamples(gate.getLatencySamples() + finalLimiter.getLatencySamples() + outputStrip.getLatencySamples());

    scratchBuffer.setSize(std::max(1, (int)spec.numChannels), std::max(1, samplesPerBlock));

    kickMinHoldoffSamples = (int)std::max(1, (int)std::round(0.045 * spec.sampleRate));
    kickPrevEnvelope = 0.0f;
    kickOnsetHoldoff = 0;
}

void KickFixerAudioProcessor::releaseResources()
{
    gate.reset();
    dsp.reset();
    saturation.reset();
    compressor.reset();
    finalLimiter.reset();
    outputStrip.reset();

    kickPrevEnvelope = 0.0f;
    kickOnsetHoldoff = 0;
}

void KickFixerAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels <= 0)
        return;

    bool masterBypass = bypassParam ? (bypassParam->load(std::memory_order_relaxed) > 0.5f) : false;
    if (masterBypass)
        return;

    float tightness     = gateTightnessParam ? gateTightnessParam->load(std::memory_order_relaxed) : 0.0f;
    float gateThresh    = gateThresholdParam ? gateThresholdParam->load(std::memory_order_relaxed) : -30.0f;
    float body          = bodyParam          ? bodyParam->load(std::memory_order_relaxed) : 0.0f;
    float mud           = mudParam           ? -mudParam->load(std::memory_order_relaxed) : 0.0f;
    float plastic       = plasticParam       ? -plasticParam->load(std::memory_order_relaxed) : 0.0f;
    float attack        = attackParam        ? attackParam->load(std::memory_order_relaxed) : 0.0f;
    float click         = clickParam         ? clickParam->load(std::memory_order_relaxed) : 0.0f;
    float tapeVal       = tapeParam          ? tapeParam->load(std::memory_order_relaxed) : 0.0f;
    float subVal        = subParam           ? subParam->load(std::memory_order_relaxed) : 0.0f;
    float punchVal      = punchParam         ? punchParam->load(std::memory_order_relaxed) : 0.0f;
    float energyVal     = energyParam        ? energyParam->load(std::memory_order_relaxed) : 50.0f;
    float outputGainVal = outputGainParam    ? outputGainParam->load(std::memory_order_relaxed) : 75.0f;

    bool gateBypass     = masterBypass || (gateBypassParam    && gateBypassParam->load(std::memory_order_relaxed) > 0.5f);
    bool limiterBypass  = masterBypass || (limiterBypassParam && limiterBypassParam->load(std::memory_order_relaxed) > 0.5f);
    int limModeIdx      = limiterModeParam ? (int)std::round(limiterModeParam->load(std::memory_order_relaxed)) : 2;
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
        scratchBuffer.setSize(numChannels, numSamples, false, false, true);

    // 1. Gate processing (De-Bleed / Cut Tails)
    gate.setThreshold(gateThresh);
    gate.setTightness(gateBypass ? 0.0f : tightness * 0.01f);
    gate.process(buffer);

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

    // 3. Equalizer processing (Cleaned and leveled kick into EQ)
    dsp.setParameters(body, mud, plastic, attack, click, eqBypass);
    dsp.process(buffer);

    // 4. Saturation processing (Tape Warmth & Sub Synthesis)
    if (!satBypass)
    {
        for (int ch = 0; ch < numChannels; ++ch)
            scratchBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

        saturation.setParameters(tapeVal * 0.01f, subVal * 0.01f);
        saturation.process(buffer);

        satVisualizerBuffer.push(
            scratchBuffer.getReadPointer(0),
            numChannels > 1 ? scratchBuffer.getReadPointer(1) : nullptr,
            buffer.getReadPointer(0),
            numChannels > 1 ? buffer.getReadPointer(1) : nullptr,
            numSamples);
    }

    // 5. Compressor processing (FET Punch & Energy)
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

    // 6. Output Strip processing (Volume & Output Safety)
    if (!outputBypass)
    {
        for (int ch = 0; ch < numChannels; ++ch)
            scratchBuffer.copyFrom(ch, 0, buffer, ch, 0, numSamples);

        outputStrip.setOutputGainDb(outputGainVal);
        outputStrip.process(buffer);

        outputVisualizerBuffer.push(
            scratchBuffer.getReadPointer(0),
            numChannels > 1 ? scratchBuffer.getReadPointer(1) : nullptr,
            buffer.getReadPointer(0),
            numChannels > 1 ? buffer.getReadPointer(1) : nullptr,
            numSamples);
    }

    // 7. Final Master Output Safety Soft-Clipper (-2.5 dBFS knee to -1.0 dBFS ceiling: 0.8912509f)
    constexpr float masterCeiling = 0.8912509f;
    constexpr float masterKnee    = 0.7498942f;
    constexpr float masterRange   = masterCeiling - masterKnee;
    for (int ch = 0; ch < numChannels; ++ch)
    {
        float* chData = buffer.getWritePointer(ch);
        for (int s = 0; s < numSamples; ++s)
        {
            float x = chData[s];
            if (!std::isfinite(x)) { chData[s] = 0.0f; continue; }
            float ax = std::abs(x);
            if (ax > masterKnee)
            {
                float c = masterKnee + masterRange * std::tanh((ax - masterKnee) / masterRange);
                chData[s] = std::copysign(std::min(masterCeiling, c), x);
            }
        }
    }

    // 8. Push final audio to visualizer ring buffer
    pushVisualizerSamples(buffer.getArrayOfReadPointers(), buffer.getNumChannels(), buffer.getNumSamples());

    // 9. Inter-Plugin Sidechain Bus Push (KickFix -> BassFix)
    const float* ch0 = buffer.getReadPointer(0);
    const float* ch1 = numChannels > 1 ? buffer.getReadPointer(1) : nullptr;

    float blockPeak = 0.0f;
    bool hitDetected = false;

    for (int s = 0; s < numSamples; ++s)
    {
        float monoS = ch1 ? 0.5f * (ch0[s] + ch1[s]) : ch0[s];
        float absS = std::abs(monoS);
        if (absS > blockPeak)
            blockPeak = absS;

        // Transient Onset Detection (threshold -30 dBFS = 0.03162f, with holdoff)
        if (absS > 0.03162f && kickOnsetHoldoff <= 0 && (absS > kickPrevEnvelope * 1.5f || kickPrevEnvelope < 0.008f))
        {
            hitDetected = true;
            kickOnsetHoldoff = kickMinHoldoffSamples;
        }
        else if (kickOnsetHoldoff > 0)
        {
            kickOnsetHoldoff--;
        }
        kickPrevEnvelope = kickPrevEnvelope * 0.992f + absS * 0.008f;
    }

    if (scratchBuffer.getNumSamples() < numSamples || scratchBuffer.getNumChannels() < 1)
        scratchBuffer.setSize(1, numSamples, false, false, true);

    float* monoDest = scratchBuffer.getWritePointer(0);
    for (int s = 0; s < numSamples; ++s)
        monoDest[s] = ch1 ? 0.5f * (ch0[s] + ch1[s]) : ch0[s];

    AsanovSound::InterPluginKickBus::getInstance().pushKickAudioBlock(monoDest, numSamples, hitDetected, blockPeak);
}

juce::AudioProcessorEditor* KickFixerAudioProcessor::createEditor() { return nullptr; }

void KickFixerAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    state.setProperty("currentAudioFilePath", currentAudioFilePath, nullptr);
    state.setProperty("lastAudioFilePath", currentAudioFilePath, nullptr);
    state.setProperty("limiterMode", (int)finalLimiter.getMode(), nullptr);
    state.setProperty("analyzedPeakMin", finalLimiter.getAnalyzedPeakMin(), nullptr);
    state.setProperty("analyzedPeakAvg", finalLimiter.getAnalyzedPeakAvg(), nullptr);
    state.setProperty("analyzedPeakMax", finalLimiter.getAnalyzedPeakMax(), nullptr);
    state.setProperty("analyzedSmoothGain", finalLimiter.getSmoothGainDb(), nullptr);
    state.setProperty("analyzedHardGain", finalLimiter.getHardGainDb(), nullptr);
    state.setProperty("totalHitsRecorded", finalLimiter.getTotalHitsRecorded(), nullptr);
    state.setProperty("sourceName", finalLimiter.getAnalyzedSourceName(), nullptr);

    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void KickFixerAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto loadedState = juce::ValueTree::fromXml(*xmlState);
        apvts.replaceState(loadedState);

        juce::String filePath = loadedState.getProperty("currentAudioFilePath", loadedState.getProperty("lastAudioFilePath", ""));
        currentAudioFilePath = filePath;

        int savedMode = loadedState.getProperty("limiterMode", 2);
        bool hasLimModeParam = false;
        if (loadedState.hasProperty("limiterMode"))
        {
            if (auto* pMode = apvts.getParameter("limiter_mode"))
            {
                // If XML came from old version without limiter_mode param, apply saved property
                if (!loadedState.getChildWithProperty("id", "limiter_mode").isValid())
                    pMode->setValueNotifyingHost(pMode->convertTo0to1((float)juce::jlimit(0, 2, savedMode)));
                hasLimModeParam = true;
            }
        }
        juce::ignoreUnused(hasLimModeParam);

        float pMin = loadedState.getProperty("analyzedPeakMin", -30.0f);
        float pAvg = loadedState.getProperty("analyzedPeakAvg", -18.0f);
        float pMax = loadedState.getProperty("analyzedPeakMax", -6.0f);
        float sGain = loadedState.getProperty("analyzedSmoothGain", 6.0f);
        float hGain = loadedState.getProperty("analyzedHardGain", 12.0f);
        int totalHits = loadedState.getProperty("totalHitsRecorded", 0);
        juce::String srcName = loadedState.getProperty("sourceName", "");

        finalLimiter.restoreAnalysisState(srcName, totalHits > 0 || filePath.isNotEmpty(), pMin, pAvg, pMax, sGain, hGain, totalHits);

        const bool limBypass = limiterBypassParam && (limiterBypassParam->load(std::memory_order_relaxed) > 0.5f);
        const int limModeIdx = limiterModeParam ? (int)std::round(limiterModeParam->load(std::memory_order_relaxed)) : savedMode;
        auto m = limBypass ? FinalLimiterDSP::Mode::Off
            : (limModeIdx == 0 ? FinalLimiterDSP::Mode::Smooth
            : (limModeIdx == 1 ? FinalLimiterDSP::Mode::Hard : FinalLimiterDSP::Mode::Off));
        finalLimiter.setBypassed(limBypass || m == FinalLimiterDSP::Mode::Off);
        finalLimiter.setMode(m);
    }
}

} // namespace KickFixer

#ifndef DRUMFIX_CONTAINER
// JUCE Plugin Entry Point
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new KickFixer::KickFixerAudioProcessor();
}
#endif
