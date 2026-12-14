// Makes the demo video: plays a short original song on several copies of the plugin
// and draws their real windows, frame by frame.
//
// Usage: DemoVideo <song.wav> [first frame] [last frame]  > frames.bgra
// Frames are 1920x1080, 30 per second, 4 bytes per pixel.

#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/Presets.h"

#include <cstdio>
#include <iostream>
#if JUCE_WINDOWS
 #include <fcntl.h>
 #include <io.h>
#endif

constexpr double sampleRate = 48000.0, bpm = 124.0;
constexpr int fps = 30, block = 320, frameSamples = 1600, frameW = 1920, frameH = 1080, viewH = 900;
constexpr double stepSamples = sampleRate * 60.0 / bpm / 4.0;
constexpr int songBars = 20, totalFrames = 1250;

static double barSeconds (double bars) { return bars * 16.0 * stepSamples / sampleRate; }

struct Transport : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setPpqPosition ((double) sample / (stepSamples * 4.0));
        info.setIsPlaying (true);
        return info;
    }
    juce::int64 sample = 0;
};

struct Track
{
    Track (const char* presetName, float g, float d) : gain (g), duck (d)
    {
        processor.setPlayConfigDetails (0, 2, sampleRate, block);
        const auto& presets = fh::factoryPresets();
        for (size_t i = 0; i < presets.size(); ++i)
            if (juce::String (presets[i].name) == presetName)
            {
                processor.setCurrentProgram ((int) i);
                found = true;
            }
        if (! found) std::cerr << "No preset called " << presetName << "\n";
        processor.prepareToPlay (sampleRate, block);
    }

    // Position and length in sixteenths
    void note (int bar, double step, double length, int key, int velocity = 100)
    {
        const double on = (bar * 16 + step) * stepSamples;
        events.addEvent (juce::MidiMessage::noteOn (1, key, (juce::uint8) velocity), (int) on);
        events.addEvent (juce::MidiMessage::noteOff (1, key), (int) (on + length * stepSamples) - 40);
    }

    BarrWaveProcessor processor;
    juce::MidiBuffer events;
    float gain, duck;   // duck: how far the kick pushes this track down
    float peak = 0.0f;
    bool found = false;
};

struct Song
{
    Track kick { "Punchy Kick", 1.9f, 0.0f }, drums { "House Kit", 1.35f, 0.0f }, bass { "House Pluck Bass", 0.58f, 0.5f },
          piano { "Feel Good Piano Chords", 0.55f, 0.35f }, arp { "Sunrise Arp", 0.4f, 0.5f }, chords { "Pumping Chords", 0.55f, 0.0f },
          lead { "Sunset Lead", 0.62f, 0.3f }, vocal { "Vocal Chop", 1.6f, 0.0f }, sax { "Sunset Sax Lead", 1.1f, 0.0f }, riser { "Riser", 0.9f, 0.0f };
    std::vector<Track*> tracks { &kick, &drums, &bass, &piano, &arp, &chords, &lead, &vocal, &sax, &riser };

