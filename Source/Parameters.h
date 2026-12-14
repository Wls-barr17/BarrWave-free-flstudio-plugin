#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// All parameter IDs in one place. FL Studio shows these names in its
// automation and "browse parameters" lists.
namespace fh::id
{
    // Oscillators: prefix "oscA_" or "oscB_"
    inline juce::String osc (char which, const char* name) { return juce::String ("osc") + which + "_" + name; }

    inline const juce::String smpSource = "smp_source", smpLevel = "smp_level", smpRoot = "smp_root",
                              smpTune = "smp_tune", smpLoop = "smp_loop", smpStart = "smp_start";

    inline const juce::String fltMode = "flt_mode", fltCutoff = "flt_cutoff", fltRes = "flt_res",
                              fltEnv = "flt_env", fltKey = "flt_key";

    inline const juce::String ampA = "amp_a", ampD = "amp_d", ampS = "amp_s", ampR = "amp_r";
    inline const juce::String fenvA = "fenv_a", fenvD = "fenv_d", fenvS = "fenv_s", fenvR = "fenv_r";

    inline const juce::String lfoShape = "lfo_shape", lfoRate = "lfo_rate", lfoCutoff = "lfo_cutoff", lfoPitch = "lfo_pitch";

    inline const juce::String glide = "glide", bendRange = "bend_range", velSens = "vel_sens";

    inline const juce::String chorusMix = "chorus_mix", delayTime = "delay_time", delayFb = "delay_fb",
                              delayMix = "delay_mix", reverbSize = "reverb_size", reverbMix = "reverb_mix",
                              delaySync = "delay_sync", master = "master";

    inline const juce::String arpOn = "arp_on", arpMode = "arp_mode", arpRate = "arp_rate", arpOctaves = "arp_octaves",
                              arpLength = "arp_length", arpSwing = "arp_swing", arpSteps = "arp_steps";
    inline const juce::String gateOn = "gate_on", gateRate = "gate_rate", gateDepth = "gate_depth",
                              gateSmooth = "gate_smooth", gateSwing = "gate_swing", gateSteps = "gate_steps";

    // Step levels: prefix "arp" or "gate", step 0 to 15
    inline juce::String step (const juce::String& prefix, int index) { return prefix + "_step" + juce::String (index + 1); }
}

