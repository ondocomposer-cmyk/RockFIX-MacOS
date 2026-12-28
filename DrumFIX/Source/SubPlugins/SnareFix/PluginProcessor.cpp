#include "PluginProcessor.h"
// #include "PluginEditor.h"

namespace SnareFix
{

SnareFixAudioProcessor::SnareFixAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    gateTightnessParam = apvts.getRawParameterValue("gate_tightness");
    gateThresholdParam = apvts.getRawParameterValue("gate_threshold");
    bodyParam          = apvts.getRawParameterValue("body");
    boxParam           = apvts.getRawParameterValue("box");
    biteParam          = apvts.getRawParameterValue("bite");
    attackParam        = apvts.getRawParameterValue("attack");
    wiresParam         = apvts.getRawParameterValue("wires");
    tapeParam          = apvts.getRawParameterValue("tape");
    punchParam         = apvts.getRawParameterValue("comp_punch");
    energyParam        = apvts.getRawParameterValue("comp_energy");
    compStyleParam     = apvts.getRawParameterValue("comp_style");
    outputGainParam    = apvts.getRawParameterValue("output_gain");
    gateBypassParam    = apvts.getRawParameterValue("gate_bypass");
    autoVolBypassParam = apvts.getRawParameterValue("auto_vol_bypass");
    eqBypassParam      = apvts.getRawParameterValue("eq_bypass");
    satBypassParam     = apvts.getRawParameterValue("sat_bypass");
    compBypassParam    = apvts.getRawParameterValue("comp_bypass");
    outputBypassParam  = apvts.getRawParameterValue("output_bypass");
    bypassParam        = apvts.getRawParameterValue("bypass");

#if !defined(DRUMFIX_CONTAINER) || (DRUMFIX_CONTAINER == 0)
    AsanovSound::InterPluginSnareBus::getInstance().registerSnareActive();
#endif
}

SnareFixAudioProcessor::~SnareFixAudioProcessor()
{
#if !defined(DRUMFIX_CONTAINER) || (DRUMFIX_CONTAINER == 0)
    AsanovSound::InterPluginSnareBus::getInstance().unregisterSnare();
#endif
}

juce::AudioProcessorValueTreeState::ParameterLayout SnareFixAudioProcessor::createParameterLayout()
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

    // 0b. Gate De-Bleed / Length: 0 to 100%
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("gate_tightness", 1), "De-Bleed / Cut Tails",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                return juce::String((int)std::round(val)) + " %";
            })));

    // 1. EQ Band 1: Body 240 Hz Boost (0.0 to +6.0 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("body", 1), "Body (240Hz)",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 3. EQ Band 2: Box 600 Hz Cut (0.0 to 6.0 dB cut amount)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("box", 1), "Box (600Hz)",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "-" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 4. EQ Band 3: Bite 2.3 kHz Boost (0.0 to +6.0 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("bite", 1), "Bite (2.3kHz)",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 5. EQ Band 4: Attack 4.0 kHz Boost (0.0 to +6.0 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("attack", 1), "Attack (4.0kHz)",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 6. EQ Band 5: Wires 10.0 kHz Boost (0.0 to +6.0 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("wires", 1), "Wires (10kHz)",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (std::abs(val) < 0.05f) return juce::String("0.0 dB");
                return "+" + juce::String(val, 1) + " dB";
            })
            .withValueFromStringFunction([](const juce::String& text) {
                return std::abs(text.getFloatValue());
            })));

    // 7. Tape Saturation: 0 to 100%
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("tape", 1), "Tape Saturation",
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

    // 9b. Compressor Style (Zero-Guesswork: 0=Open, 1=Crack, 2=Thick, 3=Smash)
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID("comp_style", 1), "Comp Style", 0, 3, 1));

    // Final Output Gain Fader (0 to 100%, 75% = 0.0 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("output_gain", 1), "Output Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 75.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
            .withStringFromValueFunction([](float val, int) {
                if (val <= 0.001f) return juce::String("-inf dB");
                float db = (val >= 75.0f) ? ((val - 75.0f) / 25.0f * 12.0f)
                                          : (-60.0f + (val / 75.0f) * 60.0f);
                if (std::abs(db) < 0.05f) return juce::String("0.0 dB");
                return (db > 0.0f ? "+" : "") + juce::String(db, 1) + " dB";
            })));

    // Bypass Toggles
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("gate_bypass", 1), "Gate Bypass", false));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("auto_vol_bypass", 1), "Auto-Volume Bypass", true));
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

void SnareFixAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    gate.prepare(sampleRate, samplesPerBlock);
    autoVolume.prepare(sampleRate, samplesPerBlock);

    juce::dsp::ProcessSpec eqSpec;
    eqSpec.sampleRate = sampleRate;
    eqSpec.maximumBlockSize = (juce::uint32)samplesPerBlock;
    eqSpec.numChannels = 2;
    equalizer.prepare(eqSpec);

    saturation.prepare(sampleRate, samplesPerBlock);
    compressor.prepare(sampleRate, samplesPerBlock);
    outputStrip.prepare(sampleRate, samplesPerBlock);

    const bool initAutoVolBypass = autoVolBypassParam && (autoVolBypassParam->load(std::memory_order_relaxed) > 0.5f);
    autoVolume.setBypassed(initAutoVolBypass);

    // Fixed latency: Gate (1.8 ms) + AutoVolume (8.0 ms) + OutputStrip (0.740 ms)
    int totalLatency = gate.getLatencySamples() + autoVolume.getLatencySamples() + outputStrip.getLatencySamples();
    setLatencySamples(totalLatency);

    waveformRingBuffer.fill(0.0f);
    inputWaveformRing.fill(0.0f);
    outputWaveformRing.fill(0.0f);
    fftRingBuffer.fill(0.0f);
}

void SnareFixAudioProcessor::releaseResources()
{
    gate.reset();
    autoVolume.reset();
    equalizer.reset();
    saturation.reset();
    compressor.reset();
    outputStrip.reset();
}

bool SnareFixAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainOutput = layouts.getMainOutputChannelSet();
    const auto& mainInput  = layouts.getMainInputChannelSet();

    if (mainOutput != juce::AudioChannelSet::mono() && mainOutput != juce::AudioChannelSet::stereo())
        return false;

    if (mainInput != mainOutput)
        return false;

    return true;
}

void SnareFixAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int totalNumSamples  = buffer.getNumSamples();
    const int totalNumChannels = buffer.getNumChannels();

    if (totalNumSamples <= 0 || totalNumChannels <= 0)
        return;

    // Capture dry input for oscilloscope
    const float* inDryL = buffer.getReadPointer(0);
    const float* inDryR = totalNumChannels > 1 ? buffer.getReadPointer(1) : inDryL;
    for (int i = 0; i < totalNumSamples; ++i)
    {
        float dryMono = 0.5f * (inDryL[i] + inDryR[i]);
        inputWaveformRing[(size_t)inputRingWritePos] = dryMono;
        inputRingWritePos = (inputRingWritePos + 1) % (int)inputWaveformRing.size();
    }

    // Master Bypass Check
    const bool masterBypass = bypassParam && (bypassParam->load(std::memory_order_relaxed) > 0.5f);
    if (masterBypass)
    {
        for (int i = 0; i < totalNumSamples; ++i)
        {
            float m = 0.5f * (inDryL[i] + inDryR[i]);
            outputWaveformRing[(size_t)outputRingWritePos] = m;
            outputRingWritePos = (outputRingWritePos + 1) % (int)outputWaveformRing.size();
            fftRingBuffer[(size_t)fftRingWritePos] = m;
            fftRingWritePos = (fftRingWritePos + 1) % (int)fftRingBuffer.size();
        }
        return;
    }

    // Temp buffers for dual visualizers
    juce::AudioBuffer<float> preModBuf(2, totalNumSamples);
    preModBuf.clear();
    for (int ch = 0; ch < std::min(totalNumChannels, 2); ++ch)
        preModBuf.copyFrom(ch, 0, buffer, ch, 0, totalNumSamples);

    // =========================================================================
    // 1. GATE / DE-BLEEDER MODULE
    // =========================================================================
    const bool gateBypass = gateBypassParam && (gateBypassParam->load(std::memory_order_relaxed) > 0.5f);
    const float gateTightness = gateTightnessParam ? gateTightnessParam->load(std::memory_order_relaxed) : 0.0f;
    const float gateThresh = gateThresholdParam ? gateThresholdParam->load(std::memory_order_relaxed) : -30.0f;
    gate.setThreshold(gateThresh);
    gate.setTightness(gateBypass ? 0.0f : (gateTightness / 100.0f));
    gate.process(buffer);

    gateBuffer.push(preModBuf.getReadPointer(0), preModBuf.getReadPointer(1),
                    buffer.getReadPointer(0), buffer.getReadPointer(totalNumChannels > 1 ? 1 : 0),
                    totalNumSamples);

    // =========================================================================
    // 2. AUTO VOLUME RMS LEVELER MODULE (АВТОГРОМКОСТЬ / LEVELER)
    // =========================================================================
    for (int ch = 0; ch < std::min(totalNumChannels, 2); ++ch)
        preModBuf.copyFrom(ch, 0, buffer, ch, 0, totalNumSamples);

    const bool autoVolBypass = autoVolBypassParam && (autoVolBypassParam->load(std::memory_order_relaxed) > 0.5f);
    autoVolume.setBypassed(autoVolBypass);
    autoVolume.process(buffer);

    autoVolBuffer.push(preModBuf.getReadPointer(0), preModBuf.getReadPointer(1),
                       buffer.getReadPointer(0), buffer.getReadPointer(totalNumChannels > 1 ? 1 : 0),
                       totalNumSamples);

    // =========================================================================
    // 3. SNARE MACRO EQUALIZER MODULE
    // =========================================================================
    const bool eqBypass = eqBypassParam && (eqBypassParam->load(std::memory_order_relaxed) > 0.5f);
    const float bodyVal   = bodyParam ? bodyParam->load(std::memory_order_relaxed) : 0.0f;
    const float boxVal    = boxParam ? boxParam->load(std::memory_order_relaxed) : 0.0f;
    const float biteVal   = biteParam ? biteParam->load(std::memory_order_relaxed) : 0.0f;
    const float attackVal = attackParam ? attackParam->load(std::memory_order_relaxed) : 0.0f;
    const float wiresVal  = wiresParam ? wiresParam->load(std::memory_order_relaxed) : 0.0f;

    equalizer.setParameters(bodyVal, -boxVal, biteVal, attackVal, wiresVal, eqBypass);
    equalizer.process(buffer);

    // =========================================================================
    // 4. ANALOG TAPE SATURATION MODULE (SUB REMOVED)
    // =========================================================================
    for (int ch = 0; ch < std::min(totalNumChannels, 2); ++ch)
        preModBuf.copyFrom(ch, 0, buffer, ch, 0, totalNumSamples);

    const bool satBypass = satBypassParam && (satBypassParam->load(std::memory_order_relaxed) > 0.5f);
    const float tapeVal = tapeParam ? tapeParam->load(std::memory_order_relaxed) : 0.0f;

    saturation.setParameters(satBypass ? 0.0f : (tapeVal / 100.0f));
    saturation.process(buffer);

    satBuffer.push(preModBuf.getReadPointer(0), preModBuf.getReadPointer(1),
                   buffer.getReadPointer(0), buffer.getReadPointer(totalNumChannels > 1 ? 1 : 0),
                   totalNumSamples);

    // =========================================================================
    // 5. VINTAGE 1176 FET SNARE COMPRESSOR MODULE
    // =========================================================================
    for (int ch = 0; ch < std::min(totalNumChannels, 2); ++ch)
        preModBuf.copyFrom(ch, 0, buffer, ch, 0, totalNumSamples);

    const bool compBypass = compBypassParam && (compBypassParam->load(std::memory_order_relaxed) > 0.5f);
    const float punchVal  = punchParam ? punchParam->load(std::memory_order_relaxed) : 0.0f;
    const float energyVal = energyParam ? energyParam->load(std::memory_order_relaxed) : 50.0f;

    const int compStyle = compStyleParam ? (int)std::round(compStyleParam->load(std::memory_order_relaxed)) : 1;
    if (compBypass)
        compressor.setParameters(0.0f, 0.5f);
    else
        compressor.setStyle(compStyle);
    compressor.process(buffer);

    compBuffer.push(preModBuf.getReadPointer(0), preModBuf.getReadPointer(1),
                    buffer.getReadPointer(0), buffer.getReadPointer(totalNumChannels > 1 ? 1 : 0),
                    totalNumSamples);

    // =========================================================================
    // 6. FINAL OUTPUT STRIP (VOL)
    // =========================================================================
    for (int ch = 0; ch < std::min(totalNumChannels, 2); ++ch)
        preModBuf.copyFrom(ch, 0, buffer, ch, 0, totalNumSamples);

    const bool outputBypass = outputBypassParam && (outputBypassParam->load(std::memory_order_relaxed) > 0.5f);
    const float outGainPct  = outputGainParam ? outputGainParam->load(std::memory_order_relaxed) : 75.0f;

    outputStrip.setBypassed(outputBypass);
    outputStrip.setOutputGainDb(outGainPct);
    outputStrip.process(buffer);

    outputBuffer.push(preModBuf.getReadPointer(0), preModBuf.getReadPointer(1),
                      buffer.getReadPointer(0), buffer.getReadPointer(totalNumChannels > 1 ? 1 : 0),
                      totalNumSamples);

    // Capture processed audio for oscilloscope and FFT spectrum
    const float* outL = buffer.getReadPointer(0);
    const float* outR = totalNumChannels > 1 ? buffer.getReadPointer(1) : outL;
    for (int i = 0; i < totalNumSamples; ++i)
    {
        float mono = 0.5f * (outL[i] + outR[i]);
        waveformRingBuffer[(size_t)ringWritePos] = mono;
        ringWritePos = (ringWritePos + 1) % (int)waveformRingBuffer.size();

        outputWaveformRing[(size_t)outputRingWritePos] = mono;
        outputRingWritePos = (outputRingWritePos + 1) % (int)outputWaveformRing.size();

        fftRingBuffer[(size_t)fftRingWritePos] = mono;
        fftRingWritePos = (fftRingWritePos + 1) % (int)fftRingBuffer.size();
    }

    // Inter-Plugin Snare Sidechain Bus Broadcast
    const float* ch0 = buffer.getReadPointer(0);
    const float* ch1 = totalNumChannels > 1 ? buffer.getReadPointer(1) : nullptr;

    float blockPeak = 0.0f;
    bool hitDetected = false;

    for (int s = 0; s < totalNumSamples; ++s)
    {
        float monoS = ch1 ? 0.5f * (ch0[s] + ch1[s]) : ch0[s];
        float absS = std::abs(monoS);
        if (absS > blockPeak)
            blockPeak = absS;

        // Transient Onset Detection (threshold -36 dBFS = 0.01585f, with holdoff)
        if (absS > 0.01585f && snareOnsetHoldoff <= 0 && (absS > snarePrevEnvelope * 1.35f || snarePrevEnvelope < 0.005f))
        {
            hitDetected = true;
            snareOnsetHoldoff = snareMinHoldoffSamples;
        }
        else if (snareOnsetHoldoff > 0)
        {
            snareOnsetHoldoff--;
        }
        snarePrevEnvelope = snarePrevEnvelope * 0.992f + absS * 0.008f;
    }

    if (sidechainScratchBuffer.getNumSamples() < totalNumSamples || sidechainScratchBuffer.getNumChannels() < 1)
        sidechainScratchBuffer.setSize(1, totalNumSamples, false, false, true);

    float* monoDest = sidechainScratchBuffer.getWritePointer(0);
    for (int s = 0; s < totalNumSamples; ++s)
        monoDest[s] = ch1 ? 0.5f * (ch0[s] + ch1[s]) : ch0[s];

    AsanovSound::InterPluginSnareBus::getInstance().pushSnareAudioBlock(monoDest, totalNumSamples, hitDetected, blockPeak);

    if (hitDetected)
    {
        // Velocity mapping: -36 dBFS (0.01585f) to 0 dBFS (1.0f) mapped to 0.0 .. 1.0
        float peakDb = juce::Decibels::gainToDecibels(blockPeak + 1e-6f);
        float normVel = juce::jlimit(0.0f, 1.0f, (peakDb + 36.0f) / 36.0f);
        AsanovSound::InterPluginSnareHitBus::getInstance().registerSnareHit(normVel);
    }
}