    Song()
    {
        const int voicing[4][4] = { { 57, 60, 64, 67 }, { 59, 62, 64, 67 }, { 60, 64, 67, 69 }, { 59, 62, 64, 67 } };   // F, G, Am, Em
        const int roots[4] = { 41, 43, 45, 40 };
        struct N { double step, length; int key; };
        const std::vector<N> hook[4] = { { { 0, 3, 76 }, { 3, 3, 79 }, { 6, 5, 81 }, { 12, 2, 79 }, { 14, 2, 76 } },
                                         { { 0, 3, 74 }, { 3, 3, 76 }, { 6, 7, 79 }, { 14, 2, 76 } },
                                         { { 0, 3, 84 }, { 3, 3, 83 }, { 6, 5, 81 }, { 12, 2, 79 }, { 14, 2, 81 } },
                                         { { 0, 6, 79 }, { 6, 4, 76 }, { 10, 5, 74 } } };

        for (int bar = 0; bar < songBars; ++bar)
        {
            const auto& chord = voicing[bar % 4];
            const bool groove = bar >= 4 && bar < 8, breakdown = bar == 8 || bar == 9, drop = bar >= 10 && bar < 18, outro = bar >= 18;

            for (int key : chord)
            {
                if (bar < 10)
                    for (auto& [step, length] : std::vector<std::pair<double, double>> { { 0, 3 }, { 3, 3 }, { 6, 4 }, { 10, 2 }, { 12, 3 } })
                        piano.note (bar, step, length, key, step == 0 ? 105 : 88);
                if (bar == 18) piano.note (bar, 0, 16, key, 95);
                if (bar == 19) piano.note (bar, 0, 16, key - (key == 59 || key == 62 ? -1 : 0), 90);   // ends on C
                if (groove || drop) arp.note (bar, 0, 16, key);
                if (drop) chords.note (bar, 0, 16, key);
            }

            if (groove || drop)
            {
                for (int beat = 0; beat < 4; ++beat)
                {
                    kick.note (bar, beat * 4, 3, 60, groove ? 100 : 118);
                    drums.note (bar, beat * 4 + 2, 1.5, 46, 80);
                    if (beat % 2 == 1) drums.note (bar, beat * 4, 2, 39, 110);
                }
                for (int step = 0; step < 16; ++step)
                    drums.note (bar, step, 0.9, 44, step % 4 == 2 ? 70 : 45);
                for (int step : { 2, 3, 6, 10, 11, 14 })
                    bass.note (bar, step, step == 2 || step == 10 ? 0.9 : 1.8, roots[bar % 4], step == 3 || step == 11 ? 85 : 110);
            }
            if (drop && bar % 4 == 3)
                for (int step : { 13, 15 }) drums.note (bar, step, 1, 41, 90);

            if (breakdown)
            {
                for (int step : { 0, 3, 6, 10, 12, 14 })
                    vocal.note (bar, step, 1.8, bar == 8 ? (step < 6 ? 64 : step < 12 ? 67 : 69) : (step < 6 ? 67 : step < 12 ? 64 : 62), 105);
                if (bar == 8) riser.note (bar, 0, 32, 60, 110);
                if (bar == 9)
                    for (int step = 0; step < 16; ++step)
                        if (step % 2 == 0 || step >= 8) drums.note (bar, step, 0.9, 38, 45 + step * 4);
            }

            if (drop)
                for (auto& n : hook[(bar - 10) % 4 == 0 ? 2 : (bar - 10) % 4 == 1 ? 3 : (bar - 10) % 4 == 2 ? 0 : 1])   // line up with the chords
                    lead.note (bar, n.step, n.length, n.key, 100);
            if (outro)
                for (auto& n : hook[bar == 18 ? 2 : 3])
                    sax.note (bar, n.step, n.length, n.key - 12, 100);
        }
    }
};

// What the camera shows, from one bar until the next shot
struct Shot
{
    double bar;
    Track* track;
    juce::Rectangle<float> view;   // part of the plugin window
    const char* caption;
};

static juce::Rectangle<float> centred (float x, float y, float width)
{
    return juce::Rectangle<float> (width, width * (float) viewH / (float) frameW).withCentre ({ x, y });
}

