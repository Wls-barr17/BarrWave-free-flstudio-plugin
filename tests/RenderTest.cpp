// Loads the built BarrWave.vst3, plays a short phrase with every factory
// preset and writes one WAV per preset. Prints peak / RMS and fails on NaN.
//
// Usage: RenderTest <path/to/BarrWave.vst3> <output folder>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "../Source/Sequencer.h"
#include "../Source/Instruments.h"

#include <iostream>
#include <map>

// Pretends to be a DAW playing at a fixed tempo
struct TestPlayHead : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setPpqPosition ((double) sample * bpm / (60.0 * sr));
        info.setTimeInSamples (sample);
        info.setIsPlaying (playing);
        return info;
    }
    double bpm = 124.0, sr = 48000.0;
    juce::int64 sample = 0;
    bool playing = true;
};

struct ArpNote { int start, note, length; };

// Runs the arpeggiator on its own and returns the notes it played.
static std::vector<ArpNote> runArp (const fh::Arpeggiator::Settings& s, std::vector<std::pair<int, juce::MidiMessage>> keys,
                                    int total, int block, bool& stuck)
{
    const double sr = 48000.0, inc = 120.0 / (60.0 * sr);   // 120 BPM: a 16th is 6000 samples
    fh::Arpeggiator arp;
    arp.prepare (sr);
    std::vector<ArpNote> notes;
    std::map<int, size_t> open;

    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        std::vector<double> clock ((size_t) n);
        for (int i = 0; i < n; ++i) clock[(size_t) i] = (pos + i) * inc;
        juce::MidiBuffer midi;
        for (auto& [t, m] : keys)
            if (t >= pos && t < pos + n) midi.addEvent (m, t - pos);
        arp.process (midi, clock.data(), inc, n, s);
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn())
            {
                open[m.getNoteNumber()] = notes.size();
                notes.push_back ({ pos + meta.samplePosition, m.getNoteNumber(), 0 });
            }
            else if (m.isNoteOff() && open.count (m.getNoteNumber()))
            {
                auto& note = notes[open[m.getNoteNumber()]];
                note.length = pos + meta.samplePosition - note.start;
                open.erase (m.getNoteNumber());
            }
        }
    }
    stuck = ! open.empty();
    return notes;
}

static bool testArpeggiator()
{
    bool ok = true;
    auto check = [&ok] (bool condition, const char* what)
    {
        std::cout << (condition ? "  pass  " : "  FAIL  ") << what << "\n";
        ok = ok && condition;
    };
    auto pitches = [] (const std::vector<ArpNote>& notes)
    {
        std::vector<int> out;
        for (auto& n : notes) out.push_back (n.note);
        return out;
    };
    using M = juce::MidiMessage;
    const juce::uint8 v = 100;
    using Ints = std::vector<int>;
    // C E G held for two beats, pressed and released exactly on the grid
    const std::vector<std::pair<int, M>> chord { { 0, M::noteOn (1, 64, v) }, { 0, M::noteOn (1, 60, v) }, { 0, M::noteOn (1, 67, v) },
                                                 { 48000, M::noteOff (1, 64) }, { 48000, M::noteOff (1, 60) }, { 48000, M::noteOff (1, 67) } };
    fh::Arpeggiator::Settings s;
    s.on = true;
    s.levels.fill (1.0f);
    bool stuck = false;

    for (int block : { 1, 64, 441, 512, 6000 })
    {
        s.mode = fh::Arpeggiator::Up;
        auto up = runArp (s, chord, 96000, block, stuck);
        bool timing = true;
        for (size_t i = 0; i < up.size(); ++i)
            timing = timing && std::abs (up[i].start - (int) i * 6000) <= 10 && std::abs (up[i].length - 3000) <= 1;
        check (pitches (up) == Ints { 60, 64, 67, 60, 64, 67, 60, 64 } && ! stuck && timing,
               ("up, 8 sixteenths on the grid, block " + std::to_string (block)).c_str());
    }

    s.mode = fh::Arpeggiator::Down;
    check (pitches (runArp (s, chord, 96000, 512, stuck)) == Ints { 67, 64, 60, 67, 64, 60, 67, 64 } && ! stuck, "down");
    s.mode = fh::Arpeggiator::UpDown;
    check (pitches (runArp (s, chord, 96000, 512, stuck)) == Ints { 60, 64, 67, 64, 60, 64, 67, 64 } && ! stuck, "up-down");
    s.mode = fh::Arpeggiator::AsPlayed;
    check (pitches (runArp (s, chord, 96000, 512, stuck)) == Ints { 64, 60, 67, 64, 60, 67, 64, 60 } && ! stuck, "as played");
    s.mode = fh::Arpeggiator::Chord;
    check (runArp (s, chord, 96000, 512, stuck).size() == 24 && ! stuck, "chord plays all notes");
    s.mode = fh::Arpeggiator::Up;
    s.octaves = 2;
    check (pitches (runArp (s, chord, 96000, 512, stuck)) == Ints { 60, 64, 67, 72, 76, 79, 60, 64 } && ! stuck, "two octaves");
    s.octaves = 1;
    s.length = 1.0f;
    check (runArp (s, chord, 96000, 512, stuck).size() == 8 && ! stuck, "full length leaves no stuck notes");
    s.length = 0.5f;
    s.levels[1] = 0.0f;
    check (runArp (s, chord, 96000, 512, stuck).size() == 7 && ! stuck, "silent step is a rest");
    s.levels[1] = 1.0f;
    s.swing = 0.5f;
    {
        auto notes = runArp (s, chord, 96000, 512, stuck);
        check (notes.size() == 8 && std::abs (notes[1].start - 7500) <= 10 && std::abs (notes[2].start - 12000) <= 10, "swing delays every second step");
    }
    s.swing = 0.0f;
    const std::vector<std::pair<int, M>> late { { 24480, M::noteOn (1, 60, v) }, { 40000, M::noteOff (1, 60) } };
    {
        auto notes = runArp (s, late, 96000, 512, stuck);
        check (notes.size() == 3 && notes[0].start == 24480 && ! stuck, "a slightly late key still catches its step");
    }
    return ok;
}