juce::AudioProcessorEditor* SnareFixAudioProcessor::createEditor() { return nullptr; }

void SnareFixAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    // Sync persistence properties
    state.setProperty("currentAudioFilePath", currentAudioFilePath, nullptr);
    state.setProperty("lastAudioFilePath", currentAudioFilePath, nullptr);
    const bool analysisLoaded = isAnalysisLoaded || autoVolume.hasAnalysis();
    state.setProperty("isAnalysisLoaded", analysisLoaded, nullptr);
    state.setProperty("analysisLoaded", analysisLoaded, nullptr);
    state.setProperty("targetPeakDb", autoVolume.getAnalyzedTargetPeak(), nullptr);
    state.setProperty("medianPeakDb", autoVolume.getAnalyzedMedianPeak(), nullptr);
    state.setProperty("minPeakDb", autoVolume.getAnalyzedMinPeak(), nullptr);
    state.setProperty("maxPeakDb", autoVolume.getAnalyzedMaxPeak(), nullptr);
    state.setProperty("sourceName", autoVolume.getAnalyzedSourceName(), nullptr);
    state.setProperty("calculatedGainDb", calculatedGainDb, nullptr);

    // Save persistent hits cache into session XML
    juce::ValueTree hitsNode("PERSISTENT_HITS_CACHE");
    auto hits = autoVolume.getTimelineHits();
    for (const auto& hit : hits)
    {
        juce::ValueTree item("HIT");
        item.setProperty("pos", (juce::int64)hit.samplePos, nullptr);
        item.setProperty("p", hit.energyDb, nullptr);
        item.setProperty("d", hit.deltaGainDb, nullptr);
        hitsNode.appendChild(item, nullptr);
    }
    state.appendChild(hitsNode, nullptr);

    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void SnareFixAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto loadedState = juce::ValueTree::fromXml(*xmlState);
        apvts.replaceState(loadedState);

        juce::String filePath = loadedState.getProperty("currentAudioFilePath", loadedState.getProperty("lastAudioFilePath", ""));
        bool hasAnalysis = loadedState.getProperty("isAnalysisLoaded", loadedState.getProperty("analysisLoaded", false));
        float targetPeak = loadedState.getProperty("targetPeakDb", -14.0f);
        float medianPeak = loadedState.getProperty("medianPeakDb", -14.0f);
        float minPeak = loadedState.getProperty("minPeakDb", -24.0f);
        float maxPeak = loadedState.getProperty("maxPeakDb", -8.0f);
        juce::String srcName = loadedState.getProperty("sourceName", "");
        calculatedGainDb = loadedState.getProperty("calculatedGainDb", 0.0f);

        std::vector<SnareFix::HitEvent> restoredHits;
        auto hitsNode = loadedState.getChildWithName("PERSISTENT_HITS_CACHE");
        if (hitsNode.isValid())
        {
            restoredHits.reserve((size_t)hitsNode.getNumChildren());
            for (int i = 0; i < hitsNode.getNumChildren(); ++i)
            {
                auto item = hitsNode.getChild(i);
                SnareFix::HitEvent h;
                h.samplePos = (int64_t)item.getProperty("pos", (juce::int64)0);
                h.energyDb = (float)item.getProperty("p", 0.0f);
                h.deltaGainDb = (float)item.getProperty("d", 0.0f);
                restoredHits.push_back(h);
            }
        }

        currentAudioFilePath = filePath;
        isAnalysisLoaded = hasAnalysis && (!restoredHits.empty() || filePath.isNotEmpty());
        isRestoredFromProject = isAnalysisLoaded;

        autoVolume.restoreAnalysisState(filePath, srcName, isAnalysisLoaded,
                                        targetPeak, medianPeak, minPeak, maxPeak,
                                        std::move(restoredHits));
        const bool autoVolBypass = autoVolBypassParam && (autoVolBypassParam->load(std::memory_order_relaxed) > 0.5f);
        autoVolume.setBypassed(autoVolBypass);
    }
}

} // namespace SnareFix

#ifndef DRUMFIX_CONTAINER
// Plugin instantiation entrypoint
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SnareFix::SnareFixAudioProcessor();
}

#if JucePlugin_Enable_ARA
const ARA::ARAFactory* JUCE_CALLTYPE createARAFactory()
{
    return juce::ARADocumentControllerSpecialisation::createARAFactory<SnareFix::SnareFixDocumentController>();
}
#endif
#endif