static float ease (double x)
{
    const auto t = (float) juce::jlimit (0.0, 1.0, x);
    return t * t * (3.0f - 2.0f * t);
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) return 1;
    const int firstFrame = argc > 2 ? juce::String (argv[2]).getIntValue() : 0;
    const int lastFrame = argc > 3 ? juce::String (argv[3]).getIntValue() : totalFrames;
   #if JUCE_WINDOWS
    _setmode (_fileno (stdout), _O_BINARY);
   #endif

    auto song = std::make_unique<Song>();
    Transport transport;
    for (auto* t : song->tracks) t->processor.setPlayHead (&transport);

    const auto whole = centred (600, 390, 1664), arpView = centred (358, 612, 760), gateView = centred (897, 636, 660),
               filterView = centred (398, 250, 830), instrumentView = centred (925, 132, 580), keysView = centred (270, 655, 570);
    const std::vector<Shot> shots {
        { 0.0,  &song->piano,  whole,          "" },
        { 2.0,  &song->piano,  whole,          "123 presets, from piano to drums" },
        { 4.0,  &song->arp,    arpView,        "Hold a chord. The arpeggiator plays it." },
        { 8.0,  &song->vocal,  instrumentView, "Vocals, guitars, sax and more built in" },
        { 10.0, &song->lead,   whole,          "Big leads for the drop" },
        { 12.0, &song->chords, gateView,       "Draw the pump with the trance gate" },
        { 14.0, &song->lead,   filterView,     "Drag the curves to shape the sound" },
        { 16.0, &song->drums,  keysView, "A drum on every key" },
        { 18.0, &song->sax,    whole,          "" } };

    juce::AudioBuffer<float> mix (2, totalFrames * frameSamples);
    mix.clear();
    juce::Image frame (juce::Image::ARGB, frameW, frameH, true, juce::SoftwareImageType());
    auto* cutoff = song->lead.processor.apvts.getParameter ("flt_cutoff");
    const float cutoffStart = cutoff->getValue();

    for (int f = 0; f < totalFrames; ++f)
    {
        const double seconds = (double) f / fps, bar = seconds / barSeconds (1.0);

        // The filter shot: close the filter, then open it up
        if (bar >= 14.0 && bar < 16.0)
        {
            const double x = (bar - 14.0) / 2.0;
            const float low = cutoff->convertTo0to1 (500.0f), high = cutoff->convertTo0to1 (9000.0f);
            cutoff->setValueNotifyingHost (x < 0.3 ? juce::jmap (ease (x / 0.3), cutoffStart, low) : juce::jmap (ease ((x - 0.3) / 0.6), low, high));
        }

        // Sound ---------------------------------------------------------------
        for (int b = 0; b < frameSamples / block; ++b)
        {
            const int start = f * frameSamples + b * block;
            transport.sample = start;
            for (auto* t : song->tracks)
            {
                juce::AudioBuffer<float> audio (2, block);
                audio.clear();
                juce::MidiBuffer midi;
                midi.addEvents (t->events, start, block, -start);
                t->processor.processBlock (audio, midi);
                t->peak = juce::jmax (t->peak, audio.getMagnitude (0, block));

                for (int i = 0; i < block; ++i)
                {
                    float g = t->gain;
                    const double step = (start + i) / stepSamples;
                    if ((step >= 64 && step < 128) || (step >= 160 && step < 288))
                        g *= 1.0f - t->duck * (1.0f - ease (std::fmod (step, 4.0) / 2.6));
                    for (int ch = 0; ch < 2; ++ch)
                        mix.addSample (ch, start + i, audio.getSample (ch, i) * g);
                }
            }
        }

        if (f < firstFrame || f >= lastFrame)
            continue;

        // Picture ---------------------------------------------------------------
        size_t s = 0;
        while (s + 1 < shots.size() && shots[s + 1].bar <= bar + 1.0e-6) ++s;
        const auto& shot = shots[s];
        const double shotSeconds = seconds - barSeconds (shot.bar);
        const double shotLength = barSeconds ((s + 1 < shots.size() ? shots[s + 1].bar : songBars + 1.5) - shot.bar);

        // Start wide and move in, so you can see where each panel is
        const float move = ease ((shotSeconds - 0.35) / 0.9);
        auto view = juce::Rectangle<float>::leftTopRightBottom (juce::jmap (move, whole.getX(), shot.view.getX()), juce::jmap (move, whole.getY(), shot.view.getY()),
                                                                juce::jmap (move, whole.getRight(), shot.view.getRight()), juce::jmap (move, whole.getBottom(), shot.view.getBottom()));

        juce::Graphics g (frame);
        g.fillAll (theme::background);
        {
            // A fresh window every frame shows exactly the plugin's current state
            BarrWaveLookAndFeel lnf;
            MainPanel panel (shot.track->processor);
            panel.setLookAndFeel (&lnf);
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (0, 0, frameW, viewH);
            g.addTransform (juce::AffineTransform::translation (-view.getX(), -view.getY()).scaled ((float) frameW / view.getWidth()));
            panel.paintEntireComponent (g, true);
            panel.setLookAndFeel (nullptr);
        }

        const bool title = s == 0, ending = s + 1 == shots.size();
        if (title || ending)
        {
            // Opening and closing cards sit over the dimmed plugin
            const float in = title ? 1.0f - ease ((shotSeconds - shotLength + 0.5) / 0.5) : ease ((shotSeconds - 1.9) / 0.6);
            const float rise = title ? ease (shotSeconds / 0.5) : in;
            g.setColour (theme::background.withAlpha (0.86f * in));
            g.fillRect (0, 0, frameW, frameH);
            g.setColour (theme::text.withAlpha (in * rise));
            g.setFont (theme::font (230.0f, true));
            g.drawText ("BarrWave", 0, 330, frameW, 240, juce::Justification::centred);
            g.setFont (theme::font (62.0f));
            g.setColour (theme::sun.withAlpha (in * rise));
            g.drawText (title ? "A synth for melodic house" : "Free and open source", 0, 590, frameW, 80, juce::Justification::centred);
            if (ending)
            {
                g.setFont (theme::font (44.0f));
                g.setColour (theme::dim.withAlpha (in * rise));
                g.drawText ("VST3 plugin for FL Studio and other DAWs", 0, 690, frameW, 60, juce::Justification::centred);
            }
        }
        else
        {
            const float in = ease (shotSeconds / 0.35);
            g.setColour (theme::panel);
            g.fillRect (0, viewH, frameW, frameH - viewH);
            g.setColour (theme::text.withAlpha (in));
            g.setFont (theme::font (66.0f, true));
            g.drawText (shot.caption, 70, viewH, 1380, frameH - viewH, juce::Justification::centredLeft);
            const auto& preset = fh::factoryPresets()[(size_t) shot.track->processor.getCurrentProgram()];
            g.setFont (theme::font (32.0f));
            g.setColour (theme::dim.withAlpha (in));
            g.drawText (preset.category, 1400, viewH + 42, 450, 40, juce::Justification::centredRight);
            g.setFont (theme::font (42.0f));
            g.setColour (theme::sun.withAlpha (in));
            g.drawText (preset.name, 1300, viewH + 84, 550, 52, juce::Justification::centredRight);
        }

        // Fade to the background colour at the very end
        const float out = ease ((seconds - (double) totalFrames / fps + 0.8) / 0.7);
        if (out > 0.0f)
        {
            g.setColour (theme::background.withAlpha (out));
            g.fillRect (0, 0, frameW, frameH);
        }

        const juce::Image::BitmapData pixels (frame, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < frameH; ++y)
            std::fwrite (pixels.getLinePointer (y), 4, (size_t) frameW, stdout);
    }

    // Master: gentle limiting, fade, then write
    const int total = mix.getNumSamples();
    mix.applyGain (1.25f);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < total; ++i)
            mix.setSample (ch, i, std::tanh (mix.getSample (ch, i)));
    mix.applyGainRamp (total - (int) (sampleRate * 1.8), (int) (sampleRate * 1.8), 1.0f, 0.0f);
    std::cerr << "Mix peak " << mix.getMagnitude (0, total) << "\n";
    mix.applyGain (0.89f / mix.getMagnitude (0, total));
    for (auto* t : song->tracks)
        std::cerr << t->processor.getProgramName (t->processor.getCurrentProgram()) << "  peak in mix " << t->peak * t->gain << "\n";

    auto file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
    if (stream == nullptr) return 1;
    if (auto* writer = juce::WavAudioFormat().createWriterFor (stream.get(), sampleRate, 2, 24, {}, 0))
    {
        stream.release();
        std::unique_ptr<juce::AudioFormatWriter> w (writer);
        w->writeFromAudioSampleBuffer (mix, 0, total);
    }
    for (auto* t : song->tracks) t->processor.setPlayHead (nullptr);
    return 0;
}
