#pragma once

#include "Instruments.h"
#include <juce_core/juce_core.h>
#include <utility>
#include <vector>

namespace fh
{
// A factory preset: a name plus the parameters that differ from the defaults.
// Values are in real units (Hz, seconds, choice index...), not 0..1.
// Patterns have one digit per step, from 0 (silent) to 9 (full). Leave them out for all steps full.
// Projects remember presets by name, so keep the names unique.
using Values = std::vector<std::pair<const char*, float>>;

struct Preset
{
    const char* name;
    const char* category;   // one of presetCategories
    Values values;
    const char* arpPattern = "";
    const char* gatePattern = "";
};

inline const juce::StringArray presetCategories {
    "Drums", "Basses", "Arps", "Vocals", "Chords", "Plucks", "Guitars", "Sax & Brass", "Leads", "Keys",
    "Pads", "Strings & Flutes", "Mallets & Bells", "Gates & Pumps", "Effects", "Start Here" };

// Building blocks for presets. Join them with +. Later values replace earlier ones.
namespace make
{
enum { saw, square, triangle, sine, noise };
enum { up, down, upDown, randomOrder, asPlayed, chord };
enum { quarter, eighth, eighthT, sixteenth, sixteenthT, thirtySecond };   // step speeds
enum { echoFree, echo4, echo8D, echo8, echo8T, echo16 };

inline Values operator+ (Values a, const Values& b) { a.insert (a.end(), b.begin(), b.end()); return a; }

// Oscillators: wave, octave, level, unison voices, detune
inline Values oscA (int wave, int octave, float level, int voices = 1, float detune = 0.2f)
{
    return { { "oscA_wave", (float) wave }, { "oscA_oct", (float) octave }, { "oscA_level", level },
             { "oscA_voices", (float) voices }, { "oscA_detune", detune }, { "oscA_spread", 0.85f } };
}
inline Values oscB (int wave, int octave, float level, int voices = 1, float detune = 0.2f)
{
    return { { "oscB_wave", (float) wave }, { "oscB_oct", (float) octave }, { "oscB_level", level },
             { "oscB_voices", (float) voices }, { "oscB_detune", detune }, { "oscB_spread", 0.85f } };
}
// A built-in instrument on its own (the oscillators are off until you add them after it)
inline Values sample (int source, float level = 0.9f)
{
    const bool held = builtin::bank()[(size_t) juce::jmin (source, (int) numBuiltinSources - 1)]->loopStart > 0 && source < numBuiltinSources;
    return { { "oscA_level", 0.0f }, { "smp_source", (float) source }, { "smp_level", level },
             { "smp_loop", held || source == srcAirPad ? 1.0f : 0.0f }, { "flt_cutoff", 20000.0f } };
}
inline Values tune (float semitones) { return { { "smp_tune", semitones } }; }
inline Values amp (float a, float d, float s, float r) { return { { "amp_a", a }, { "amp_d", d }, { "amp_s", s }, { "amp_r", r } }; }
// Filter: cutoff, resonance, envelope amount, envelope decay
inline Values filter (float cutoff, float res = 0.1f, float env = 0.0f, float decay = 0.3f)
{
    return { { "flt_cutoff", cutoff }, { "flt_res", res }, { "flt_env", env }, { "fenv_d", decay } };
}
inline Values highPass (float cutoff) { return { { "flt_mode", 2.0f }, { "flt_cutoff", cutoff } }; }
inline Values chorus (float mix) { return { { "chorus_mix", mix } }; }
inline Values echo (int sync, float mix, float feedback = 0.35f)
{
    return { { "delay_sync", (float) sync }, { "delay_mix", mix }, { "delay_fb", feedback } };
}
inline Values reverb (float mix, float size = 0.6f) { return { { "reverb_mix", mix }, { "reverb_size", size } }; }
inline Values arp (int mode, int speed, int octaves = 1, float length = 0.5f)
{
    return { { "arp_on", 1.0f }, { "arp_mode", (float) mode }, { "arp_rate", (float) speed },
             { "arp_octaves", (float) octaves }, { "arp_length", length }, { "vel_sens", 0.8f } };
}
inline Values swing (float amount) { return { { "arp_swing", amount }, { "gate_swing", amount } }; }
inline Values gate (int speed, float smooth) { return { { "gate_on", 1.0f }, { "gate_rate", (float) speed }, { "gate_smooth", smooth } }; }
inline Values lfo (float rate, float toFilter, float toPitch = 0.0f) { return { { "lfo_rate", rate }, { "lfo_cutoff", toFilter }, { "lfo_pitch", toPitch } }; }
inline Values glide (float seconds) { return { { "glide", seconds } }; }
inline Values volume (float db) { return { { "master", db } }; }
}

inline const std::vector<Preset>& factoryPresets()
{
    using namespace make;
    static const std::vector<Preset> presets
    {
        { "Init", "Start Here", {} },

        { "Supersaw Lead", "Leads", {
            { "oscA_wave", 0 }, { "oscA_voices", 7 }, { "oscA_detune", 0.35f }, { "oscA_spread", 0.9f }, { "oscA_level", 0.8f },
            { "oscB_wave", 0 }, { "oscB_oct", 1 }, { "oscB_voices", 5 }, { "oscB_detune", 0.25f }, { "oscB_level", 0.45f },
            { "flt_cutoff", 7000 }, { "flt_res", 0.15f }, { "flt_env", 0.2f }, { "fenv_d", 0.5f }, { "fenv_s", 0.3f },
            { "amp_a", 0.005f }, { "amp_s", 0.85f }, { "amp_r", 0.35f },
            { "delay_mix", 0.25f }, { "delay_time", 0.375f }, { "reverb_mix", 0.25f }, { "chorus_mix", 0.2f } } },

        { "Trance Pad", "Pads", {
            { "oscA_wave", 0 }, { "oscA_voices", 8 }, { "oscA_detune", 0.45f }, { "oscA_spread", 1.0f }, { "oscA_level", 0.7f },
            { "oscB_wave", 2 }, { "oscB_oct", 0 }, { "oscB_voices", 4 }, { "oscB_level", 0.4f },
            { "flt_cutoff", 2500 }, { "flt_res", 0.2f }, { "flt_env", 0.25f }, { "fenv_a", 1.2f }, { "fenv_d", 2.0f }, { "fenv_s", 0.4f },
            { "amp_a", 0.8f }, { "amp_d", 1.0f }, { "amp_s", 0.9f }, { "amp_r", 1.8f },
            { "lfo_rate", 0.2f }, { "lfo_cutoff", 0.15f },
            { "chorus_mix", 0.4f }, { "reverb_size", 0.85f }, { "reverb_mix", 0.45f } } },

        { "Glass Bell Keys", "Mallets & Bells", {
            { "smp_source", 0 }, { "smp_level", 0.9f },
            { "oscA_wave", 3 }, { "oscA_level", 0.3f }, { "oscA_oct", 1 },
            { "flt_cutoff", 14000 },
            { "amp_a", 0.001f }, { "amp_d", 2.5f }, { "amp_s", 0.0f }, { "amp_r", 1.2f },
            { "chorus_mix", 0.25f }, { "delay_mix", 0.18f }, { "reverb_mix", 0.35f } } },

        { "Hybrid Pluck", "Plucks", {
            { "smp_source", 1 }, { "smp_level", 0.8f },
            { "oscA_wave", 0 }, { "oscA_voices", 3 }, { "oscA_detune", 0.2f }, { "oscA_level", 0.5f },
            { "flt_cutoff", 900 }, { "flt_res", 0.3f }, { "flt_env", 0.55f }, { "fenv_d", 0.25f }, { "fenv_s", 0.0f },
            { "amp_a", 0.001f }, { "amp_d", 0.6f }, { "amp_s", 0.0f }, { "amp_r", 0.4f },
            { "delay_mix", 0.3f }, { "delay_fb", 0.45f }, { "reverb_mix", 0.2f } } },

        { "Air Choir", "Vocals", {
            { "smp_source", 2 }, { "smp_level", 0.9f }, { "smp_loop", 1 },
            { "oscA_wave", 2 }, { "oscA_level", 0.2f }, { "oscA_voices", 4 },
            { "flt_cutoff", 6000 },
            { "amp_a", 0.6f }, { "amp_s", 1.0f }, { "amp_r", 1.5f },
            { "lfo_rate", 5.0f }, { "lfo_pitch", 0.1f },
            { "chorus_mix", 0.5f }, { "reverb_size", 0.9f }, { "reverb_mix", 0.5f } } },

        { "Deep Sub Bass", "Basses", {
            { "oscA_wave", 3 }, { "oscA_oct", -1 }, { "oscA_level", 0.9f },
            { "oscB_wave", 1 }, { "oscB_oct", -1 }, { "oscB_level", 0.25f },
            { "flt_cutoff", 350 }, { "flt_res", 0.1f },
            { "amp_a", 0.002f }, { "amp_s", 1.0f }, { "amp_r", 0.1f },
            { "glide", 0.06f }, { "master", -4.0f } } },

        { "Acid Bass", "Basses", {
            { "oscA_wave", 0 }, { "oscA_oct", -1 }, { "oscA_level", 0.9f },
            { "flt_cutoff", 300 }, { "flt_res", 0.8f }, { "flt_env", 0.6f }, { "fenv_d", 0.18f }, { "fenv_s", 0.0f },
            { "amp_a", 0.001f }, { "amp_d", 0.3f }, { "amp_s", 0.7f }, { "amp_r", 0.08f },
            { "glide", 0.08f }, { "delay_mix", 0.15f } } },

        { "Wobble Bass", "Basses", {
            { "oscA_wave", 1 }, { "oscA_oct", -1 }, { "oscA_level", 0.8f }, { "oscA_voices", 2 }, { "oscA_detune", 0.1f },
            { "oscB_wave", 0 }, { "oscB_oct", -2 }, { "oscB_level", 0.5f },
            { "flt_cutoff", 500 }, { "flt_res", 0.55f },
            { "lfo_shape", 0 }, { "lfo_rate", 4.0f }, { "lfo_cutoff", 0.7f },
            { "amp_s", 1.0f }, { "amp_r", 0.1f } } },

        { "Noise Sweep FX", "Effects", {
            { "oscA_wave", 4 }, { "oscA_level", 0.7f },
            { "flt_mode", 1 }, { "flt_cutoff", 400 }, { "flt_res", 0.6f }, { "flt_env", 0.9f },
            { "fenv_a", 3.0f }, { "fenv_d", 3.0f }, { "fenv_s", 0.0f },
            { "amp_a", 1.0f }, { "amp_s", 1.0f }, { "amp_r", 2.0f },
            { "reverb_size", 0.95f }, { "reverb_mix", 0.6f }, { "delay_mix", 0.3f } } },

        // Melodic house ------------------------------------------------------------
        { "Sunset Lead", "Leads", {
            { "oscA_wave", 0 }, { "oscA_voices", 5 }, { "oscA_detune", 0.22f }, { "oscA_spread", 0.7f }, { "oscA_level", 0.7f },
            { "oscB_wave", 1 }, { "oscB_oct", 0 }, { "oscB_voices", 2 }, { "oscB_detune", 0.12f }, { "oscB_level", 0.3f },
            { "flt_cutoff", 3800 }, { "flt_res", 0.18f }, { "flt_env", 0.2f }, { "flt_key", 0.3f }, { "fenv_d", 0.35f }, { "fenv_s", 0.4f },
            { "amp_a", 0.004f }, { "amp_s", 0.8f }, { "amp_r", 0.22f }, { "glide", 0.05f },
            { "chorus_mix", 0.25f }, { "delay_sync", 2 }, { "delay_mix", 0.22f }, { "reverb_mix", 0.25f } } },

        { "Festival Lead", "Leads", {
            { "oscA_wave", 0 }, { "oscA_voices", 8 }, { "oscA_detune", 0.42f }, { "oscA_spread", 1.0f }, { "oscA_level", 0.8f },
            { "oscB_wave", 0 }, { "oscB_oct", 1 }, { "oscB_voices", 6 }, { "oscB_detune", 0.35f }, { "oscB_spread", 0.8f }, { "oscB_level", 0.45f },
            { "flt_cutoff", 11000 }, { "flt_res", 0.08f },
            { "amp_a", 0.002f }, { "amp_s", 0.9f }, { "amp_r", 0.18f },
            { "delay_sync", 2 }, { "delay_mix", 0.18f }, { "reverb_size", 0.7f }, { "reverb_mix", 0.3f } } },

        { "Whistle Lead", "Leads", {
            { "oscA_wave", 3 }, { "oscA_oct", 1 }, { "oscA_level", 0.8f },
            { "oscB_wave", 2 }, { "oscB_oct", 1 }, { "oscB_voices", 2 }, { "oscB_detune", 0.1f }, { "oscB_level", 0.3f },
            { "flt_cutoff", 9000 }, { "amp_a", 0.015f }, { "amp_s", 0.9f }, { "amp_r", 0.2f }, { "glide", 0.09f },
            { "lfo_rate", 5.2f }, { "lfo_pitch", 0.12f },
            { "delay_sync", 2 }, { "delay_mix", 0.25f }, { "reverb_mix", 0.3f } } },

        { "Summer Chords", "Chords", {
            { "oscA_wave", 0 }, { "oscA_voices", 6 }, { "oscA_detune", 0.3f }, { "oscA_spread", 0.9f }, { "oscA_level", 0.6f },
            { "oscB_wave", 1 }, { "oscB_oct", -1 }, { "oscB_voices", 2 }, { "oscB_detune", 0.15f }, { "oscB_level", 0.3f },
            { "flt_cutoff", 1800 }, { "flt_res", 0.15f }, { "flt_env", 0.32f }, { "fenv_d", 0.45f }, { "fenv_s", 0.25f },
            { "amp_a", 0.002f }, { "amp_d", 0.6f }, { "amp_s", 0.6f }, { "amp_r", 0.2f },
            { "chorus_mix", 0.3f }, { "reverb_size", 0.55f }, { "reverb_mix", 0.22f } } },

        { "Pumping Chords", "Gates & Pumps", {
            { "oscA_wave", 0 }, { "oscA_voices", 8 }, { "oscA_detune", 0.35f }, { "oscA_spread", 1.0f }, { "oscA_level", 0.6f },
            { "oscB_wave", 0 }, { "oscB_oct", -1 }, { "oscB_voices", 4 }, { "oscB_detune", 0.2f }, { "oscB_level", 0.35f },
            { "flt_cutoff", 5500 }, { "flt_res", 0.1f }, { "amp_a", 0.005f }, { "amp_s", 1.0f }, { "amp_r", 0.3f },
            { "gate_on", 1 }, { "gate_smooth", 0.09f },
            { "chorus_mix", 0.25f }, { "reverb_mix", 0.25f } }, "", "0589058905890589" },

        { "Gated Supersaw", "Gates & Pumps", {
            { "oscA_wave", 0 }, { "oscA_voices", 8 }, { "oscA_detune", 0.4f }, { "oscA_spread", 1.0f }, { "oscA_level", 0.65f },
            { "oscB_wave", 0 }, { "oscB_oct", 1 }, { "oscB_voices", 5 }, { "oscB_detune", 0.3f }, { "oscB_level", 0.35f },
            { "flt_cutoff", 7500 }, { "amp_s", 1.0f }, { "amp_r", 0.5f },
            { "gate_on", 1 }, { "gate_smooth", 0.006f },
            { "delay_sync", 2 }, { "delay_mix", 0.22f }, { "reverb_size", 0.75f }, { "reverb_mix", 0.3f } }, "", "9069069090690690" },

        { "House Stab", "Chords", {
            { "oscA_wave", 1 }, { "oscA_voices", 3 }, { "oscA_detune", 0.15f }, { "oscA_level", 0.45f },
            { "oscB_wave", 0 }, { "oscB_oct", 0 }, { "oscB_voices", 4 }, { "oscB_detune", 0.22f }, { "oscB_level", 0.45f },
            { "flt_cutoff", 1200 }, { "flt_res", 0.25f }, { "flt_env", 0.4f }, { "fenv_d", 0.16f },
            { "amp_a", 0.001f }, { "amp_d", 0.28f }, { "amp_s", 0.0f }, { "amp_r", 0.15f },
            { "delay_sync", 2 }, { "delay_mix", 0.2f }, { "reverb_mix", 0.25f } } },

        { "Melodic Pluck", "Plucks", {
            { "oscA_wave", 0 }, { "oscA_voices", 4 }, { "oscA_detune", 0.2f }, { "oscA_spread", 0.8f }, { "oscA_level", 0.7f },
            { "oscB_wave", 2 }, { "oscB_oct", 1 }, { "oscB_level", 0.35f },
            { "flt_cutoff", 600 }, { "flt_res", 0.2f }, { "flt_env", 0.5f }, { "flt_key", 0.4f }, { "fenv_d", 0.2f },
            { "amp_a", 0.001f }, { "amp_d", 0.45f }, { "amp_s", 0.0f }, { "amp_r", 0.3f },
            { "delay_sync", 2 }, { "delay_fb", 0.45f }, { "delay_mix", 0.32f }, { "reverb_size", 0.7f }, { "reverb_mix", 0.3f } } },

        { "Tropical Mallet", "Mallets & Bells", {
            { "smp_source", 0 }, { "smp_level", 0.25f },
            { "oscA_wave", 3 }, { "oscA_level", 0.8f }, { "oscB_wave", 2 }, { "oscB_oct", 2 }, { "oscB_level", 0.15f },
            { "flt_cutoff", 5000 }, { "amp_a", 0.001f }, { "amp_d", 0.35f }, { "amp_s", 0.0f }, { "amp_r", 0.25f },
            { "delay_sync", 3 }, { "delay_mix", 0.15f }, { "reverb_mix", 0.28f } } },

        { "Arp Pluck", "Arps", {
            { "oscA_wave", 0 }, { "oscA_voices", 3 }, { "oscA_detune", 0.18f }, { "oscA_level", 0.75f },
            { "oscB_wave", 1 }, { "oscB_oct", 1 }, { "oscB_level", 0.2f },
            { "flt_cutoff", 900 }, { "flt_res", 0.25f }, { "flt_env", 0.42f }, { "fenv_d", 0.15f },
            { "amp_a", 0.001f }, { "amp_d", 0.3f }, { "amp_s", 0.0f }, { "amp_r", 0.2f }, { "vel_sens", 0.8f },
            { "arp_on", 1 }, { "arp_mode", 2 }, { "arp_octaves", 2 },
            { "delay_sync", 2 }, { "delay_fb", 0.4f }, { "delay_mix", 0.28f }, { "reverb_mix", 0.28f } }, "9576957695769576" },

        { "Offbeat Bass", "Basses", {
            { "oscA_wave", 0 }, { "oscA_oct", -1 }, { "oscA_level", 0.7f },
            { "oscB_wave", 1 }, { "oscB_oct", -2 }, { "oscB_level", 0.5f },
            { "flt_cutoff", 450 }, { "flt_res", 0.2f }, { "flt_env", 0.28f }, { "fenv_d", 0.2f },
            { "amp_a", 0.002f }, { "amp_s", 0.8f }, { "amp_r", 0.06f },
            { "arp_on", 1 }, { "arp_mode", 4 }, { "arp_rate", 1 }, { "arp_length", 0.8f }, { "master", 2.0f } }, "0909090909090909" },

        { "House Pluck Bass", "Basses", {
            { "oscA_wave", 1 }, { "oscA_oct", -1 }, { "oscA_level", 0.7f },
            { "oscB_wave", 3 }, { "oscB_oct", -1 }, { "oscB_level", 0.6f },
            { "flt_cutoff", 280 }, { "flt_res", 0.22f }, { "flt_env", 0.42f }, { "fenv_d", 0.14f },
            { "amp_a", 0.001f }, { "amp_d", 0.35f }, { "amp_s", 0.35f }, { "amp_r", 0.07f }, { "master", -4.0f } } },

        { "Rolling Bass", "Basses", {
            { "oscA_wave", 0 }, { "oscA_oct", -1 }, { "oscA_level", 0.8f }, { "oscB_wave", 3 }, { "oscB_oct", -1 }, { "oscB_level", 0.5f },
            { "flt_cutoff", 350 }, { "flt_res", 0.3f }, { "flt_env", 0.32f }, { "fenv_d", 0.12f },
            { "amp_a", 0.001f }, { "amp_d", 0.2f }, { "amp_s", 0.5f }, { "amp_r", 0.05f },
            { "arp_on", 1 }, { "arp_mode", 4 }, { "arp_length", 0.6f }, { "master", 2.0f } }, "0799079907990799" },

        { "Dawn Pad", "Pads", {
            { "smp_source", 2 }, { "smp_level", 0.4f }, { "smp_loop", 1 },
            { "oscA_wave", 0 }, { "oscA_voices", 6 }, { "oscA_detune", 0.3f }, { "oscA_spread", 1.0f }, { "oscA_level", 0.5f },
            { "flt_cutoff", 1500 }, { "flt_res", 0.1f }, { "lfo_rate", 0.12f }, { "lfo_cutoff", 0.2f },
            { "amp_a", 0.6f }, { "amp_s", 1.0f }, { "amp_r", 1.4f },
            { "chorus_mix", 0.45f }, { "reverb_size", 0.85f }, { "reverb_mix", 0.4f } } },

        // Built from the blocks above ------------------------------------------------
        { "House Kit", "Drums",
          sample (srcDrumKit) + amp (0.001f, 0.3f, 1.0f, 0.6f) + volume (-3) },
        { "Tropical Kit", "Drums",
          sample (srcDrumKit) + tune (2) + amp (0.001f, 0.3f, 1.0f, 0.6f) + reverb (0.22f, 0.5f) + volume (-3) },
        { "Deep House Kit", "Drums",
          sample (srcDrumKit) + tune (-3) + amp (0.001f, 0.3f, 1.0f, 0.6f) + filter (9000) + reverb (0.12f, 0.4f) + volume (-3) },
        { "Big Room Kit", "Drums",
          sample (srcDrumKit) + tune (-1) + amp (0.001f, 0.3f, 1.0f, 0.6f) + reverb (0.35f, 0.85f) + volume (-2) },
        { "Punchy Kick", "Drums",
          sample (srcKick) + amp (0.001f, 0.3f, 1.0f, 0.6f) + volume (-3) },
        { "Deep Kick", "Drums",
          sample (srcKick) + tune (-4) + amp (0.001f, 0.3f, 1.0f, 0.6f) + filter (4500) + volume (-3) },
        { "Tight Clap", "Drums",
          sample (srcClap) + amp (0.001f, 0.3f, 1.0f, 0.6f) + reverb (0.12f, 0.35f) + volume (-4) },
        { "Wide Festival Clap", "Drums",
          sample (srcClap) + tune (-1) + oscA (noise, 0, 0.12f, 4) + amp (0.001f, 0.22f, 0.0f, 0.2f) + chorus (0.4f) + reverb (0.4f, 0.75f) + volume (0) },
        { "Crisp Snare", "Drums",
          sample (srcSnare) + amp (0.001f, 0.3f, 1.0f, 0.6f) + reverb (0.1f, 0.4f) },
        { "Conga Keys", "Drums",
          sample (srcConga) + amp (0.001f, 0.3f, 1.0f, 0.6f) + reverb (0.18f, 0.45f) },
        { "Loop: Four on the Floor", "Drums",
          sample (srcKick) + amp (0.001f, 0.3f, 1.0f, 0.6f) + arp (asPlayed, quarter, 1, 0.9f) + volume (3) },
        { "Loop: Clap on 2 and 4", "Drums",
          sample (srcClap) + amp (0.001f, 0.3f, 1.0f, 0.6f) + arp (asPlayed, quarter, 1, 0.9f) + reverb (0.18f) + volume (1), "0909090909090909" },
        { "Loop: Offbeat Open Hat", "Drums",
          sample (srcOpenHat) + amp (0.001f, 0.3f, 1.0f, 0.08f) + arp (asPlayed, eighth, 1, 0.8f) + volume (6), "0909090909090909" },
        { "Loop: Hats 16ths", "Drums",
          sample (srcClosedHat) + amp (0.001f, 0.3f, 1.0f, 0.6f) + arp (asPlayed, sixteenth) + swing (0.2f) + volume (6), "9475947594759476" },
        { "Loop: Shaker Groove", "Drums",
          sample (srcShaker) + amp (0.001f, 0.3f, 1.0f, 0.6f) + arp (asPlayed, sixteenth) + swing (0.25f) + volume (6), "5369536953695369" },
        { "Loop: Conga Groove", "Drums",
          sample (srcConga) + amp (0.001f, 0.3f, 1.0f, 0.6f) + arp (upDown, sixteenth, 1, 0.8f) + swing (0.2f) + reverb (0.2f, 0.45f) + volume (0), "9006090690060960" },
        { "Summer Funk Bass", "Basses",
          oscA (saw, -1, 0.7f) + oscB (square, -1, 0.4f) + filter (420, 0.35f, 0.36f, 0.13f) + amp (0.001f, 0.3f, 0.55f, 0.06f) + glide (0.02f) + volume (-3) },
        { "Donk Bass", "Basses",
          oscA (sine, -1, 0.9f) + oscB (triangle, 0, 0.4f) + filter (350, 0.4f, 0.5f, 0.07f) + amp (0.001f, 0.22f, 0.0f, 0.08f) + volume (-1) },
        { "Reese Bass", "Basses",
          oscA (saw, -1, 0.6f, 4, 0.4f) + oscB (saw, -2, 0.5f, 2, 0.2f) + filter (700, 0.15f) + lfo (0.3f, 0.15f) + amp (0.005f, 0.3f, 1.0f, 0.12f) + volume (-4) },
        { "Warm Analog Bass", "Basses",
          oscA (triangle, -1, 0.9f) + oscB (saw, -1, 0.35f) + filter (500, 0.1f, 0.15f, 0.3f) + amp (0.003f, 0.4f, 0.8f, 0.1f) + volume (-3) },
        { "Big Saw Bass", "Basses",
          oscA (saw, -1, 0.65f, 5, 0.25f) + oscB (sine, -2, 0.6f) + filter (2200, 0.1f, 0.15f, 0.25f) + amp (0.002f, 0.3f, 0.9f, 0.08f) + chorus (0.15f) + volume (-5) },
        { "Organ Bass", "Basses",
          sample (srcOrgan, 0.5f) + tune (-12) + oscA (sine, -1, 0.7f) + filter (1500, 0.1f, 0.2f, 0.12f) + amp (0.001f, 0.35f, 0.4f, 0.06f) + volume (-3) },
        { "Sunrise Arp", "Arps",
          oscA (saw, 0, 0.6f, 4) + oscB (square, 1, 0.25f) + filter (1300, 0.2f, 0.3f, 0.18f) + amp (0.001f, 0.35f, 0.1f, 0.25f) + arp (up, sixteenth, 2) + echo (echo8D, 0.3f, 0.45f) + reverb (0.3f), "9565956595659565" },
        { "Tresillo Arp", "Arps",
          oscA (saw, 0, 0.7f, 3) + filter (1500, 0.25f, 0.3f, 0.15f) + amp (0.001f, 0.3f, 0.0f, 0.25f) + arp (up, sixteenth, 1, 0.7f) + echo (echo8D, 0.2f) + reverb (0.25f) + volume (-2), "9009009090090090" },
        { "Bell Arp", "Arps",
          sample (srcBell, 0.7f) + amp (0.001f, 0.8f, 0.0f, 0.5f) + arp (upDown, sixteenth, 2, 0.8f) + echo (echo8D, 0.3f, 0.45f) + reverb (0.4f, 0.8f) + volume (3), "9474947494749474" },
        { "Marimba Arp", "Arps",
          sample (srcMarimba) + amp (0.001f, 0.6f, 0.3f, 0.4f) + arp (up, sixteenth, 2, 0.6f) + swing (0.15f) + echo (echo8, 0.12f) + reverb (0.2f) + volume (0), "9067906790679067" },
        { "Guitar Arp", "Arps",
          sample (srcSteelGuitar) + amp (0.001f, 1.0f, 0.5f, 0.5f) + arp (upDown, eighth, 1, 0.95f) + echo (echo8D, 0.15f) + reverb (0.25f) + volume (2), "9676967696769676" },
        { "Triplet Trance Arp", "Arps",
          oscA (saw, 0, 0.6f, 6, 0.3f) + oscB (saw, 1, 0.3f, 3) + filter (2500, 0.15f, 0.2f, 0.2f) + amp (0.001f, 0.3f, 0.2f, 0.2f) + arp (up, sixteenthT, 2) + echo (echo4, 0.2f) + reverb (0.35f, 0.75f) },
        { "Random Sparkle Arp", "Arps",
          oscA (sine, 1, 0.6f) + oscB (triangle, 2, 0.2f) + filter (9000) + amp (0.001f, 0.25f, 0.0f, 0.4f) + arp (randomOrder, sixteenth, 3) + echo (echo8D, 0.35f, 0.5f) + reverb (0.45f, 0.85f) + volume (0), "9050705090507050" },
        { "Retro Octave Arp", "Arps",
          oscA (square, -1, 0.6f) + oscB (saw, 0, 0.35f, 2) + filter (1100, 0.35f, 0.25f, 0.12f) + amp (0.001f, 0.2f, 0.2f, 0.1f) + arp (up, sixteenth, 2, 0.45f) + echo (echo8D, 0.15f) + volume (-3) },
        { "Vocal Chop", "Vocals",
          sample (srcVocalChop) + amp (0.002f, 0.6f, 1.0f, 0.12f) + echo (echo8D, 0.22f) + reverb (0.28f) },
        { "High Vocal Chop", "Vocals",
          sample (srcVocalChop) + tune (12) + amp (0.002f, 0.5f, 1.0f, 0.1f) + chorus (0.3f) + echo (echo8D, 0.28f, 0.45f) + reverb (0.35f, 0.75f) },
        { "Sliding Vocal Lead", "Vocals",
          sample (srcVocalAh) + glide (0.12f) + filter (7500) + amp (0.01f, 0.3f, 0.9f, 0.18f) + echo (echo8D, 0.25f) + reverb (0.3f) + volume (-2) },
        { "Ooh Lead", "Vocals",
          sample (srcVocalOoh) + glide (0.08f) + amp (0.02f, 0.3f, 0.95f, 0.2f) + echo (echo4, 0.2f) + reverb (0.35f) + volume (-4) },
        { "Choir Ah", "Vocals",
          sample (srcVocalAh, 0.8f) + amp (0.3f, 1.0f, 1.0f, 1.2f) + chorus (0.45f) + reverb (0.5f, 0.9f) + volume (-1) },
        { "Vocal Chop Arp", "Vocals",
          sample (srcVocalChop) + tune (12) + amp (0.001f, 0.25f, 0.6f, 0.08f) + arp (upDown, sixteenth, 1, 0.7f) + echo (echo8D, 0.28f) + reverb (0.3f) + volume (2), "9069069090690690" },
        { "Gated Choir", "Vocals",
          sample (srcVocalAh, 0.8f) + amp (0.05f, 1.0f, 1.0f, 0.6f) + chorus (0.35f) + gate (sixteenth, 0.008f) + echo (echo8D, 0.2f) + reverb (0.4f, 0.8f) + volume (0), "", "9069069090690690" },
        { "Feel Good Piano Chords", "Chords",
          sample (srcPiano) + oscA (saw, 0, 0.15f, 5, 0.25f) + filter (9000) + amp (0.001f, 1.5f, 0.5f, 0.25f) + reverb (0.2f) },
        { "Bright Saw Chords", "Chords",
          oscA (saw, 0, 0.65f, 7, 0.32f) + oscB (saw, 1, 0.3f, 5, 0.25f) + filter (9000) + amp (0.002f, 0.4f, 0.8f, 0.2f) + reverb (0.25f) },
        { "Filtered Disco Chords", "Chords",
          oscA (saw, 0, 0.6f, 4) + oscB (square, 0, 0.3f, 2) + filter (900, 0.4f, 0.15f, 0.3f) + lfo (0.12f, 0.3f) + amp (0.002f, 0.4f, 0.7f, 0.15f) + chorus (0.4f) + reverb (0.2f) + volume (-4) },
        { "Deep House Chords", "Chords",
          oscA (square, 0, 0.4f, 2, 0.1f) + oscB (triangle, 0, 0.5f) + filter (1000, 0.15f, 0.2f, 0.25f) + amp (0.002f, 0.5f, 0.2f, 0.3f) + chorus (0.35f) + echo (echo8D, 0.22f) + reverb (0.3f) },
        { "Organ House Chords", "Chords",
          sample (srcOrgan, 0.8f) + filter (6000) + amp (0.001f, 0.25f, 0.6f, 0.08f) + reverb (0.18f) + volume (-4) },
        { "Brass Stab Chords", "Chords",
          sample (srcBrass, 0.7f) + oscA (saw, 0, 0.25f, 5) + filter (4500, 0.1f, 0.2f, 0.2f) + amp (0.002f, 0.35f, 0.3f, 0.15f) + reverb (0.25f) + volume (-2) },
        { "Offbeat Chord Rhythm", "Chords",
          oscA (saw, 0, 0.6f, 6, 0.3f) + oscB (square, -1, 0.25f) + filter (2500, 0.1f, 0.25f, 0.2f) + amp (0.002f, 0.3f, 0.5f, 0.12f) + arp (chord, eighth, 1, 0.6f) + reverb (0.22f), "0909090909090909" },
        { "Tresillo Chord Rhythm", "Chords",
          sample (srcPiano, 0.8f) + oscA (saw, 0, 0.3f, 6, 0.3f) + filter (7000) + amp (0.001f, 0.5f, 0.5f, 0.15f) + arp (chord, sixteenth, 1, 0.9f) + reverb (0.22f), "9009009090090090" },
        { "Saw Pluck", "Plucks",
          oscA (saw, 0, 0.75f, 6, 0.28f) + filter (500, 0.15f, 0.55f, 0.18f) + amp (0.001f, 0.4f, 0.0f, 0.3f) + echo (echo8D, 0.2f) + reverb (0.25f) },
        { "Soft Triangle Pluck", "Plucks",
          oscA (triangle, 0, 0.85f, 2, 0.1f) + filter (900, 0.1f, 0.35f, 0.2f) + amp (0.001f, 0.45f, 0.0f, 0.35f) + echo (echo8D, 0.28f, 0.45f) + reverb (0.35f, 0.75f) },
        { "Square Pluck", "Plucks",
          oscA (square, 0, 0.6f, 2, 0.1f) + oscB (square, 1, 0.2f) + filter (700, 0.3f, 0.45f, 0.12f) + amp (0.001f, 0.3f, 0.0f, 0.2f) + echo (echo8, 0.2f) + reverb (0.2f) },
        { "Vocal Pluck", "Plucks",
          sample (srcVocalOoh, 0.6f) + oscA (saw, 0, 0.3f, 3) + filter (900, 0.2f, 0.4f, 0.2f) + amp (0.001f, 0.35f, 0.0f, 0.3f) + echo (echo8D, 0.25f) + reverb (0.3f) + volume (-2) },
        { "Festival Pluck", "Plucks",
          oscA (saw, 0, 0.6f, 8, 0.38f) + oscB (saw, 1, 0.45f, 6, 0.3f) + filter (1500, 0.1f, 0.4f, 0.2f) + amp (0.001f, 0.35f, 0.0f, 0.25f) + reverb (0.35f, 0.7f) },
        { "Water Drop Pluck", "Plucks",
          oscA (sine, 1, 0.8f) + filter (1500, 0.55f, 0.35f, 0.08f) + amp (0.001f, 0.18f, 0.0f, 0.25f) + echo (echo8D, 0.4f, 0.55f) + reverb (0.4f, 0.8f) },
        { "Steel Guitar", "Guitars",
          sample (srcSteelGuitar) + amp (0.001f, 2.0f, 1.0f, 0.3f) + reverb (0.18f, 0.45f) + volume (-4) },
        { "Nylon Guitar", "Guitars",
          sample (srcNylon) + amp (0.001f, 2.0f, 1.0f, 0.3f) + filter (6000) + reverb (0.2f, 0.45f) + volume (-2) },
        { "Funky Muted Guitar", "Guitars",
          sample (srcMutedGuitar) + amp (0.001f, 0.5f, 1.0f, 0.1f) + chorus (0.15f) + reverb (0.12f, 0.4f) + volume (-2) },
        { "Summer Guitar Pluck", "Guitars",
          sample (srcSteelGuitar) + oscA (triangle, 0, 0.25f) + amp (0.001f, 0.5f, 0.0f, 0.35f) + chorus (0.2f) + echo (echo8D, 0.28f) + reverb (0.28f) },
        { "Wide Guitar Chords", "Guitars",
          sample (srcSteelGuitar, 0.85f) + chorus (0.6f) + amp (0.001f, 2.0f, 0.9f, 0.5f) + reverb (0.35f, 0.75f) + volume (-3) },
        { "Overdrive Lead Guitar", "Guitars",
          sample (srcElectricGuitar) + glide (0.04f) + lfo (5.0f, 0.0f, 0.08f) + amp (0.002f, 1.0f, 1.0f, 0.2f) + echo (echo8D, 0.22f) + reverb (0.22f) },
        { "Muted Guitar Groove", "Guitars",
          sample (srcMutedGuitar) + amp (0.001f, 0.5f, 1.0f, 0.08f) + arp (upDown, sixteenth, 1, 0.8f) + swing (0.2f) + chorus (0.2f) + echo (echo8D, 0.15f) + volume (6), "9057065790570657" },
        { "Smooth Sax", "Sax & Brass",
          sample (srcSax) + filter (5500) + glide (0.03f) + amp (0.015f, 0.3f, 0.95f, 0.15f) + reverb (0.3f) },
        { "Sunset Sax Lead", "Sax & Brass",
          sample (srcSax) + glide (0.05f) + amp (0.005f, 0.3f, 0.95f, 0.15f) + echo (echo8D, 0.28f, 0.4f) + reverb (0.35f, 0.75f) },
        { "Sax Stabs", "Sax & Brass",
          sample (srcSax) + amp (0.001f, 0.2f, 0.0f, 0.12f) + echo (echo8D, 0.22f) + reverb (0.25f) + volume (-1) },
        { "Sax Riff Arp", "Sax & Brass",
          sample (srcSax) + amp (0.002f, 0.3f, 0.8f, 0.08f) + arp (upDown, sixteenth, 1, 0.8f) + swing (0.2f) + echo (echo8D, 0.2f) + reverb (0.25f) + volume (2), "9069069090690690" },
        { "Brass Section", "Sax & Brass",
          sample (srcBrass) + amp (0.01f, 0.4f, 0.9f, 0.15f) + reverb (0.25f) + volume (-4) },
        { "Brass Hits", "Sax & Brass",
          sample (srcBrass) + amp (0.001f, 0.25f, 0.2f, 0.12f) + reverb (0.28f) + volume (0) },
        { "Synth Brass", "Sax & Brass",
          oscA (saw, 0, 0.6f, 4, 0.2f) + oscB (saw, -1, 0.4f, 3) + filter (900, 0.15f, 0.35f, 0.5f) + Values { { "fenv_a", 0.06f }, { "fenv_s", 0.6f } } + amp (0.01f, 0.4f, 0.85f, 0.2f) + chorus (0.3f) + reverb (0.22f) },
        { "Flute Lead", "Leads",
          sample (srcFlute) + oscA (sine, 0, 0.25f) + glide (0.05f) + amp (0.01f, 0.3f, 0.9f, 0.2f) + echo (echo8D, 0.28f) + reverb (0.35f) },
        { "Mono Saw Lead", "Leads",
          oscA (saw, 0, 0.7f, 2, 0.12f) + oscB (saw, -1, 0.4f) + glide (0.07f) + filter (3000, 0.3f, 0.15f, 0.3f) + amp (0.002f, 0.3f, 0.9f, 0.15f) + echo (echo8D, 0.25f) + reverb (0.22f) },
        { "Square Wave Lead", "Leads",
          oscA (square, 0, 0.55f, 2, 0.08f) + glide (0.04f) + filter (4500, 0.15f) + lfo (5.5f, 0.0f, 0.1f) + amp (0.003f, 0.3f, 0.85f, 0.15f) + echo (echo8D, 0.25f) + reverb (0.25f) },
        { "Future Lead", "Leads",
          oscA (saw, 0, 0.6f, 8, 0.3f) + oscB (square, 1, 0.3f, 4, 0.2f) + glide (0.09f) + filter (6500, 0.1f) + lfo (6.0f, 0.0f, 0.15f) + amp (0.003f, 0.3f, 0.9f, 0.18f) + chorus (0.3f) + reverb (0.35f) },
        { "Screaming Lead", "Leads",
          oscA (saw, 1, 0.6f, 5, 0.25f) + oscB (square, 0, 0.35f) + filter (2500, 0.6f, 0.25f, 0.4f) + amp (0.002f, 0.3f, 0.9f, 0.15f) + echo (echo8D, 0.2f) + reverb (0.3f) },
        { "House Piano", "Keys",
          sample (srcPiano) + amp (0.001f, 2.0f, 1.0f, 0.25f) + reverb (0.15f, 0.5f) },
        { "Bright Dance Piano", "Keys",
          sample (srcPiano) + oscA (square, 1, 0.06f) + amp (0.001f, 1.5f, 0.8f, 0.18f) + chorus (0.15f) + reverb (0.22f) + volume (-5) },
        { "Soft Felt Piano", "Keys",
          sample (srcPiano) + filter (1800) + amp (0.004f, 2.0f, 1.0f, 0.5f) + reverb (0.3f, 0.7f) + volume (-2) },
        { "Electric Piano", "Keys",
          sample (srcElectricPiano) + amp (0.001f, 2.0f, 1.0f, 0.3f) + chorus (0.35f) + reverb (0.2f) },
        { "Dreamy Electric Piano", "Keys",
          sample (srcElectricPiano) + lfo (4.5f, 0.0f, 0.06f) + amp (0.001f, 2.0f, 1.0f, 0.8f) + chorus (0.6f) + echo (echo4, 0.18f) + reverb (0.45f, 0.85f) },
        { "Club Organ", "Keys",
          sample (srcOrgan) + amp (0.001f, 0.2f, 0.85f, 0.06f) + chorus (0.2f) + reverb (0.15f) },
        { "Ocean Pad", "Pads",
          oscA (saw, 0, 0.5f, 8, 0.4f) + oscB (triangle, 1, 0.3f, 4) + filter (1200, 0.15f) + lfo (0.08f, 0.3f) + amp (0.9f, 1.0f, 1.0f, 2.0f) + chorus (0.5f) + reverb (0.5f, 0.9f) + volume (-4) },
        { "Warm Analog Pad", "Pads",
          oscA (saw, 0, 0.45f, 4, 0.25f) + oscB (square, -1, 0.3f, 2, 0.1f) + filter (900, 0.1f) + amp (0.5f, 1.0f, 0.9f, 1.2f) + chorus (0.4f) + reverb (0.35f, 0.75f) + volume (-4) },
        { "Vocal Pad", "Pads",
          sample (srcVocalOoh, 0.7f) + oscA (saw, 0, 0.2f, 6, 0.3f) + filter (2500) + amp (0.6f, 1.0f, 1.0f, 1.5f) + chorus (0.5f) + reverb (0.5f, 0.9f) + volume (-2) },
        { "Glass Pad", "Pads",
          sample (srcBell, 0.3f) + oscA (triangle, 0, 0.5f, 5, 0.25f) + filter (5000) + amp (0.25f, 1.0f, 0.8f, 1.8f) + chorus (0.45f) + echo (echo4, 0.2f) + reverb (0.5f, 0.9f) },
        { "String Section", "Strings & Flutes",
          sample (srcStrings) + amp (0.08f, 0.5f, 1.0f, 0.4f) + reverb (0.35f, 0.75f) + volume (-2) },
        { "Disco Strings", "Strings & Flutes",
          sample (srcStrings) + tune (12) + amp (0.01f, 0.4f, 0.85f, 0.15f) + chorus (0.2f) + reverb (0.3f) + volume (-2) },
        { "Short Strings", "Strings & Flutes",
          sample (srcStrings) + Values { { "smp_start", 0.1f } } + amp (0.004f, 0.22f, 0.0f, 0.18f) + reverb (0.3f, 0.65f) + volume (6) },
        { "Cinematic Strings", "Strings & Flutes",
          sample (srcStrings, 0.8f) + oscA (saw, -1, 0.2f, 6, 0.3f) + filter (4000) + amp (0.7f, 1.0f, 1.0f, 1.8f) + reverb (0.5f, 0.92f) + volume (-4) },
        { "Solo Flute", "Strings & Flutes",
          sample (srcFlute) + amp (0.01f, 0.3f, 1.0f, 0.2f) + reverb (0.3f, 0.65f) },
        { "Tropical Flute", "Strings & Flutes",
          sample (srcFlute) + tune (12) + glide (0.04f) + amp (0.003f, 0.35f, 0.4f, 0.2f) + echo (echo8D, 0.25f) + reverb (0.3f) + volume (-4) },
        { "Marimba", "Mallets & Bells",
          sample (srcMarimba) + amp (0.001f, 1.5f, 1.0f, 0.6f) + reverb (0.18f) },
        { "Steel Drum", "Mallets & Bells",
          sample (srcMarimba, 0.5f) + oscA (sine, 1, 0.45f) + oscB (triangle, 0, 0.25f) + filter (6000) + lfo (6.0f, 0.0f, 0.07f) + amp (0.001f, 0.5f, 0.0f, 0.45f) + chorus (0.2f) + reverb (0.25f) },
        { "Music Box", "Mallets & Bells",
          sample (srcBell, 0.7f) + tune (12) + amp (0.001f, 1.5f, 0.0f, 0.9f) + reverb (0.35f) },
        { "Deep Bell", "Mallets & Bells",
          sample (srcBell) + tune (-12) + amp (0.001f, 3.0f, 0.5f, 2.0f) + chorus (0.2f) + reverb (0.45f, 0.9f) },
        { "Pumping Pad", "Gates & Pumps",
          oscA (saw, 0, 0.5f, 8, 0.4f) + oscB (saw, -1, 0.3f, 4) + filter (2200, 0.1f) + amp (0.1f, 1.0f, 1.0f, 0.8f) + gate (sixteenth, 0.09f) + chorus (0.4f) + reverb (0.35f), "", "0589058905890589" },
        { "Pumping Piano", "Gates & Pumps",
          sample (srcPiano) + amp (0.001f, 3.0f, 1.0f, 0.4f) + gate (sixteenth, 0.08f) + reverb (0.25f) + volume (-2), "", "0589058905890589" },
        { "Trance Gate Strings", "Gates & Pumps",
          sample (srcStrings) + amp (0.02f, 1.0f, 1.0f, 0.5f) + gate (sixteenth, 0.006f) + echo (echo8D, 0.22f) + reverb (0.4f, 0.8f) + volume (-1), "", "9069069069069069" },
        { "Build-up Gate", "Gates & Pumps",
          oscA (saw, 0, 0.6f, 8, 0.4f) + filter (500, 0.3f, 0.6f) + Values { { "fenv_a", 7.0f }, { "fenv_s", 1.0f } } + amp (0.005f, 1.0f, 1.0f, 0.4f) + gate (sixteenth, 0.004f) + reverb (0.35f, 0.8f), "", "9090909099999999" },
        { "Riser", "Effects",
          oscA (noise, 0, 0.5f) + oscB (saw, 0, 0.3f, 8, 0.6f) + filter (250, 0.35f, 0.75f) + Values { { "fenv_a", 7.5f }, { "fenv_s", 1.0f } } + amp (4.0f, 1.0f, 1.0f, 0.3f) + reverb (0.4f, 0.85f) },
        { "Downlifter", "Effects",
          oscA (noise, 0, 0.7f) + filter (150, 0.3f, 0.85f, 4.5f) + amp (0.005f, 5.0f, 0.0f, 1.5f) + reverb (0.5f, 0.92f) },
        { "Boom Impact", "Effects",
          sample (srcKick) + tune (-9) + oscA (noise, 0, 0.15f) + filter (1200, 0.1f, 0.2f, 0.5f) + amp (0.001f, 1.2f, 0.0f, 1.0f) + reverb (0.7f, 0.97f) + volume (0) },
        { "Ocean Waves", "Effects",
          oscA (noise, 0, 0.6f, 8) + filter (700, 0.1f) + lfo (0.1f, 0.5f) + amp (1.5f, 1.0f, 1.0f, 3.0f) + reverb (0.3f, 0.8f) + volume (-1) },
        { "Laser Zap", "Effects",
          oscA (saw, 1, 0.6f) + filter (200, 0.85f, 0.8f, 0.12f) + amp (0.001f, 0.25f, 0.0f, 0.2f) + echo (echo16, 0.35f, 0.6f) + reverb (0.25f) + volume (-9) },
    };

    // "Init" stays first, the rest in category order, so that the host's own list is tidy too
    static const std::vector<Preset> sorted = []
    {
        auto list = presets;
        std::stable_sort (list.begin() + 1, list.end(), [] (const Preset& a, const Preset& b)
                          { return presetCategories.indexOf (a.category) < presetCategories.indexOf (b.category); });
        return list;
    }();
    return sorted;
}
} // namespace fh
