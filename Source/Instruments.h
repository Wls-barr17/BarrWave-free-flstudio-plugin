#pragma once

#include "DSP.h"
#include <complex>

// The built-in instruments and drums. Everything here is synthesised when the plugin starts:
// there are no recordings, so there is nothing to license. Instruments are tuned to note 60.
namespace fh
{
// Order matches fh::sampleSourceNames.
enum Source
{
    srcBell = 0, srcNylon, srcAirPad, srcPiano, srcElectricPiano, srcSteelGuitar, srcMutedGuitar, srcElectricGuitar,
    srcSax, srcBrass, srcStrings, srcFlute, srcVocalAh, srcVocalOoh, srcVocalChop, srcMarimba, srcOrgan,
    srcKick, srcSnare, srcClap, srcClosedHat, srcOpenHat, srcShaker, srcConga, srcRim,
    numBuiltinSources,
    srcDrumKit = numBuiltinSources,   // a different drum on every key
    srcUserFile
};

// What each key of an octave plays in the drum kit
struct KitPiece { int source; float semitones; };
inline const std::array<KitPiece, 12> drumKitMap {{
    { srcKick, 0.0f },      { srcRim, 0.0f },       { srcSnare, 0.0f },     { srcClap, 0.0f },
    { srcSnare, 5.0f },     { srcConga, -5.0f },    { srcClosedHat, 0.0f }, { srcConga, 0.0f },
    { srcShaker, 0.0f },    { srcConga, 5.0f },     { srcOpenHat, 0.0f },   { srcKick, 7.0f } }};

namespace builtin
{
    constexpr double pi = juce::MathConstants<double>::pi;

    inline std::shared_ptr<SampleData> blank (const char* name, double seconds, int channels = 1)
    {
        auto d = std::make_shared<SampleData>();
        d->name = name;
        d->sampleRate = sr;
        d->buffer.setSize (channels, (int) (sr * seconds));
        d->buffer.clear();
        return d;
    }

    inline SamplePtr finish (std::shared_ptr<SampleData> d, float peak = 0.6f)
    {
        const int n = d->buffer.getNumSamples();
        d->buffer.applyGain (peak / juce::jmax (0.0001f, d->buffer.getMagnitude (0, n)));
        if (d->loopStart <= 0)   // one-shots end in silence
            d->buffer.applyGainRamp (n - 480, 480, 1.0f, 0.0f);
        return d;
    }

    // A sine that dies away. `decay` is the time to fall to about a third.
    inline void addPartial (juce::AudioBuffer<float>& b, int ch, double hz, double level, double decay, double phase = 0.0)
    {
        if (hz >= sr * 0.45) return;
        auto z = std::polar (level, phase);
        const auto step = std::polar (std::exp (-1.0 / (decay * sr)), 2.0 * pi * hz / sr);
        auto* w = b.getWritePointer (ch);
        for (int i = 0; i < b.getNumSamples(); ++i, z *= step)
            w[i] += (float) z.imag();
    }

    // Filtered noise that dies away
    inline void addNoise (juce::AudioBuffer<float>& b, int ch, SVFilter::Mode mode, float hz, float res,
                          double level, double attack, double decay, int seed, double startTime = 0.0)
    {
        juce::Random rng (seed);
        SVFilter f;
        f.set (hz, res, sr);
        auto* w = b.getWritePointer (ch);
        for (int i = (int) (startTime * sr); i < b.getNumSamples(); ++i)
        {
            const double t = i / sr - startTime;
            const double env = juce::jmin (1.0, t / attack) * std::exp (-t / decay);
            w[i] += (float) (level * env) * f.process (rng.nextFloat() * 2.0f - 1.0f, 0, mode);
        }
    }

