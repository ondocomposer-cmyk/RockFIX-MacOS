#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_core/juce_core.h>

#include "SubPlugins/KickFixer/PluginProcessor.h"
#include "SubPlugins/SnareFix/PluginProcessor.h"
#include "SubPlugins/HatFix/PluginProcessor.h"
#include "SubPlugins/OverFix/PluginProcessor.h"
#include "SubPlugins/RoomFix/PluginProcessor.h"
#include "SubPlugins/TomFix/PluginProcessor.h"
#include "SubPlugins/DrumBusFix/PluginProcessor.h"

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
    // KICK DRUM
    // =========================================================================
    static void applyKickPreset(KickFixer::KickFixerAudioProcessor* proc, KitPresetId preset)
    {
        if (proc == nullptr || preset == KitPresetId::Custom) return;
        auto& ap = proc->getAPVTS();

        if (preset == KitPresetId::ModernRock)
        {
            setParamNormalized(ap, "body", 2.5f);
            setParamNormalized(ap, "mud", 3.0f);
            setParamNormalized(ap, "plastic", 1.5f);
            setParamNormalized(ap, "attack", 3.0f);
            setParamNormalized(ap, "click", 1.5f);
            setParamNormalized(ap, "tape", 35.0f);
            setParamNormalized(ap, "sub", 25.0f);
            setParamNormalized(ap, "comp_punch", 55.0f);
            setParamNormalized(ap, "comp_energy", 50.0f);
            setParamNormalized(ap, "comp_style", 1.0f);
        }
        else if (preset == KitPresetId::PunchyMetal)
        {
            setParamNormalized(ap, "body", 1.0f);
            setParamNormalized(ap, "mud", 6.0f); // Max 6 dB scoop @ 250 Hz
            setParamNormalized(ap, "plastic", 4.0f);
            setParamNormalized(ap, "attack", 4.0f);
            setParamNormalized(ap, "click", 5.0f); // Aggressive 8 kHz click
            setParamNormalized(ap, "tape", 20.0f);
            setParamNormalized(ap, "sub", 0.0f);
            setParamNormalized(ap, "comp_punch", 75.0f);
            setParamNormalized(ap, "comp_energy", 85.0f); // Fast release ~35 ms
            setParamNormalized(ap, "comp_style", 3.0f);
        }
        else if (preset == KitPresetId::VintageWarm)
        {
            setParamNormalized(ap, "body", 1.5f);
            setParamNormalized(ap, "mud", 0.0f);
            setParamNormalized(ap, "plastic", 0.0f);
            setParamNormalized(ap, "attack", 0.0f);
            setParamNormalized(ap, "click", 0.0f);
            setParamNormalized(ap, "tape", 60.0f); // Heavy analog tape warmth
            setParamNormalized(ap, "sub", 0.0f);
            setParamNormalized(ap, "comp_punch", 25.0f);
            setParamNormalized(ap, "comp_energy", 10.0f); // Slow release ~220 ms
            setParamNormalized(ap, "comp_style", 0.0f);
        }
        else if (preset == KitPresetId::StudioTight)
        {
            setParamNormalized(ap, "body", 1.0f);
            setParamNormalized(ap, "mud", 2.0f);
            setParamNormalized(ap, "plastic", 2.0f);
            setParamNormalized(ap, "attack", 2.0f);
            setParamNormalized(ap, "click", 2.0f);
            setParamNormalized(ap, "tape", 15.0f);
            setParamNormalized(ap, "sub", 15.0f);
            setParamNormalized(ap, "comp_punch", 40.0f);
            setParamNormalized(ap, "comp_energy", 35.0f); // Tight release ~130 ms
            setParamNormalized(ap, "comp_style", 2.0f);
        }
        else if (preset == KitPresetId::PopPunk)
        {
            setParamNormalized(ap, "body", 2.0f);
            setParamNormalized(ap, "mud", 3.5f);
            setParamNormalized(ap, "plastic", 2.0f);
            setParamNormalized(ap, "attack", 3.5f);
            setParamNormalized(ap, "click", 2.5f);
            setParamNormalized(ap, "tape", 25.0f);
            setParamNormalized(ap, "sub", 15.0f);
            setParamNormalized(ap, "comp_punch", 60.0f);
            setParamNormalized(ap, "comp_energy", 60.0f);
            setParamNormalized(ap, "comp_style", 1.0f);
        }
        else if (preset == KitPresetId::AcousticBallad)
        {
            setParamNormalized(ap, "body", 1.0f);
            setParamNormalized(ap, "mud", 0.5f);
            setParamNormalized(ap, "plastic", 0.0f);
            setParamNormalized(ap, "attack", 0.5f);
            setParamNormalized(ap, "click", 0.0f);
            setParamNormalized(ap, "tape", 30.0f);
            setParamNormalized(ap, "sub", 0.0f);
            setParamNormalized(ap, "comp_punch", 20.0f);
            setParamNormalized(ap, "comp_energy", 15.0f);
            setParamNormalized(ap, "comp_style", 0.0f);
        }
    }

    // =========================================================================
    // SNARE DRUM
    // =========================================================================
    static void applySnarePreset(SnareFix::SnareFixAudioProcessor* proc, KitPresetId preset)
    {
        if (proc == nullptr || preset == KitPresetId::Custom) return;
        auto& ap = proc->getAPVTS();

        if (preset == KitPresetId::ModernRock)
        {
            setParamNormalized(ap, "body", 3.0f);
            setParamNormalized(ap, "box", 3.0f);
            setParamNormalized(ap, "bite", 2.0f);
            setParamNormalized(ap, "attack", 2.5f);
            setParamNormalized(ap, "wires", 2.0f);
            setParamNormalized(ap, "tape", 30.0f);
            setParamNormalized(ap, "comp_punch", 50.0f);
            setParamNormalized(ap, "comp_energy", 45.0f);
            setParamNormalized(ap, "comp_style", 1.0f);
        }
        else if (preset == KitPresetId::PunchyMetal)
        {
            setParamNormalized(ap, "body", 2.0f);
            setParamNormalized(ap, "box", 5.0f);
            setParamNormalized(ap, "bite", 4.0f);
            setParamNormalized(ap, "attack", 5.0f);
            setParamNormalized(ap, "wires", 3.5f);
            setParamNormalized(ap, "tape", 40.0f);
            setParamNormalized(ap, "comp_punch", 70.0f);
            setParamNormalized(ap, "comp_energy", 80.0f);
            setParamNormalized(ap, "comp_style", 3.0f);
        }
        else if (preset == KitPresetId::VintageWarm)
        {
            setParamNormalized(ap, "body", 4.0f); // Deep fat 240 Hz body
            setParamNormalized(ap, "box", 0.0f);
            setParamNormalized(ap, "bite", 0.0f);
            setParamNormalized(ap, "attack", 0.0f);
            setParamNormalized(ap, "wires", 0.0f);
            setParamNormalized(ap, "tape", 50.0f);
            setParamNormalized(ap, "comp_punch", 25.0f);
            setParamNormalized(ap, "comp_energy", 15.0f); // Slow release ~200 ms
            setParamNormalized(ap, "comp_style", 0.0f);
        }
        else if (preset == KitPresetId::StudioTight)
        {
            setParamNormalized(ap, "body", 1.5f);
            setParamNormalized(ap, "box", 3.0f);
            setParamNormalized(ap, "bite", 1.5f);
            setParamNormalized(ap, "attack", 2.0f);
            setParamNormalized(ap, "wires", 3.0f);
            setParamNormalized(ap, "tape", 20.0f);
            setParamNormalized(ap, "comp_punch", 40.0f);
            setParamNormalized(ap, "comp_energy", 40.0f);
            setParamNormalized(ap, "comp_style", 2.0f);
        }
        else if (preset == KitPresetId::PopPunk)
        {
            setParamNormalized(ap, "body", 1.5f);
            setParamNormalized(ap, "box", 3.0f);
            setParamNormalized(ap, "bite", 2.5f);
            setParamNormalized(ap, "attack", 3.5f);
            setParamNormalized(ap, "wires", 2.5f);
            setParamNormalized(ap, "tape", 25.0f);
            setParamNormalized(ap, "comp_punch", 60.0f);
            setParamNormalized(ap, "comp_energy", 55.0f);
            setParamNormalized(ap, "comp_style", 1.0f);
        }
        else if (preset == KitPresetId::AcousticBallad)
        {
            setParamNormalized(ap, "body", 1.0f);
            setParamNormalized(ap, "box", 0.5f);
            setParamNormalized(ap, "bite", 0.5f);
            setParamNormalized(ap, "attack", 0.5f);
            setParamNormalized(ap, "wires", 1.0f);
            setParamNormalized(ap, "tape", 30.0f);
            setParamNormalized(ap, "comp_punch", 20.0f);
            setParamNormalized(ap, "comp_energy", 20.0f);
            setParamNormalized(ap, "comp_style", 0.0f);
        }
    }

    // =========================================================================
    // TOMS
    // =========================================================================
    static void applyTomPreset(TomFix::TomFixAudioProcessor* proc, KitPresetId preset)
    {
        if (proc == nullptr || preset == KitPresetId::Custom) return;
        auto& ap = proc->getAPVTS();

        if (preset == KitPresetId::ModernRock)
        {
            setParamNormalized(ap, "body", 3.0f);
            setParamNormalized(ap, "mud_cut", 3.5f);
            setParamNormalized(ap, "attack", 3.0f);
            setParamNormalized(ap, "click", 2.0f);
            setParamNormalized(ap, "sat_drive", 25.0f);
            setParamNormalized(ap, "comp_punch", 45.0f);
            setParamNormalized(ap, "comp_energy", 50.0f);
            setParamNormalized(ap, "comp_style", 1.0f);
        }
        else if (preset == KitPresetId::PunchyMetal)
        {
            setParamNormalized(ap, "body", 2.0f);
            setParamNormalized(ap, "mud_cut", 6.0f);
            setParamNormalized(ap, "attack", 4.5f);
            setParamNormalized(ap, "click", 5.0f);
            setParamNormalized(ap, "sat_drive", 40.0f);
            setParamNormalized(ap, "comp_punch", 70.0f);
            setParamNormalized(ap, "comp_energy", 75.0f);
            setParamNormalized(ap, "comp_style", 3.0f);
        }
        else if (preset == KitPresetId::VintageWarm)
        {
            setParamNormalized(ap, "body", 2.0f);
            setParamNormalized(ap, "mud_cut", 0.0f);
            setParamNormalized(ap, "attack", 0.0f);
            setParamNormalized(ap, "click", 0.0f);
            setParamNormalized(ap, "sat_drive", 0.0f);
            setParamNormalized(ap, "comp_punch", 20.0f);
            setParamNormalized(ap, "comp_energy", 15.0f);
            setParamNormalized(ap, "comp_style", 0.0f);
        }
        else if (preset == KitPresetId::StudioTight)
        {
            setParamNormalized(ap, "body", 1.5f);
            setParamNormalized(ap, "mud_cut", 3.0f);
            setParamNormalized(ap, "attack", 2.0f);
            setParamNormalized(ap, "click", 2.0f);
            setParamNormalized(ap, "sat_drive", 15.0f);
            setParamNormalized(ap, "comp_punch", 35.0f);
            setParamNormalized(ap, "comp_energy", 40.0f);
            setParamNormalized(ap, "comp_style", 2.0f);
        }
        else if (preset == KitPresetId::PopPunk)
        {
            setParamNormalized(ap, "body", 2.5f);
            setParamNormalized(ap, "mud_cut", 3.5f);
            setParamNormalized(ap, "attack", 3.0f);
            setParamNormalized(ap, "click", 2.0f);
            setParamNormalized(ap, "resonance", 20.0f);
            setParamNormalized(ap, "tape", 20.0f);
            setParamNormalized(ap, "comp_punch", 60.0f);
            setParamNormalized(ap, "comp_energy", 50.0f);
            setParamNormalized(ap, "comp_style", 1.0f);
        }
        else if (preset == KitPresetId::AcousticBallad)
        {
            setParamNormalized(ap, "body", 1.5f);
            setParamNormalized(ap, "mud_cut", 0.5f);
            setParamNormalized(ap, "attack", 0.5f);
            setParamNormalized(ap, "click", 0.0f);
            setParamNormalized(ap, "resonance", 10.0f);
            setParamNormalized(ap, "tape", 25.0f);
            setParamNormalized(ap, "comp_punch", 20.0f);
            setParamNormalized(ap, "comp_energy", 20.0f);
            setParamNormalized(ap, "comp_style", 0.0f);
        }
    }

    // =========================================================================
    // HI-HAT
    // =========================================================================
    static void applyHatPreset(HatFix::HatFixAudioProcessor* proc, KitPresetId preset)
    {
        if (proc == nullptr || preset == KitPresetId::Custom) return;
        auto& ap = proc->getAPVTS();

        if (preset == KitPresetId::ModernRock)
        {
            setParamNormalized(ap, "cut_kick", 0.0f);
            setParamNormalized(ap, "cut_snare", 0.0f);
            setParamNormalized(ap, "eq_body", 15.0f);
            setParamNormalized(ap, "eq_ring", 50.0f);
            setParamNormalized(ap, "eq_open_dyn", 40.0f);
            setParamNormalized(ap, "bright_gain", 40.0f); // +2.4 dB Air
            setParamNormalized(ap, "comp_fader", 35.0f);
            setParamNormalized(ap, "comp_style", 1.0f);
        }
        else if (preset == KitPresetId::PunchyMetal)
        {
            setParamNormalized(ap, "cut_kick", 1.0f);
            setParamNormalized(ap, "cut_snare", 1.0f);
            setParamNormalized(ap, "eq_body", 50.0f);
            setParamNormalized(ap, "eq_ring", 80.0f); // -5 dB Ring Notch
            setParamNormalized(ap, "eq_open_dyn", 85.0f); // Deep open hat taming
            setParamNormalized(ap, "bright_gain", 50.0f); // +3 dB Air
            setParamNormalized(ap, "comp_fader", 60.0f);
            setParamNormalized(ap, "comp_style", 2.0f);
        }
        else if (preset == KitPresetId::VintageWarm)
        {
            setParamNormalized(ap, "cut_kick", 0.0f);
            setParamNormalized(ap, "cut_snare", 0.0f);
            setParamNormalized(ap, "eq_body", 0.0f);
            setParamNormalized(ap, "eq_ring", 0.0f);
            setParamNormalized(ap, "eq_open_dyn", 15.0f);
            setParamNormalized(ap, "bright_gain", 0.0f);
            setParamNormalized(ap, "comp_fader", 15.0f);
            setParamNormalized(ap, "comp_style", 0.0f);
        }
        else if (preset == KitPresetId::StudioTight)
        {
            setParamNormalized(ap, "cut_kick", 1.0f);
            setParamNormalized(ap, "cut_snare", 0.0f);
            setParamNormalized(ap, "eq_body", 30.0f);
            setParamNormalized(ap, "eq_ring", 35.0f);
            setParamNormalized(ap, "eq_open_dyn", 60.0f);
            setParamNormalized(ap, "bright_gain", 50.0f);
            setParamNormalized(ap, "comp_fader", 30.0f);
            setParamNormalized(ap, "comp_style", 2.0f);
        }
        else if (preset == KitPresetId::PopPunk)
        {
            setParamNormalized(ap, "cut_kick", 100.0f);
            setParamNormalized(ap, "cut_snare", 50.0f);
            setParamNormalized(ap, "eq_body", 1.0f);
            setParamNormalized(ap, "eq_ring", 2.0f);
            setParamNormalized(ap, "eq_sizzle", 3.0f);
            setParamNormalized(ap, "eq_air", 3.0f);
            setParamNormalized(ap, "tape", 20.0f);
            setParamNormalized(ap, "comp_punch", 45.0f);
            setParamNormalized(ap, "comp_energy", 50.0f);
        }
        else if (preset == KitPresetId::AcousticBallad)
        {
            setParamNormalized(ap, "cut_kick", 60.0f);
            setParamNormalized(ap, "cut_snare", 20.0f);
            setParamNormalized(ap, "eq_body", 0.5f);
            setParamNormalized(ap, "eq_ring", 0.5f);
            setParamNormalized(ap, "eq_sizzle", 1.0f);
            setParamNormalized(ap, "eq_air", 1.5f);
            setParamNormalized(ap, "tape", 25.0f);
            setParamNormalized(ap, "comp_punch", 20.0f);
            setParamNormalized(ap, "comp_energy", 20.0f);
        }
    }

    // =========================================================================
    // OVERHEADS
    // =========================================================================
    static void applyOverPreset(OverFix::OverFixAudioProcessor* proc, KitPresetId preset)
    {
        if (proc == nullptr || preset == KitPresetId::Custom) return;
        auto& ap = proc->getAPVTS();

        if (preset == KitPresetId::ModernRock)
        {
            setParamNormalized(ap, "cut_kick", 0.0f);
            setParamNormalized(ap, "cut_snare", 0.0f);
            setParamNormalized(ap, "width", 100.0f);
            setParamNormalized(ap, "all_smooth", 35.0f);
            setParamNormalized(ap, "all_air", 40.0f);
            setParamNormalized(ap, "compAttack", 20.0f);
            setParamNormalized(ap, "compPump", 40.0f);
            setParamNormalized(ap, "sparkle", 30.0f);
            setParamNormalized(ap, "comp_style", 1.0f);
        }
        else if (preset == KitPresetId::PunchyMetal)
        {
            setParamNormalized(ap, "cut_kick", 1.0f);
            setParamNormalized(ap, "cut_snare", 1.0f);
            setParamNormalized(ap, "width", 100.0f);
            setParamNormalized(ap, "all_smooth", 80.0f);
            setParamNormalized(ap, "all_air", 50.0f);
            setParamNormalized(ap, "compAttack", 10.0f);
            setParamNormalized(ap, "compPump", 60.0f);
            setParamNormalized(ap, "sparkle", 50.0f);
            setParamNormalized(ap, "comp_style", 2.0f);
        }
        else if (preset == KitPresetId::VintageWarm)
        {
            setParamNormalized(ap, "cut_kick", 0.0f);
            setParamNormalized(ap, "cut_snare", 0.0f);
            setParamNormalized(ap, "width", 80.0f);
            setParamNormalized(ap, "all_smooth", 60.0f);
            setParamNormalized(ap, "all_air", 0.0f);
            setParamNormalized(ap, "compAttack", 30.0f);
            setParamNormalized(ap, "compPump", 15.0f);
            setParamNormalized(ap, "sparkle", 0.0f);
            setParamNormalized(ap, "comp_style", 0.0f);
        }
        else if (preset == KitPresetId::StudioTight)
        {
            setParamNormalized(ap, "cut_kick", 0.0f);
            setParamNormalized(ap, "cut_snare", 0.0f);
            setParamNormalized(ap, "width", 90.0f);
            setParamNormalized(ap, "all_smooth", 30.0f);
            setParamNormalized(ap, "all_air", 50.0f);
            setParamNormalized(ap, "compAttack", 20.0f);
            setParamNormalized(ap, "compPump", 30.0f);
            setParamNormalized(ap, "sparkle", 20.0f);
            setParamNormalized(ap, "comp_style", 1.0f);
        }
        else if (preset == KitPresetId::PopPunk)
        {
            setParamNormalized(ap, "cut_kick", 90.0f);
            setParamNormalized(ap, "cut_snare", 40.0f);
            setParamNormalized(ap, "width", 100.0f);
            setParamNormalized(ap, "air", 3.5f);
            setParamNormalized(ap, "tape", 20.0f);
            setParamNormalized(ap, "comp_punch", 50.0f);
            setParamNormalized(ap, "comp_energy", 45.0f);
        }
        else if (preset == KitPresetId::AcousticBallad)
        {
            setParamNormalized(ap, "cut_kick", 60.0f);
            setParamNormalized(ap, "cut_snare", 15.0f);
            setParamNormalized(ap, "width", 85.0f);
            setParamNormalized(ap, "air", 1.5f);
            setParamNormalized(ap, "tape", 25.0f);
            setParamNormalized(ap, "comp_punch", 25.0f);
            setParamNormalized(ap, "comp_energy", 25.0f);
        }
    }

    // =========================================================================
    // ROOM
    // =========================================================================
    static void applyRoomPreset(RoomFix::RoomFixAudioProcessor* proc, KitPresetId preset)
    {
        if (proc == nullptr || preset == KitPresetId::Custom) return;
        auto& ap = proc->getAPVTS();

        if (preset == KitPresetId::ModernRock)
        {
            setParamNormalized(ap, "mode", 0.0f); // HEAVY SMASH (16:1)
            setParamNormalized(ap, "crush", 45.0f);
            setParamNormalized(ap, "roomSize", 42.0f);
            setParamNormalized(ap, "stereoSpread", 100.0f);
            setParamNormalized(ap, "chorusSwell", 1.0f); // +3 dB swell
            setParamNormalized(ap, "eqHpf", 80.0f);
            setParamNormalized(ap, "eqBell1", 3.0f);
            setParamNormalized(ap, "eqBell2", 3.0f);
            setParamNormalized(ap, "eqBell3", 2.5f);
            setParamNormalized(ap, "eqBell4", 2.0f);
            setParamNormalized(ap, "eqBell5", 3.5f);
            setParamNormalized(ap, "eqLpf", 60.0f);
            setParamNormalized(ap, "comp_style", 1.0f);
        }
        else if (preset == KitPresetId::PunchyMetal)
        {
            setParamNormalized(ap, "mode", 0.0f); // HEAVY SMASH (16:1)
            setParamNormalized(ap, "crush", 65.0f);
            setParamNormalized(ap, "roomSize", 50.0f);
            setParamNormalized(ap, "stereoSpread", 100.0f);
            setParamNormalized(ap, "chorusSwell", 0.0f);
            setParamNormalized(ap, "eqHpf", 120.0f);
            setParamNormalized(ap, "eqBell1", 0.0f);
            setParamNormalized(ap, "eqBell2", 5.0f);
            setParamNormalized(ap, "eqBell3", 5.0f);
            setParamNormalized(ap, "eqBell4", 3.0f);
            setParamNormalized(ap, "eqBell5", 5.0f);
            setParamNormalized(ap, "eqLpf", 40.0f);
            setParamNormalized(ap, "comp_style", 2.0f);
        }
        else if (preset == KitPresetId::VintageWarm)
        {
            setParamNormalized(ap, "mode", 1.0f); // CALM GLUE (4:1)
            setParamNormalized(ap, "crush", 0.0f);
            setParamNormalized(ap, "roomSize", 25.0f);
            setParamNormalized(ap, "stereoSpread", 100.0f); // Always max recommended expansion
            setParamNormalized(ap, "chorusSwell", 0.0f);
            setParamNormalized(ap, "eqHpf", 60.0f);
            setParamNormalized(ap, "eqBell1", 0.0f);
            setParamNormalized(ap, "eqBell2", 0.0f);
            setParamNormalized(ap, "eqBell3", 0.0f);
            setParamNormalized(ap, "eqBell4", 0.0f);
            setParamNormalized(ap, "eqBell5", 0.0f);
            setParamNormalized(ap, "eqLpf", 75.0f);
            setParamNormalized(ap, "comp_style", 0.0f);
        }
        else if (preset == KitPresetId::StudioTight)
        {
            setParamNormalized(ap, "mode", 1.0f); // CALM GLUE (4:1)
            setParamNormalized(ap, "crush", 15.0f);
            setParamNormalized(ap, "roomSize", 35.0f);
            setParamNormalized(ap, "stereoSpread", 100.0f); // Always max recommended expansion
            setParamNormalized(ap, "chorusSwell", 0.0f);
            setParamNormalized(ap, "eqHpf", 80.0f);
            setParamNormalized(ap, "eqBell1", 1.5f);
            setParamNormalized(ap, "eqBell2", 2.0f);
            setParamNormalized(ap, "eqBell3", 2.0f);
            setParamNormalized(ap, "eqBell4", 1.5f);
            setParamNormalized(ap, "eqBell5", 2.0f);
            setParamNormalized(ap, "eqLpf", 65.0f);
            setParamNormalized(ap, "comp_style", 1.0f);
        }
        else if (preset == KitPresetId::PopPunk)
        {
            setParamNormalized(ap, "mode", 0.0f);
            setParamNormalized(ap, "crush", 55.0f);
            setParamNormalized(ap, "roomSize", 45.0f);
            setParamNormalized(ap, "stereoSpread", 100.0f);
            setParamNormalized(ap, "chorusSwell", 1.0f);
            setParamNormalized(ap, "eqHpf", 90.0f);
            setParamNormalized(ap, "eqBell1", 2.0f);
            setParamNormalized(ap, "eqBell2", 3.0f);
            setParamNormalized(ap, "eqBell3", 3.0f);
            setParamNormalized(ap, "eqBell4", 2.5f);
            setParamNormalized(ap, "eqBell5", 4.0f);
            setParamNormalized(ap, "eqLpf", 55.0f);
            setParamNormalized(ap, "comp_style", 1.0f);
        }
        else if (preset == KitPresetId::AcousticBallad)
        {
            setParamNormalized(ap, "mode", 1.0f);
            setParamNormalized(ap, "crush", 10.0f);
            setParamNormalized(ap, "roomSize", 30.0f);
            setParamNormalized(ap, "stereoSpread", 100.0f);
            setParamNormalized(ap, "chorusSwell", 0.0f);
            setParamNormalized(ap, "eqHpf", 70.0f);
            setParamNormalized(ap, "eqBell1", 0.5f);
            setParamNormalized(ap, "eqBell2", 0.5f);
            setParamNormalized(ap, "eqBell3", 0.5f);
            setParamNormalized(ap, "eqBell4", 0.5f);
            setParamNormalized(ap, "eqBell5", 1.0f);
            setParamNormalized(ap, "eqLpf", 70.0f);
            setParamNormalized(ap, "comp_style", 0.0f);
        }
    }

    // =========================================================================
    // USER XML PRESET PERSISTENCE
    // =========================================================================
    static juce::File getPresetsDirectory()
    {
        auto appDir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                        .getChildFile("AsanovSound")
                        .getChildFile("DrumFIX")
                        .getChildFile("Presets");
        if (!appDir.exists())
            appDir.createDirectory();
        return appDir;
    }

    static juce::StringArray getAvailableUserPresets()
    {
        juce::StringArray names;
        auto dir = getPresetsDirectory();
        auto files = dir.findChildFiles(juce::File::findFiles, false, "*.xml");
        for (const auto& f : files)
        {
            names.add(f.getFileNameWithoutExtension());
        }
        names.sort(true);
        return names;
    }

    static juce::File getCustomPresetFile()
    {
        auto appDir = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                        .getChildFile("AsanovSound")
                        .getChildFile("DrumFIX");
        if (!appDir.exists())
            appDir.createDirectory();
        return appDir.getChildFile("custom_preset.xml");
    }

    static bool saveCustomPreset(const std::array<juce::MemoryBlock, 7>& states)
    {
        juce::XmlElement xml("DRUMFIX_CUSTOM_PRESET");
        const char* tagNames[7] = {
            "KICK_STATE", "SNARE_STATE", "TOM_STATE", "HAT_STATE",
            "OVER_STATE", "ROOM_STATE", "DRUMBUS_STATE"
        };

        for (int i = 0; i < 7; ++i)
        {
            if (states[(size_t)i].getSize() > 0)
            {
                auto* child = xml.createNewChildElement(tagNames[i]);
                child->addTextElement(states[(size_t)i].toBase64Encoding());
            }
        }

        auto file = getCustomPresetFile();
        return xml.writeTo(file);
    }

    static bool loadCustomPreset(std::array<juce::MemoryBlock, 7>& states)
    {
        auto file = getCustomPresetFile();
        if (!file.existsAsFile())
            return false;

        auto xml = juce::XmlDocument::parse(file);
        if (xml == nullptr || !xml->hasTagName("DRUMFIX_CUSTOM_PRESET"))
            return false;

        const char* tagNames[7] = {
            "KICK_STATE", "SNARE_STATE", "TOM_STATE", "HAT_STATE",
            "OVER_STATE", "ROOM_STATE", "DRUMBUS_STATE"
        };

        for (int i = 0; i < 7; ++i)
        {
            if (auto* child = xml->getChildByName(tagNames[i]))
            {
                juce::MemoryBlock mb;
                if (mb.fromBase64Encoding(child->getAllSubText()))
                {
                    states[(size_t)i] = mb;
                }
            }
        }
        return true;
    }
};

} // namespace AsanovSound
