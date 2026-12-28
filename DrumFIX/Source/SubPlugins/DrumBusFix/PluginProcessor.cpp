#include "PluginProcessor.h"
// #include "PluginEditor.h"
#include "Common/SnapshotBalanceManager.h"

namespace DrumBusFix
{

DrumBusFixAudioProcessor::DrumBusFixAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    , apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    bypassParam = apvts.getRawParameterValue("bypass");
    outputGainParam = apvts.getRawParameterValue("output_gain");

    postGainPeakL.store(0.0f, std::memory_order_relaxed);
    postGainPeakR.store(0.0f, std::memory_order_relaxed);

    for (size_t i = 0; i < (size_t)visualizerWaveformSize; ++i)
        visWaveformBuffer[i].store(0.0f, std::memory_order_relaxed);
}

DrumBusFixAudioProcessor::~DrumBusFixAudioProcessor()
{
}

juce::AudioProcessorValueTreeState::ParameterLayout DrumBusFixAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // Master Bypass (Accessible via host automation)
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "bypass", 1 },
        "Bypass",
        false
    ));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "limiter_bypass", 1 },
        "Limiter Bypass",
        true
    ));

    // Master Output Volume: 0% to 100% (75% = 0.0 dB unity, 100% = +12.0 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "output_gain", 1 },
        "Output Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f),
        75.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float val, int) {
                if (val <= 0.5f) return juce::String("0 % (MUTE)");
                if (std::abs(val - 75.0f) < 0.5f) return juce::String("0.0 dB (75%)");
                float db = (val < 75.0f) ? (-60.0f * (1.0f - val / 75.0f)) : (+12.0f * (val - 75.0f) / 25.0f);
                return (db >= 0.0f ? "+" : "") + juce::String(db, 1) + " dB";
            })
    ));

    return { params.begin(), params.end() };
}

void DrumBusFixAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    dsp.prepare(sampleRate, samplesPerBlock);
    postGainPeakL.store(0.0f, std::memory_order_relaxed);
    postGainPeakR.store(0.0f, std::memory_order_relaxed);
}

void DrumBusFixAudioProcessor::releaseResources()
{
    dsp.reset();
}

void DrumBusFixAudioProcessor::reset()
{
    dsp.reset();
    postGainPeakL.store(0.0f, std::memory_order_relaxed);
    postGainPeakR.store(0.0f, std::memory_order_relaxed);
}

void DrumBusFixAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    if (numChannels < 2 || numSamples == 0) return;

    const bool isBypassed = (bypassParam != nullptr) && (bypassParam->load(std::memory_order_relaxed) > 0.5f);

    // Master Output Volume Gain (applied BEFORE final 2x oversampled Soft-Clipper)
    float outGainPct = (outputGainParam != nullptr) ? outputGainParam->load(std::memory_order_relaxed) : 75.0f;
    float outDb = (outGainPct < 75.0f) ? (-60.0f * (1.0f - outGainPct / 75.0f)) : (+12.0f * (outGainPct - 75.0f) / 25.0f);
    float linGain = (outGainPct <= 0.5f) ? 0.0f : juce::Decibels::decibelsToGain(outDb);

    // Hardcoded studio DSP processing + Output Gain + Final Soft-Clipper (-1.0 dBFS)
    dsp.processBlock(buffer, isBypassed, linGain);

    // Track post-gain output peak for Master Output Card
    float pL = buffer.getMagnitude(0, 0, numSamples);
    float pR = buffer.getNumChannels() > 1 ? buffer.getMagnitude(1, 0, numSamples) : pL;
    if (std::isnan(pL) || std::isinf(pL)) pL = 0.0f;
    if (std::isnan(pR) || std::isinf(pR)) pR = 0.0f;
    auto updateP = [](std::atomic<float>& target, float newPeak) {
        float current = target.load(std::memory_order_relaxed);
        if (std::isnan(current) || std::isinf(current)) current = 0.0f;
        if (newPeak > current)
            target.store(newPeak, std::memory_order_relaxed);
        else
            target.store(current * 0.92f, std::memory_order_relaxed);
    };
    updateP(postGainPeakL, pL);
    updateP(postGainPeakR, pR);

    // Populate visualizer waveform buffer (L+R mono average)
    const float* readL = buffer.getReadPointer(0);
    const float* readR = buffer.getNumChannels() > 1 ? buffer.getReadPointer(1) : readL;

    for (int i = 0; i < numSamples; ++i)
    {
        float monoVal = (readL[i] + readR[i]) * 0.5f;
        visWaveformBuffer[visWaveformWritePos].store(monoVal, std::memory_order_relaxed);
        visWaveformWritePos = (visWaveformWritePos + 1) % visualizerWaveformSize;
    }

    bool isPlaying = false;
    if (auto* ph = getPlayHead())
    {
        if (auto posOpt = ph->getPosition())
        {
            isPlaying = posOpt->getIsPlaying();
        }
    }
    if (!isPlaying && (pL > 0.001f || pR > 0.001f))
        isPlaying = true;

    AsanovSound::SnapshotBalanceManager::getInstance().advanceAudioBlock(numSamples, getSampleRate(), isPlaying);
}

juce::AudioProcessorEditor* DrumBusFixAudioProcessor::createEditor() { return nullptr; }

void DrumBusFixAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void DrumBusFixAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
    }
}

} // namespace DrumBusFix

#ifndef DRUMFIX_CONTAINER
// JUCE Plugin Export Factory
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DrumBusFix::DrumBusFixAudioProcessor();
}
#endif