    // Plucked string (Karplus-Strong). `bright` 0..1, `sustain` just below 1, `pick` 0..0.5 along the string.
    inline void addString (juce::AudioBuffer<float>& b, int ch, double hz, float bright, float sustain, float pick, int seed, float level = 1.0f)
    {
        const double delay = sr / hz - (double) (1.0f - bright) * 0.5;   // the damping filter adds the rest
        const int len = (int) std::ceil (delay);
        const float frac = (float) (len - delay);
        const float damp = (1.0f - bright) * 0.5f;

        std::vector<float> noise ((size_t) len), line ((size_t) len);
        juce::Random rng (seed);
        float smooth = 0.0f;
        for (auto& v : noise)
            v = smooth += (rng.nextFloat() * 2.0f - 1.0f - smooth) * (0.35f + 0.6f * bright);
        const int offset = juce::jmax (1, (int) (pick * (float) len));
        for (int i = 0; i < len; ++i)
            line[(size_t) i] = noise[(size_t) i] - noise[(size_t) ((i + offset) % len)];

        auto* w = b.getWritePointer (ch);
        int pos = 0;
        float previous = 0.0f;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float delayed = line[(size_t) pos] * (1.0f - frac) + line[(size_t) ((pos + 1) % len)] * frac;
            const float out = sustain * ((1.0f - damp) * delayed + damp * previous);
            previous = delayed;
            line[(size_t) pos] = out;
            pos = (pos + 1) % len;
            w[i] += out * level;
        }
    }

    // A resonance of a mouth or an instrument's body
    struct Formant { double hz, width, level; };

    inline double formantLevel (const std::vector<Formant>& formants, double hz)
    {
        double total = 0.0;
        for (auto& f : formants)
            total += f.level * std::exp (-std::pow ((hz - f.hz) / f.width, 2.0));
        return total;
    }

    // A held tone: an attack that plays once, then a 2 second loop with no click.
    struct Tone
    {
        std::vector<double> harmonics;
        double attack = 0.0;           // seconds before the loop
        double rise = 0.02;            // fade-in time
        double scoop = 0.0;            // semitones below the note at the start
        double vibrato = 0.0;          // semitones
        int vibratoCycles = 11;        // per 2 second loop
        double detuneHz = 0.0;         // multiple of 0.5, so the loop stays seamless
        double level = 1.0;
        int seed = 1;
    };

    constexpr double toneHz = 261.5;   // a whole number of cycles in 2 seconds

