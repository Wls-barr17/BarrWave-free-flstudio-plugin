#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

// Tempo-synced step modules: the arpeggiator and the trance gate.
// Both read the same musical clock: one position in quarter notes per sample.
namespace fh
{
constexpr int maxSteps = 16;

// Length of one step in quarter notes. Order matches fh::stepRateNames.
inline double stepLength (int rateIndex)
{
    constexpr double lengths[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return lengths[juce::jlimit (0, 5, rateIndex)];
}

// Where a clock position falls on a (possibly swung) step grid.
struct GridPos
{
    juce::int64 step;   // absolute step number, can be negative during a pre-roll
    double sinceStart;  // quarter notes since that step began

    static GridPos at (double ppq, double length, double swing)
    {
        auto k = (juce::int64) std::floor (ppq / length);
        const bool odd = (k & 1) != 0;
        const double late = swing * 0.5 * length;   // every second step starts this much later
        double since = ppq - (double) k * length;

        if (odd)
        {
            if (since < late) { --k; since += length; }
            else              since -= late;
        }
        return { k, since };
    }

    int patternStep (int patternLength) const
    {
        const auto m = step % patternLength;
        return (int) (m < 0 ? m + patternLength : m);
    }
};

//==============================================================================
// Turns held keys into a rhythmic pattern of notes.
//==============================================================================
class Arpeggiator
{
public:
    enum Mode { Up = 0, Down, UpDown, Random, AsPlayed, Chord };

    struct Settings
    {
        bool on = false;
        int mode = Up, rate = 3, octaves = 1, steps = maxSteps;
        float length = 0.5f, swing = 0.0f;
        std::array<float, maxSteps> levels {};   // 0 = rest, 1 = full velocity
    };

    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        output.ensureSize (8192);
        reset();
    }

    void reset()
    {
        numHeld = numSounding = 0;
        noteIndex = 0;
        haveStep = false;
        lastStepPlayed = false;
        wasOn = false;
        currentStep = -1;
    }

    // Replaces the notes in `midi` with the arpeggiated ones. `clock` has one position per sample.
    void process (juce::MidiBuffer& midi, const double* clock, double ppqPerSample, int numSamples, const Settings& s)
    {
        output.clear();

        if (s.on != wasOn)
        {
            if (s.on)
            {
                // Keys already held are sounding as normal notes: hand them over to the arpeggiator.
                for (int i = 0; i < numHeld; ++i)
                    output.addEvent (juce::MidiMessage::noteOff (held[(size_t) i].channel, held[(size_t) i].note), 0);
                for (int ch = 1; ch <= 16; ++ch)
                    output.addEvent (juce::MidiMessage::controllerEvent (ch, 64, 0), 0);
                noteIndex = 0;
            }
            else
                stopSounding (0);

            haveStep = false;
            lastStepPlayed = false;
            wasOn = s.on;
        }

        if (! s.on)
        {
            currentStep = -1;
            for (const auto meta : midi)
                trackKeys (meta.getMessage());
            if (! output.isEmpty())
            {
                output.addEvents (midi, 0, numSamples, 0);
                midi.swapWith (output);
            }
            return;
        }

        const double length = stepLength (s.rate);
        const double stepSamples = length / ppqPerSample;
        const double lateWindow = juce::jmin (0.03 * sampleRate * ppqPerSample, length * 0.4);
        const int patternLength = juce::jlimit (1, maxSteps, s.steps);

        auto next = midi.cbegin();
        const auto end = midi.cend();

        for (int i = 0; i < numSamples; ++i)
        {
            // 1. Keys
            for (; next != end && (*next).samplePosition <= i; ++next)
            {
                const auto msg = (*next).getMessage();
                const bool wasEmpty = numHeld == 0;
                trackKeys (msg);

                if (msg.isNoteOnOrOff())
                {
                    if (wasEmpty && numHeld > 0)
                        noteIndex = 0;
                }
                else if (! msg.isController() || msg.getControllerNumber() != 64)
                {
                    if (msg.isAllNotesOff() || msg.isAllSoundOff())
                        stopSounding (i);
                    output.addEvent (msg, i);
                }
            }

            // 2. Notes that have reached their length
            for (int n = 0; n < numSounding;)
            {
                if (--sounding[(size_t) n].samplesLeft <= 0)
                {
                    output.addEvent (juce::MidiMessage::noteOff (1, sounding[(size_t) n].note), i);
                    sounding[(size_t) n] = sounding[(size_t) --numSounding];
                }
                else
                    ++n;
            }

            // 3. Steps. The grid runs a few samples late, so that a chord written exactly on
            //    the beat has always arrived (or been released) before its step plays.
            const auto pos = GridPos::at (clock[i] - graceSamples * ppqPerSample, length, s.swing);
            if (! haveStep || pos.step != lastStep)
            {
                haveStep = true;
                lastStep = pos.step;
                lastStepPlayed = false;
            }

            // Playing slightly behind the beat still triggers the current step.
            if (! lastStepPlayed && numHeld > 0 && pos.sinceStart <= lateWindow)
            {
                lastStepPlayed = true;
                playStep (i, s, pos.patternStep (patternLength), stepSamples);
            }

            currentStep = numHeld > 0 ? pos.patternStep (patternLength) : -1;
        }

        midi.swapWith (output);
    }

    std::atomic<int> currentStep { -1 };   // read by the editor

private:
    struct Key      { int note, channel; float velocity; };
    struct Sounding { int note, samplesLeft; };

    void trackKeys (const juce::MidiMessage& msg)
    {
        if (msg.isNoteOn())
        {
            removeKey (msg.getNoteNumber());
            if (numHeld < maxKeys)
                held[(size_t) numHeld++] = { msg.getNoteNumber(), msg.getChannel(), msg.getFloatVelocity() };
        }
        else if (msg.isNoteOff())
            removeKey (msg.getNoteNumber());
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            numHeld = 0;
    }

    void removeKey (int note)
    {
        int out = 0;
        for (int i = 0; i < numHeld; ++i)
            if (held[(size_t) i].note != note)
                held[(size_t) out++] = held[(size_t) i];
        numHeld = out;
    }

    void stopSounding (int sample)
    {
        for (int n = 0; n < numSounding; ++n)
            output.addEvent (juce::MidiMessage::noteOff (1, sounding[(size_t) n].note), sample);
        numSounding = 0;
    }

    void startNote (int sample, const Key& key, int octave, float level, int lengthSamples)
    {
        int note = key.note + 12 * octave;
        while (note > 127) note -= 12;

        for (int n = 0; n < numSounding; ++n)
            if (sounding[(size_t) n].note == note)
                return;   // two keys folded onto the same note

        if (numSounding >= maxKeys)
            return;

        output.addEvent (juce::MidiMessage::noteOn (1, note, juce::jlimit (0.01f, 1.0f, key.velocity * level)), sample);
        sounding[(size_t) numSounding++] = { note, lengthSamples };
    }

    void playStep (int sample, const Settings& s, int patternStep, double stepSamples)
    {
        const float level = s.levels[(size_t) patternStep];
        if (level < 0.01f)
            return;   // a rest

        stopSounding (sample);
        const int length = juce::jmax (1, (int) (stepSamples * s.length));
        const int octaves = juce::jlimit (1, 4, s.octaves);

        if (s.mode == Chord)
        {
            const int octave = noteIndex++ % octaves;
            for (int i = 0; i < numHeld; ++i)
                startNote (sample, held[(size_t) i], octave, level, length);
            return;
        }

        auto keys = held;
        if (s.mode != AsPlayed)
            std::sort (keys.begin(), keys.begin() + numHeld, [] (const Key& a, const Key& b) { return a.note < b.note; });

        const int total = numHeld * octaves;
        int index = 0;
        switch (s.mode)
        {
            case Down:   index = total - 1 - noteIndex % total; break;
            case Random: index = random.nextInt (total); break;
            case UpDown:
            {
                const int cycle = juce::jmax (1, 2 * total - 2);
                const int p = noteIndex % cycle;
                index = p < total ? p : cycle - p;
                break;
            }
            default:     index = noteIndex % total; break;
        }
        ++noteIndex;
        startNote (sample, keys[(size_t) (index % numHeld)], index / numHeld, level, length);
    }

    static constexpr int maxKeys = 32;
    static constexpr double graceSamples = 8.0;

    double sampleRate = 44100.0;
    std::array<Key, maxKeys> held {};
    std::array<Sounding, maxKeys> sounding {};
    int numHeld = 0, numSounding = 0;
    int noteIndex = 0;
    juce::int64 lastStep = 0;
    bool haveStep = false, lastStepPlayed = false, wasOn = false;
    juce::Random random;
    juce::MidiBuffer output;
};

//==============================================================================
// Chops the sound into a rhythm by stepping its volume.
//==============================================================================
class TranceGate
{
public:
    struct Settings
    {
        bool on = false;
        int rate = 3, steps = maxSteps;
        float depth = 1.0f, smooth = 0.005f, swing = 0.0f;
        std::array<float, maxSteps> levels {};
    };

    void prepare (double newSampleRate) { sampleRate = newSampleRate; reset(); }
    void reset() { gain = 1.0f; currentStep = -1; }

    void process (float* left, float* right, const double* clock, int numSamples, const Settings& s)
    {
        if (! s.on && gain > 0.9999f)
        {
            gain = 1.0f;
            currentStep = -1;
            return;
        }

        const double length = stepLength (s.rate);
        const int patternLength = juce::jlimit (1, maxSteps, s.steps);
        // `smooth` is the time to get about 95% of the way to the next level
        const float coef = 1.0f - std::exp (-3.0f / (juce::jmax (0.001f, s.smooth) * (float) sampleRate));
        int step = -1;

        for (int i = 0; i < numSamples; ++i)
        {
            float target = 1.0f;
            if (s.on)
            {
                step = GridPos::at (clock[i], length, s.swing).patternStep (patternLength);
                target = 1.0f - s.depth * (1.0f - s.levels[(size_t) step]);
            }
            gain += (target - gain) * coef;
            left[i] *= gain;
            right[i] *= gain;
        }
        currentStep = step;
    }

    std::atomic<int> currentStep { -1 };   // read by the editor

private:
    double sampleRate = 44100.0;
    float gain = 1.0f;
};
} // namespace fh