// Every melodic instrument must be in tune, and every held one must loop without a click.
static bool testInstruments()
{
    bool ok = true;
    const auto started = juce::Time::getMillisecondCounterHiRes();
    const auto& bank = fh::builtin::bank();
    std::cout << "Instruments (built in " << juce::roundToInt (juce::Time::getMillisecondCounterHiRes() - started) << " ms)\n";

    for (int s = 0; s < fh::srcKick; ++s)
    {
        const auto& b = bank[(size_t) s]->buffer;
        const float* x = b.getReadPointer (0);

        // Measure the pitch over several cycles with autocorrelation
        const int from = s == fh::srcVocalChop ? 7000 : 12000, window = 6000, cycles = 8;
        const double expected = cycles * 48000.0 / 261.6256;
        auto correlation = [&] (int lag)
        {
            double sum = 0.0, power = 1.0e-9;
            for (int i = from; i < from + window; ++i) { sum += (double) x[i] * x[i + lag]; power += (double) x[i + lag] * x[i + lag]; }
            return sum / std::sqrt (power);
        };
        int best = (int) (expected * 0.97);
        for (int lag = best; lag < expected * 1.03; ++lag)
            if (correlation (lag) > correlation (best)) best = lag;
        const double a = correlation (best - 1), c = correlation (best), d = correlation (best + 1);
        const double lag = best + 0.5 * (a - d) / (a - 2.0 * c + d);
        const double cents = 1200.0 * std::log2 (expected / lag);

        // The step across the loop point, compared with the biggest step inside the sound
        float seam = 0.0f, inside = 1.0e-6f;
        const int n = b.getNumSamples(), loop = bank[(size_t) s]->loopStart;
        if (loop > 0)
        {
            for (int i = loop; i < n - 1; ++i) inside = juce::jmax (inside, std::abs (x[i + 1] - x[i]));
            seam = std::abs (x[loop] - x[n - 1]);
        }
        const bool good = std::abs (cents) < 25.0 && seam <= inside * 1.2f;
        std::cout << (good ? "  pass  " : "  FAIL  ") << bank[(size_t) s]->name.paddedRight (' ', 18)
                  << juce::String (cents, 1) << " cents" << (loop > 0 ? ",  loop step " + juce::String (seam / inside, 2) : juce::String()) << "\n";
        ok = ok && good;
    }
    return ok;
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;

    if (argc < 3)
    {
        std::cout << "Usage: RenderTest <plugin.vst3> <outdir>\n";
        return 1;
    }

    std::cout << "Arpeggiator\n";
    bool unitOk = testArpeggiator();
    unitOk = testInstruments() && unitOk;

    const juce::File pluginFile (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    const juce::File outDir (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    outDir.createDirectory();

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, pluginFile.getFullPathName());
    if (found.isEmpty())
    {
        std::cout << "No plugin found in " << pluginFile.getFullPathName() << "\n";
        return 1;
    }

    const double sr = 48000.0;
    const int block = 512;
    juce::String error;
    auto plugin = format.createInstanceFromDescription (*found[0], sr, block, error);
    if (plugin == nullptr)
    {
        std::cout << "Failed to load: " << error << "\n";
        return 1;
    }

    std::cout << "Loaded " << plugin->getName() << " with " << plugin->getParameters().size()
              << " parameters and " << plugin->getNumPrograms() << " presets\n";

    plugin->setPlayConfigDetails (0, 2, sr, block);
    plugin->prepareToPlay (sr, block);
    TestPlayHead playHead;
    plugin->setPlayHead (&playHead);

    // Test the editor can be created and destroyed
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (plugin->createEditorIfNeeded());
        std::cout << "Editor: " << (ed ? juce::String (ed->getWidth()) + "x" + juce::String (ed->getHeight()) : "none") << "\n";
        if (ed != nullptr)
        {
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::PNGImageFormat png;
            auto f = outDir.getChildFile ("editor.png");
            f.deleteFile();
            juce::FileOutputStream os (f);
            png.writeImageToStream (img, os);
        }
    }

    // A phrase: chord, then a melody line, 4 seconds + 2 s tail
    struct Note { double start, len; int note; };
    const std::vector<Note> phrase { { 0.0, 1.5, 48 }, { 0.0, 1.5, 55 }, { 0.0, 1.5, 60 }, { 0.0, 1.5, 64 },
                                     { 1.6, 0.25, 72 }, { 1.9, 0.25, 74 }, { 2.2, 0.25, 76 }, { 2.5, 0.25, 79 },
                                     { 2.8, 1.0, 84 }, { 2.8, 1.0, 36 } };
    const int total = (int) (sr * 6.0);

    juce::WavAudioFormat wav;
    bool ok = unitOk;

    for (int prog = 0; prog < plugin->getNumPrograms(); ++prog)
    {
        plugin->setCurrentProgram (prog);
        plugin->reset();

        juce::AudioBuffer<float> out (2, total);
        out.clear();

        for (int pos = 0; pos < total; pos += block)
        {
            const int n = juce::jmin (block, total - pos);
            juce::MidiBuffer midi;
            for (auto& nt : phrase)
            {
                const int on = (int) (nt.start * sr), off = (int) ((nt.start + nt.len) * sr);
                if (on >= pos && on < pos + n)   midi.addEvent (juce::MidiMessage::noteOn (1, nt.note, (juce::uint8) 100), on - pos);
                if (off >= pos && off < pos + n) midi.addEvent (juce::MidiMessage::noteOff (1, nt.note), off - pos);
            }
            juce::AudioBuffer<float> chunk (2, n);
            chunk.clear();
            playHead.sample = pos;
            plugin->processBlock (chunk, midi);
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom (ch, pos, chunk, ch, 0, n);
        }

        bool nan = false;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < total; ++i)
                if (! std::isfinite (out.getSample (ch, i))) nan = true;

        const float peak = out.getMagnitude (0, total);
        const float rms = out.getRMSLevel (0, 0, total);
        const auto name = plugin->getProgramName (prog);
        std::cout << juce::String (prog).paddedLeft (' ', 2) << "  " << name.paddedRight (' ', 34)
                  << " peak " << juce::String (peak, 3) << "  rms " << juce::String (rms, 4)
                  << (nan ? "  NaN!" : "") << (peak < 0.001f ? "  SILENT!" : "") << "\n";
        ok = ok && ! nan && peak >= 0.001f;

        auto file = outDir.getChildFile (juce::String (prog).paddedLeft ('0', 2) + " " + name + ".wav");
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
        if (auto* writer = wav.createWriterFor (stream.get(), sr, 2, 24, {}, 0))
        {
            stream.release();
            std::unique_ptr<juce::AudioFormatWriter> w (writer);
            w->writeFromAudioSampleBuffer (out, 0, total);
        }
    }

    // The gate must be audible: silent on the beat, loud at the end of it
    for (int prog = 0; prog < plugin->getNumPrograms(); ++prog)
    {
        if (! plugin->getProgramName (prog).endsWith ("Pumping Chords"))
            continue;
        plugin->setCurrentProgram (prog);
        plugin->reset();
        const double beat = 60.0 / playHead.bpm * sr;
        float quiet = 0.0f, loud = 0.0f;
        for (int pos = 0; pos < (int) (beat * 8.0); pos += 64)
        {
            juce::MidiBuffer midi;
            if (pos == 0)
                for (int n : { 48, 55, 60, 64 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
            juce::AudioBuffer<float> chunk (2, 64);
            chunk.clear();
            playHead.sample = pos;
            plugin->processBlock (chunk, midi);
            const double phase = std::fmod (pos / beat, 1.0);
            if (pos > beat * 2.0 && phase > 0.15 && phase < 0.24) quiet = juce::jmax (quiet, chunk.getRMSLevel (0, 0, 64));
            if (pos > beat * 2.0 && phase > 0.85)                 loud = juce::jmax (loud, chunk.getRMSLevel (0, 0, 64));
        }
        const bool pumps = loud > quiet * 2.0f;
        std::cout << "Gate: quiet " << quiet << ", loud " << loud << (pumps ? "  pass\n" : "  FAIL\n");
        ok = ok && pumps;
    }

    // State save / restore round trip
    juce::MemoryBlock state;
    plugin->setCurrentProgram (3);
    plugin->getStateInformation (state);
    plugin->setCurrentProgram (0);
    plugin->setStateInformation (state.getData(), (int) state.getSize());
    std::cout << "State: " << state.getSize() << " bytes, restored program = " << plugin->getCurrentProgram() << "\n";

    plugin->setPlayHead (nullptr);
    plugin->releaseResources();
    plugin.reset();

    std::cout << (ok ? "ALL OK\n" : "PROBLEMS FOUND\n");
    return ok ? 0 : 2;
}