    inline void addTone (juce::AudioBuffer<float>& b, int ch, const Tone& tone)
    {
        const double base = toneHz + tone.detuneHz;
        juce::Random rng (tone.seed);
        std::vector<std::complex<double>> weights;
        for (size_t h = 0; h < tone.harmonics.size() && base * (double) (h + 1) < sr * 0.45; ++h)
            weights.push_back (std::polar (tone.harmonics[h] * tone.level, rng.nextDouble() * 2.0 * pi));

        auto* w = b.getWritePointer (ch);
        double phase = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr;
            const double vibratoAmount = tone.attack > 0.0 ? juce::jlimit (0.0, 1.0, t / tone.attack) : 1.0;
            double semis = tone.vibrato * vibratoAmount * std::sin (2.0 * pi * tone.vibratoCycles * (t - tone.attack) / 2.0);
            if (t < 0.12) semis -= tone.scoop * (1.0 - t / 0.12);
            // A linear change of frequency, so that the vibrato averages out exactly over the loop
            phase += 2.0 * pi * base * (1.0 + semis * 0.05946) / sr;
            if (phase > 2.0 * pi) phase -= 2.0 * pi;

            const auto z = std::polar (1.0, phase);
            auto p = z;
            double sum = 0.0;
            for (auto& c : weights)
            {
                sum += p.real() * c.imag() + p.imag() * c.real();
                p *= z;
            }
            w[i] += (float) (sum * (tone.attack > 0.0 ? 1.0 - std::exp (-t / tone.rise) : 1.0));
        }
    }

    // Steady noise whose loop point is hidden with a crossfade
    inline void addBreath (juce::AudioBuffer<float>& b, int ch, float hz, float res, float level, int loopStart, int seed)
    {
        const int n = b.getNumSamples(), fade = 4800;
        std::vector<float> noise ((size_t) (n + fade));
        juce::Random rng (seed);
        SVFilter f;
        f.set (hz, res, sr);
        for (auto& v : noise) v = f.process (rng.nextFloat() * 2.0f - 1.0f, 0, SVFilter::BandPass);
        auto* w = b.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
        {
            float v = noise[(size_t) i];
            // The first moments of the loop fade in from what would have followed its end
            if (i >= loopStart && i < loopStart + fade)
            {
                const float x = (float) (i - loopStart) / (float) fade;
                v = v * std::sqrt (x) + noise[(size_t) (n + i - loopStart)] * std::sqrt (1.0f - x);
            }
            w[i] += v * level;
        }
    }

    //==========================================================================
    inline SamplePtr makePiano()
    {
        auto d = blank ("Piano", 4.0, 2);
        for (int ch = 0; ch < 2; ++ch)
        {
            for (int h = 1; h <= 26; ++h)
            {
                const double stretch = h * std::sqrt (1.0 + 0.0004 * h * h);   // stiff strings sound slightly sharp
                const double level = std::pow (h, -1.15) * std::abs (std::sin (pi * h / 8.3)) * (h == 1 ? 1.9 : 1.0);
                const double detune = 1.0 + (ch == 0 ? 0.00025 : -0.00025);
                addPartial (d->buffer, ch, c4 * stretch * detune, level * 0.6, 2.2 / (1.0 + 0.28 * h), h * 1.3 + ch);
                addPartial (d->buffer, ch, c4 * stretch / detune, level * 0.4, 1.5 / (1.0 + 0.35 * h), h * 2.1);
            }
            addNoise (d->buffer, ch, SVFilter::BandPass, 900.0f, 0.3f, 0.35, 0.0005, 0.012, 5 + ch);   // hammer
        }
        return finish (d);
    }

    inline SamplePtr makeElectricPiano()
    {
        auto d = blank ("Electric Piano", 4.0);
        auto* w = d->buffer.getWritePointer (0);
        for (int i = 0; i < d->buffer.getNumSamples(); ++i)
        {
            const double t = i / sr, x = 2.0 * pi * c4 * t;
            const double body = std::sin (x + 1.1 * std::exp (-t / 0.5) * std::sin (x)) * std::exp (-t / 1.6);
            const double tine = 0.22 * std::sin (x * 14.0) * std::exp (-t / 0.06);
            w[i] = (float) ((body + tine) * juce::jmin (1.0, t / 0.001));
        }
        return finish (d);
    }

    inline SamplePtr makeSteelGuitar()
    {
        auto d = blank ("Steel Guitar", 3.5, 2);
        for (int ch = 0; ch < 2; ++ch)
        {
            addString (d->buffer, ch, c4 * (ch == 0 ? 1.0006 : 0.9994), 0.72f, 0.9975f, 0.17f, 21 + ch);
            addNoise (d->buffer, ch, SVFilter::BandPass, 190.0f, 0.75f, 0.5, 0.001, 0.05, 31);   // wooden body
        }
        return finish (d);
    }

    inline SamplePtr makeMutedGuitar()
    {
        auto d = blank ("Muted Guitar", 0.7);
        addString (d->buffer, 0, c4, 0.25f, 0.972f, 0.12f, 41);
        addNoise (d->buffer, 0, SVFilter::BandPass, 240.0f, 0.6f, 0.6, 0.0005, 0.025, 42);
        return finish (d);
    }

    inline SamplePtr makeElectricGuitar()
    {
        auto d = blank ("Electric Guitar", 4.0);
        addString (d->buffer, 0, c4, 0.8f, 0.9988f, 0.28f, 51);
        addString (d->buffer, 0, c4 * 1.002, 0.7f, 0.9985f, 0.13f, 52, 0.5f);
        // Amplifier: overdrive, then a speaker that cuts the fizz
        SVFilter speaker, rumble;
        speaker.set (3600.0f, 0.35f, sr);
        rumble.set (110.0f, 0.1f, sr);
        auto* w = d->buffer.getWritePointer (0);
        for (int i = 0; i < d->buffer.getNumSamples(); ++i)
            w[i] = rumble.process (speaker.process (std::tanh (w[i] * 9.0f + 0.25f), 0, SVFilter::LowPass), 0, SVFilter::HighPass);
        return finish (d, 0.5f);
    }

    inline std::shared_ptr<SampleData> heldTone (const char* name, int channels, double attack)
    {
        auto d = blank (name, attack + 2.0, channels);
        d->loopStart = juce::jmax (1, (int) (attack * sr));
        return d;
    }

    inline SamplePtr makeSax()
    {
        auto d = heldTone ("Saxophone", 1, 0.5);
        Tone t;
        const std::vector<Formant> body { { 620, 330, 1.0 }, { 1350, 420, 0.75 }, { 2500, 600, 0.35 }, { 3900, 800, 0.12 } };
        for (int h = 1; h <= 30; ++h)
            t.harmonics.push_back ((formantLevel (body, toneHz * h) + 0.16 / h) * (h == 1 ? 1.5 : 1.0));
        t.attack = 0.5;  t.rise = 0.022;  t.scoop = 0.8;  t.vibrato = 0.16;  t.seed = 61;
        addTone (d->buffer, 0, t);

        // Reed: pushes one side of the wave harder
        d->buffer.applyGain (1.0f / d->buffer.getMagnitude (0, d->buffer.getNumSamples()));
        auto* w = d->buffer.getWritePointer (0);
        for (int i = 0; i < d->buffer.getNumSamples(); ++i)
            w[i] = std::tanh (1.8f * w[i] + 0.35f) - std::tanh (0.35f);
        addBreath (d->buffer, 0, 2600.0f, 0.4f, 0.05f, d->loopStart, 62);
        addNoise (d->buffer, 0, SVFilter::BandPass, 1800.0f, 0.3f, 0.3, 0.004, 0.03, 63);
        return finish (d, 0.5f);
    }

    inline SamplePtr makeBrass()
    {
        auto d = heldTone ("Brass", 2, 0.5);
        for (int ch = 0; ch < 2; ++ch)
            for (int player = 0; player < 2; ++player)
            {
                Tone t;
                for (int h = 1; h <= 28; ++h)
                    t.harmonics.push_back (std::exp (-std::pow ((h - 3.0) / 5.0, 2.0)) + 0.3 / h);
                t.attack = 0.5;  t.rise = 0.03 + 0.01 * player;  t.scoop = 0.5;  t.vibrato = 0.05;
                t.vibratoCycles = 9 + player + ch;  t.detuneHz = (player == 0 ? 0.5 : -0.5) * (ch == 0 ? 1.0 : 2.0);
                t.seed = 71;   // same phases: the players hit together
                addTone (d->buffer, ch, t);
            }
        return finish (d);
    }

    inline SamplePtr makeStrings()
    {
        auto d = heldTone ("Strings", 2, 0.5);
        const std::vector<Formant> body { { 500, 400, 0.5 }, { 1600, 900, 0.35 }, { 3000, 1200, 0.2 } };
        for (int ch = 0; ch < 2; ++ch)
            for (int player = 0; player < 4; ++player)
            {
                Tone t;
                for (int h = 1; h <= 32; ++h)
                    t.harmonics.push_back ((1.0 + 2.0 * formantLevel (body, toneHz * h)) / h);
                t.attack = 0.5;  t.rise = 0.12;  t.vibrato = 0.14;
                t.vibratoCycles = 9 + player;  t.detuneHz = (player - 1.5) * 1.0 + (ch == 0 ? 0.5 : -0.5) * 1.0;
                t.detuneHz = std::round (t.detuneHz * 2.0) / 2.0;
                t.seed = 80 + player + 10 * ch;
                addTone (d->buffer, ch, t);
            }
        return finish (d);
    }

    inline SamplePtr makeFlute()
    {
        auto d = heldTone ("Flute", 1, 0.5);
        Tone t;
        t.harmonics = { 1.0, 0.42, 0.16, 0.05, 0.03, 0.01 };
        t.attack = 0.5;  t.rise = 0.04;  t.scoop = 0.3;  t.vibrato = 0.12;  t.vibratoCycles = 10;  t.seed = 91;
        addTone (d->buffer, 0, t);
        addBreath (d->buffer, 0, 1500.0f, 0.6f, 0.16f, d->loopStart, 92);
        return finish (d);
    }

    inline SamplePtr makeVocal (const char* name, const std::vector<Formant>& mouth, float breath, int seed)
    {
        auto d = heldTone (name, 2, 0.5);
        for (int ch = 0; ch < 2; ++ch)
        {
            for (int singer = 0; singer < 3; ++singer)
            {
                Tone t;
                for (int h = 1; h <= 26; ++h)
                    t.harmonics.push_back ((formantLevel (mouth, toneHz * h) + 0.02) * std::pow (h, -0.35));
                t.attack = 0.5;  t.rise = 0.05;  t.scoop = 0.4;  t.vibrato = 0.2;
                t.vibratoCycles = 10 + singer;  t.detuneHz = (singer - 1) * 1.0 + (ch == 0 ? 0.0 : 0.5);
                t.seed = seed + singer + 5 * ch;
                addTone (d->buffer, ch, t);
            }
            addBreath (d->buffer, ch, 3200.0f, 0.2f, breath, d->loopStart, seed + 20 + ch);
        }
        return finish (d);
    }

    // A short sung "wah" whose mouth opens and closes
    inline SamplePtr makeVocalChop()
    {
        auto d = blank ("Vocal Chop", 0.9);
        const std::vector<Formant> closed { { 330, 110, 1.0 }, { 800, 160, 0.25 }, { 2600, 300, 0.05 } };
        const std::vector<Formant> open   { { 820, 160, 1.0 }, { 1250, 200, 0.7 }, { 2900, 350, 0.3 } };
        auto* w = d->buffer.getWritePointer (0);
        constexpr int harmonics = 26;
        double phase = 0.0;
        for (int i = 0; i < d->buffer.getNumSamples(); ++i)
        {
            const double t = i / sr;
            const double mouth = std::sin (pi * juce::jlimit (0.0, 1.0, (t + 0.02) / 0.42));
            static thread_local std::array<double, harmonics> weights;
            if (i % 64 == 0)
                for (int h = 0; h < harmonics; ++h)
                {
                    const double hz = c4 * (h + 1);
                    weights[(size_t) h] = ((1.0 - mouth) * formantLevel (closed, hz) + mouth * formantLevel (open, hz)) * std::pow (h + 1.0, -0.3);
                }
            phase += 2.0 * pi * c4 * (1.0 - 0.05 * std::exp (-t / 0.03)) / sr;
            double sum = 0.0;
            for (int h = 0; h < harmonics; ++h)
                sum += weights[(size_t) h] * std::sin (phase * (h + 1));
            w[i] = (float) (sum * juce::jmin (1.0, t / 0.012) * (t < 0.35 ? 1.0 : std::exp (-(t - 0.35) / 0.12)));
        }
        return finish (d);
    }

    inline SamplePtr makeMarimba()
    {
        auto d = blank ("Marimba", 1.6);
        addPartial (d->buffer, 0, c4, 1.0, 0.4);
        addPartial (d->buffer, 0, c4 * 3.93, 0.28, 0.1);
        addPartial (d->buffer, 0, c4 * 9.2, 0.12, 0.035);
        addNoise (d->buffer, 0, SVFilter::BandPass, 1100.0f, 0.3f, 0.2, 0.0005, 0.008, 101);
        return finish (d);
    }

    inline SamplePtr makeOrgan()
    {
        auto d = heldTone ("Organ", 2, 0.0);
        for (int ch = 0; ch < 2; ++ch)
        {
            Tone t;
            t.harmonics = { 1.0, 0.75, 0.6, 0.4, 0.0, 0.25, 0.0, 0.3 };   // drawbars
            t.vibrato = 0.07;  t.vibratoCycles = 13;  t.seed = 111 + ch;
            addTone (d->buffer, ch, t);
        }
        return finish (d, 0.5f);
    }

    //==========================================================================
    inline SamplePtr makeKick()
    {
        auto d = blank ("Kick", 0.6);
        auto* w = d->buffer.getWritePointer (0);
        double phase = 0.0;
        for (int i = 0; i < d->buffer.getNumSamples(); ++i)
        {
            const double t = i / sr;
            phase += 2.0 * pi * (50.0 + 130.0 * std::exp (-t / 0.028) + 500.0 * std::exp (-t / 0.004)) / sr;
            w[i] = (float) std::tanh (1.7 * std::sin (phase) * std::exp (-t / 0.17));
        }
        addNoise (d->buffer, 0, SVFilter::HighPass, 3000.0f, 0.1f, 0.25, 0.0002, 0.004, 121);
        return finish (d, 0.95f);
    }

    inline SamplePtr makeSnare()
    {
        auto d = blank ("Snare", 0.5);
        addPartial (d->buffer, 0, 192.0, 0.8, 0.06);
        addPartial (d->buffer, 0, 330.0, 0.4, 0.04);
        addNoise (d->buffer, 0, SVFilter::HighPass, 1600.0f, 0.1f, 0.7, 0.0005, 0.09, 131);
        return finish (d, 0.8f);
    }

    inline SamplePtr makeClap()
    {
        auto d = blank ("Clap", 0.6, 2);
        for (int ch = 0; ch < 2; ++ch)
        {
            for (int hand = 0; hand < 3; ++hand)
                addNoise (d->buffer, ch, SVFilter::BandPass, 1300.0f, 0.55f, 0.9, 0.0005, 0.006, 141 + hand + 7 * ch, hand * 0.011 + ch * 0.0015);
            addNoise (d->buffer, ch, SVFilter::BandPass, 1500.0f, 0.4f, 1.0, 0.001, 0.09, 151 + ch, 0.033);
        }
        return finish (d, 0.8f);
    }

    inline SamplePtr makeHat (const char* name, double seconds, double decay)
    {
        auto d = blank (name, seconds);
        auto* w = d->buffer.getWritePointer (0);
        const double tones[] = { 2050.0, 3070.0, 3685.0, 4110.0, 5430.0, 8000.0 };   // clashing metal
        juce::Random rng (161);
        SVFilter f, g;
        f.set (7500.0f, 0.15f, sr);
        g.set (6000.0f, 0.1f, sr);
        for (int i = 0; i < d->buffer.getNumSamples(); ++i)
        {
            const double t = i / sr;
            double metal = 0.0;
            for (double hz : tones) metal += std::fmod (hz * t, 1.0) < 0.5 ? 1.0 : -1.0;
            const float x = (float) (metal * 0.12) + (rng.nextFloat() - 0.5f);
            w[i] = g.process (f.process (x, 0, SVFilter::HighPass), 0, SVFilter::HighPass) * (float) std::exp (-t / decay);
        }
        return finish (d, 0.85f);
    }

    inline SamplePtr makeShaker()
    {
        auto d = blank ("Shaker", 0.25);
        addNoise (d->buffer, 0, SVFilter::BandPass, 6800.0f, 0.4f, 1.0, 0.025, 0.035, 171);
        return finish (d, 0.75f);
    }

    inline SamplePtr makeConga()
    {
        auto d = blank ("Conga", 0.7);
        addPartial (d->buffer, 0, 262.0, 1.0, 0.13);
        addPartial (d->buffer, 0, 415.0, 0.35, 0.05);
        addPartial (d->buffer, 0, 640.0, 0.15, 0.03);
        addNoise (d->buffer, 0, SVFilter::BandPass, 1400.0f, 0.3f, 0.4, 0.0005, 0.01, 181);
        return finish (d, 0.75f);
    }

    inline SamplePtr makeRim()
    {
        auto d = blank ("Rimshot", 0.2);
        addPartial (d->buffer, 0, 820.0, 0.7, 0.012);
        addPartial (d->buffer, 0, 1720.0, 1.0, 0.016);
        addNoise (d->buffer, 0, SVFilter::HighPass, 3000.0f, 0.1f, 0.3, 0.0002, 0.005, 191);
        return finish (d, 0.7f);
    }

    using Bank = std::array<SamplePtr, numBuiltinSources>;

    // Built once and shared by every copy of the plugin in the project
    inline const Bank& bank()
    {
        static const Bank b = []
        {
            Bank s;
            s[srcBell] = makeBell();            s[srcNylon] = makePluck();            s[srcAirPad] = makePad();
            s[srcPiano] = makePiano();          s[srcElectricPiano] = makeElectricPiano();
            s[srcSteelGuitar] = makeSteelGuitar(); s[srcMutedGuitar] = makeMutedGuitar(); s[srcElectricGuitar] = makeElectricGuitar();
            s[srcSax] = makeSax();              s[srcBrass] = makeBrass();
            s[srcStrings] = makeStrings();      s[srcFlute] = makeFlute();
            s[srcVocalAh] = makeVocal ("Vocal Ah", { { 800, 170, 1.0 }, { 1200, 200, 0.6 }, { 2900, 350, 0.22 }, { 3900, 400, 0.1 } }, 0.05f, 200);
            s[srcVocalOoh] = makeVocal ("Vocal Ooh", { { 330, 130, 1.0 }, { 750, 170, 0.35 }, { 2600, 300, 0.05 } }, 0.04f, 300);
            s[srcVocalChop] = makeVocalChop();  s[srcMarimba] = makeMarimba();        s[srcOrgan] = makeOrgan();
            s[srcKick] = makeKick();            s[srcSnare] = makeSnare();            s[srcClap] = makeClap();
            s[srcClosedHat] = makeHat ("Closed Hat", 0.2, 0.028);                     s[srcOpenHat] = makeHat ("Open Hat", 0.7, 0.16);
            s[srcShaker] = makeShaker();        s[srcConga] = makeConga();            s[srcRim] = makeRim();
            return s;
        }();
        return b;
    }
}
} // namespace fh
