#include "PluginProcessor.h"
// #include "PluginEditor.h"

namespace RoomFix
{

RoomFixAudioProcessor::RoomFixAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true))
    , apvts(*this, nullptr, "Parameters", createParameterLayout())
{
    compStyleParam    = apvts.getRawParameterValue("comp_style");
    panWidthParam     = apvts.getRawParameterValue("panWidth");
    sourceParam       = apvts.getRawParameterValue("source");
    roomSizeParam     = apvts.getRawParameterValue("roomSize");
    stereoSpreadParam = apvts.getRawParameterValue("stereoSpread");
    modeParam         = apvts.getRawParameterValue("mode");
    crushParam        = apvts.getRawParameterValue("crush");
    levelParam        = apvts.getRawParameterValue("level");
    chorusSwellParam  = apvts.getRawParameterValue("chorusSwell");
    bypassParam       = apvts.getRawParameterValue("bypass");

    eqHpfParam   = apvts.getRawParameterValue("eqHpf");
    eqBell1Param = apvts.getRawParameterValue("eqBell1");
    eqBell2Param = apvts.getRawParameterValue("eqBell2");
    eqBell3Param = apvts.getRawParameterValue("eqBell3");
    eqBell4Param = apvts.getRawParameterValue("eqBell4");
    eqBell5Param = apvts.getRawParameterValue("eqBell5");
    eqLpfParam   = apvts.getRawParameterValue("eqLpf");
}

juce::AudioProcessorValueTreeState::ParameterLayout RoomFixAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // 1. PAN / WIDTH: 0 = MONO CENTER, 1 = STEREO ROOM (Default 1 = STEREO ROOM, always enabled)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "panWidth", 1 },
        "Pan / Width",
        juce::StringArray { "MONO CENTER", "STEREO ROOM" },
        1
    ));

    // 2. SOURCE: 0 = REAL MIC, 1 = GENERATE ROOM (Default 0 = REAL MIC, active by default)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "source", 1 },
        "Source Mode",
        juce::StringArray { "REAL MIC", "GENERATE ROOM" },
        0
    ));

    // 3. ROOM SIZE / SPACE: 20.0 to 55.0 ms (Default 35.0 ms)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "roomSize", 1 },
        "Room Size / Space",
        juce::NormalisableRange<float>(20.0f, 55.0f, 0.1f),
        35.0f,
        juce::AudioParameterFloatAttributes().withLabel("ms")
    ));

    // 4. STEREO SPREAD: 0.0% to 100.0% (Default 100.0%)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "stereoSpread", 1 },
        "Stereo Spread",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f),
        100.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
    ));

    // 3. COMPRESSION STYLE: 0 = NATURAL (2:1), 1 = CALM GLUE (4:1), 2 = HEAVY SMASH (16:1)
    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID { "comp_style", 1 },
        "Compression Style",
        0, 2, 1
    ));

    // 3b. COMPRESSION MODE: 0 = HEAVY SMASH (16:1), 1 = CALM GLUE (4:1), 2 = OFF (ВЫКЛЮЧЕНО)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { "mode", 1 },
        "Compression Mode",
        juce::StringArray { "HEAVY SMASH", "CALM GLUE", "OFF" },
        2 // Default is OFF (2) as requested!
    ));

    // 4. CRUSH / DRIVE: 0% to 100% (default 0.0%)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "crush", 1 },
        "Crush / Drive",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
    ));

    // 5. LEVEL: -60.0 dB to +6.0 dB (-inf at minimum, default 0.0 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "level", 1 },
        "Output Level",
        juce::NormalisableRange<float>(-60.0f, 6.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
    ));

    // 6. CHORUS SWELL: Unused
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { "chorusSwell", 1 },
        "Chorus Swell (+3dB)",
        false
    ));

    // 7. BYPASS: Master Bypass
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

    // 8. 7-Band Studio EQ Parameters:
    // Band 1: HPF (Fixed in DSP at 80 Hz, hidden from UI)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "eqHpf", 1 },
        "Low Cut HPF",
        juce::NormalisableRange<float>(20.0f, 180.0f, 1.0f),
        80.0f,
        juce::AudioParameterFloatAttributes().withLabel("Hz")
    ));

    // Band 2: 100 Hz Kick Weight 0 dB .. +6 dB (Default 0.0 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "eqBell1", 1 },
        "Kick Weight 100Hz",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
    ));

    // Band 3: 300 Hz Mud Cut 0 dB .. 6 dB (Default 0.0 dB Cut)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "eqBell2", 1 },
        "Mud Cut 300Hz",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
    ));

    // Band 4: 700 Hz Box Dip 0 dB .. 6 dB (Default 0.0 dB Cut)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "eqBell3", 1 },
        "Box Dip 700Hz",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
    ));

    // Band 5: 1.1 kHz Kit Core 0 dB .. +6 dB (Default 0.0 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "eqBell4", 1 },
        "Kit Core 1.1kHz",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
    ));

    // Band 6: 5.0 kHz Crack / Energy 0 dB .. +6 dB (Default 0.0 dB)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "eqBell5", 1 },
        "Crack Energy 5kHz",
        juce::NormalisableRange<float>(0.0f, 6.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel("dB")
    ));

    // Band 7: LPF High Cut (Fixed in DSP at 10.5 kHz, hidden from UI)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID { "eqLpf", 1 },
        "High Cut LPF",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f),
        53.4f,
        juce::AudioParameterFloatAttributes().withLabel("%")
    ));

    return { params.begin(), params.end() };
}

void RoomFixAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    dsp.prepare(sampleRate, samplesPerBlock);
}

void RoomFixAudioProcessor::releaseResources()
{
    dsp.reset();
}

void RoomFixAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int sourceMode   = (sourceParam != nullptr)       ? (int)std::round(sourceParam->load(std::memory_order_relaxed))   : 0;
    const float roomSizeMs = (roomSizeParam != nullptr)     ? roomSizeParam->load(std::memory_order_relaxed)                 : 35.0f;
    const float spreadVal  = (stereoSpreadParam != nullptr) ? stereoSpreadParam->load(std::memory_order_relaxed)             : 100.0f;

    const int compStyle    = (compStyleParam != nullptr)     ? (int)std::round(compStyleParam->load(std::memory_order_relaxed)) : 1;
    dsp.setCompStyle(compStyle);

    const int compMode     = (modeParam != nullptr)         ? (int)std::round(modeParam->load(std::memory_order_relaxed))     : 2;
    const float crushVal   = (crushParam != nullptr)        ? (crushParam->load(std::memory_order_relaxed) * 0.01f)            : 0.0f;
    const float levelDb    = (levelParam != nullptr)        ? levelParam->load(std::memory_order_relaxed)                     : 0.0f;
    const bool swell       = false; // Chorus swell removed
    const bool bypass      = isBypassed();

    int64_t samplePos = -1;
    if (auto* playHead = getPlayHead())
    {
        if (auto posOpt = playHead->getPosition())
        {
            if (posOpt->getTimeInSamples().hasValue())
                samplePos = *posOpt->getTimeInSamples();
        }
    }

    const float eqB1       = (eqBell1Param != nullptr) ? eqBell1Param->load(std::memory_order_relaxed) : 0.0f;
    const float eqB2Cut    = (eqBell2Param != nullptr) ? eqBell2Param->load(std::memory_order_relaxed) : 0.0f;
    const float eqB3Cut    = (eqBell3Param != nullptr) ? eqBell3Param->load(std::memory_order_relaxed) : 0.0f;
    const float eqB4       = (eqBell4Param != nullptr) ? eqBell4Param->load(std::memory_order_relaxed) : 0.0f;
    const float eqB5       = (eqBell5Param != nullptr) ? eqBell5Param->load(std::memory_order_relaxed) : 0.0f;
    const float hpfHz      = (eqHpfParam != nullptr)   ? eqHpfParam->load(std::memory_order_relaxed)   : 80.0f;
    const float lpfVal     = (eqLpfParam != nullptr)   ? eqLpfParam->load(std::memory_order_relaxed)   : 53.4f;
    const float lpfHz      = 18000.0f - (lpfVal * 0.01f) * 14000.0f;

    dsp.processBlock(buffer, sourceMode, roomSizeMs, spreadVal, samplePos,
                     compMode, crushVal, levelDb, swell, bypass,
                     eqB1, -eqB2Cut, -eqB3Cut, eqB4, eqB5,
                     hpfHz, lpfHz);
}

juce::AudioProcessorEditor* RoomFixAudioProcessor::createEditor() { return nullptr; }

void RoomFixAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("currentAudioFilePath", currentAudioFilePath, nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RoomFixAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto loadedState = juce::ValueTree::fromXml(*xmlState);
        apvts.replaceState(loadedState);
        currentAudioFilePath = loadedState.getProperty("currentAudioFilePath", "");
    }
}

} // namespace RoomFix

#ifndef DRUMFIX_CONTAINER
// Export factory function for JUCE
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RoomFix::RoomFixAudioProcessor();
}
#endif