namespace fh
{
inline const juce::StringArray waveNames { "Saw", "Square", "Triangle", "Sine", "Noise" };
inline const juce::StringArray sampleSourceNames {
    "Glass Bell", "Nylon Pluck", "Air Pad", "Piano", "Electric Piano", "Steel Guitar", "Muted Guitar", "Electric Guitar",
    "Saxophone", "Brass", "Strings", "Flute", "Vocal Ah", "Vocal Ooh", "Vocal Chop", "Marimba", "Organ",
    "Kick", "Snare", "Clap", "Closed Hat", "Open Hat", "Shaker", "Conga", "Rimshot",
    "Drum Kit", "Your File" };   // same order as fh::Source
inline const juce::StringArray filterModeNames { "Low-pass", "Band-pass", "High-pass" };
inline const juce::StringArray arpModeNames { "Up", "Down", "Up-Down", "Random", "As Played", "Chord" };
inline const juce::StringArray stepRateNames { "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };
inline const juce::StringArray delaySyncNames { "Free", "1/4", "1/8 D", "1/8", "1/8 T", "1/16" };
inline const juce::StringArray lfoShapeNames { "Sine", "Triangle", "Saw", "Square" };

namespace fmt
{
    inline juce::String hz (float v, int)      { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (v, 0) + " Hz"; }
    inline juce::String seconds (float v, int) { return v < 1.0f ? juce::String (v * 1000.0f, 0) + " ms" : juce::String (v, 2) + " s"; }
    inline juce::String percent (float v, int) { return juce::String (v * 100.0f, 0) + "%"; }
    inline juce::String bipolar (float v, int) { return (v > 0 ? "+" : "") + juce::String (v * 100.0f, 0) + "%"; }
    inline juce::String db (float v, int)      { return juce::String (v, 1) + " dB"; }
    inline juce::String cents (float v, int)   { return juce::String (v, 0) + " ct"; }
    inline juce::String semis (float v, int)   { return juce::String (v, 1) + " st"; }
    inline juce::String rate (float v, int)    { return juce::String (v, 2) + " Hz"; }

    inline juce::String noteName (int v, int)  { return juce::MidiMessage::getMidiNoteName (v, true, true, 5); }   // middle C is C5, as in FL Studio
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto addFloat = [&p] (const String& pid, const String& name, NormalisableRange<float> range, float def,
                          std::function<String (float, int)> toText)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { pid, 1 }, name, range, def,
                                                            AudioParameterFloatAttributes().withStringFromValueFunction (toText)));
    };
    auto addInt = [&p] (const String& pid, const String& name, int lo, int hi, int def,
                        std::function<String (int, int)> toText = nullptr)
    {
        auto attr = AudioParameterIntAttributes();
        if (toText) attr = attr.withStringFromValueFunction (toText);
        p.push_back (std::make_unique<AudioParameterInt> (ParameterID { pid, 1 }, name, lo, hi, def, attr));
    };
    auto addChoice = [&p] (const String& pid, const String& name, const StringArray& choices, int def)
    {
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { pid, 1 }, name, choices, def));
    };

    auto timeRange = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    };

    // Oscillators -----------------------------------------------------------
    for (char which : { 'A', 'B' })
    {
        const String n = String ("Osc ") + which + " ";
        addChoice (id::osc (which, "wave"),   n + "Wave", waveNames, 0);
        addInt    (id::osc (which, "oct"),    n + "Octave", -3, 3, which == 'B' ? -1 : 0);
        addInt    (id::osc (which, "semi"),   n + "Semitone", -12, 12, 0);
        addFloat  (id::osc (which, "fine"),   n + "Fine", { -100.0f, 100.0f }, 0.0f, fmt::cents);
        addFloat  (id::osc (which, "level"),  n + "Level", { 0.0f, 1.0f }, which == 'A' ? 0.8f : 0.0f, fmt::percent);
        addInt    (id::osc (which, "voices"), n + "Unison", 1, 8, 1);
        addFloat  (id::osc (which, "detune"), n + "Detune", { 0.0f, 1.0f }, 0.2f, fmt::percent);
        addFloat  (id::osc (which, "spread"), n + "Stereo", { 0.0f, 1.0f }, 0.5f, fmt::percent);
    }

    // Sample layer -----------------------------------------------------------
    addChoice (id::smpSource, "Sample Source", sampleSourceNames, 0);
    addFloat  (id::smpLevel, "Sample Level", { 0.0f, 1.0f }, 0.0f, fmt::percent);
    addInt    (id::smpRoot, "Sample Root Note", 0, 127, 60, fmt::noteName);
    addFloat  (id::smpTune, "Sample Tune", { -24.0f, 24.0f, 0.01f }, 0.0f, fmt::semis);
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id::smpLoop, 1 }, "Sample Loop", false));
    addFloat  (id::smpStart, "Sample Start", { 0.0f, 0.9f }, 0.0f, fmt::percent);

    // Filter -----------------------------------------------------------------
    addChoice (id::fltMode, "Filter Mode", filterModeNames, 0);
    {
        NormalisableRange<float> r (20.0f, 20000.0f);
        r.setSkewForCentre (1000.0f);
        addFloat (id::fltCutoff, "Filter Cutoff", r, 12000.0f, fmt::hz);
    }
    addFloat (id::fltRes, "Filter Resonance", { 0.0f, 1.0f }, 0.1f, fmt::percent);
    addFloat (id::fltEnv, "Filter Env Amount", { -1.0f, 1.0f }, 0.0f, fmt::bipolar);
    addFloat (id::fltKey, "Filter Key Track", { 0.0f, 1.0f }, 0.0f, fmt::percent);

    // Envelopes --------------------------------------------------------------
    addFloat (id::ampA, "Amp Attack",  timeRange (0.001f, 10.0f, 0.5f), 0.003f, fmt::seconds);
    addFloat (id::ampD, "Amp Decay",   timeRange (0.001f, 10.0f, 0.5f), 0.3f,   fmt::seconds);
    addFloat (id::ampS, "Amp Sustain", { 0.0f, 1.0f }, 0.8f, fmt::percent);
    addFloat (id::ampR, "Amp Release", timeRange (0.001f, 10.0f, 0.5f), 0.25f,  fmt::seconds);

    addFloat (id::fenvA, "Filter Attack",  timeRange (0.001f, 10.0f, 0.5f), 0.003f, fmt::seconds);
    addFloat (id::fenvD, "Filter Decay",   timeRange (0.001f, 10.0f, 0.5f), 0.4f,   fmt::seconds);
    addFloat (id::fenvS, "Filter Sustain", { 0.0f, 1.0f }, 0.0f, fmt::percent);
    addFloat (id::fenvR, "Filter Release", timeRange (0.001f, 10.0f, 0.5f), 0.3f,   fmt::seconds);

    // LFO ----------------------------------------------------------------------
    addChoice (id::lfoShape, "LFO Shape", lfoShapeNames, 0);
    addFloat  (id::lfoRate, "LFO Rate", timeRange (0.01f, 20.0f, 2.0f), 2.0f, fmt::rate);
    addFloat  (id::lfoCutoff, "LFO to Cutoff", { 0.0f, 1.0f }, 0.0f, fmt::percent);
    addFloat  (id::lfoPitch, "LFO to Pitch", { 0.0f, 12.0f }, 0.0f, fmt::semis);

    // Voice --------------------------------------------------------------------
    addFloat (id::glide, "Glide", timeRange (0.0f, 2.0f, 0.2f), 0.0f, fmt::seconds);
    addInt   (id::bendRange, "Pitch Bend Range", 1, 24, 2);
    addFloat (id::velSens, "Velocity Sensitivity", { 0.0f, 1.0f }, 0.5f, fmt::percent);

    // Effects ------------------------------------------------------------------
    addFloat (id::chorusMix, "Chorus Mix", { 0.0f, 1.0f }, 0.0f, fmt::percent);
    addFloat (id::delayTime, "Delay Time", timeRange (0.01f, 2.0f, 0.35f), 0.375f, fmt::seconds);
    addChoice (id::delaySync, "Delay Sync", delaySyncNames, 0);
    addFloat (id::delayFb, "Delay Feedback", { 0.0f, 0.95f }, 0.35f, fmt::percent);
    addFloat (id::delayMix, "Delay Mix", { 0.0f, 1.0f }, 0.0f, fmt::percent);
    addFloat (id::reverbSize, "Reverb Size", { 0.0f, 1.0f }, 0.6f, fmt::percent);
    addFloat (id::reverbMix, "Reverb Mix", { 0.0f, 1.0f }, 0.0f, fmt::percent);
    addFloat (id::master, "Master Volume", { -48.0f, 6.0f }, -6.0f, fmt::db);

    // Arpeggiator --------------------------------------------------------------
    auto addBool = [&p] (const String& pid, const String& name)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { pid, 1 }, name, false));
    };

    addBool   (id::arpOn, "Arp On");
    addChoice (id::arpMode, "Arp Mode", arpModeNames, 0);
    addChoice (id::arpRate, "Arp Rate", stepRateNames, 3);
    addInt    (id::arpOctaves, "Arp Octaves", 1, 4, 1);
    addFloat  (id::arpLength, "Arp Note Length", { 0.05f, 1.0f }, 0.5f, fmt::percent);
    addFloat  (id::arpSwing, "Arp Swing", { 0.0f, 1.0f }, 0.0f, fmt::percent);
    addInt    (id::arpSteps, "Arp Steps", 1, 16, 16);

    // Trance gate ----------------------------------------------------------------
    addBool   (id::gateOn, "Gate On");
    addChoice (id::gateRate, "Gate Rate", stepRateNames, 3);
    addFloat  (id::gateDepth, "Gate Depth", { 0.0f, 1.0f }, 1.0f, fmt::percent);
    addFloat  (id::gateSmooth, "Gate Smooth", timeRange (0.001f, 0.2f, 0.02f), 0.005f, fmt::seconds);
    addFloat  (id::gateSwing, "Gate Swing", { 0.0f, 1.0f }, 0.0f, fmt::percent);
    addInt    (id::gateSteps, "Gate Steps", 1, 16, 16);

    for (int i = 0; i < 16; ++i)
        addFloat (id::step ("arp", i), "Arp Step " + String (i + 1), { 0.0f, 1.0f }, 1.0f, fmt::percent);
    for (int i = 0; i < 16; ++i)
        addFloat (id::step ("gate", i), "Gate Step " + String (i + 1), { 0.0f, 1.0f }, 1.0f, fmt::percent);

    return { p.begin(), p.end() };
}
} // namespace fh
