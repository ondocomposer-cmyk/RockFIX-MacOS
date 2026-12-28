#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

class GuitarFixAudioProcessor;

namespace AsanovSound
{

enum class KitPresetId : int
{
    Default = 0,
    ModernRock = 1,
    PunchyMetal = 2,
    VintageWarm = 3,
    StudioTight = 4,
    Custom = 5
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
