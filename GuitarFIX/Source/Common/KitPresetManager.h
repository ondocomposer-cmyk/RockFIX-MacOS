#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

class GuitarFixAudioProcessor;

namespace AsanovSound
{

enum class KitPresetId : int
{
    StudioTight = 0,
    ModernRock = 1,
    PunchyMetal = 2,
    PopPunk = 3,
    VintageWarm = 4,
    AcousticBallad = 5,
    Custom = 6
};

class KitPresetManager
{
public:
    static inline void setParamNormalized(juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, float value)
    {
        if (auto* param = apvts.getParameter(paramId))
        {
            float norm = param->convertTo0to1(value);
            param->setValueNotifyingHost(norm);
        }
    }

    // =========================================================================
    // BASS GUITAR PRESETS
    // =========================================================================
    static void applyBassPreset(GuitarFixAudioProcessor* proc, KitPresetId preset);
};

} // namespace AsanovSound
