# BarrWave

A free, open-source hybrid synthesizer plugin (VST3) for FL Studio and other DAWs.
It combines an analog-style synth with an instrument and sample player, and it is made for melodic house.

[![BarrWave demo: the arpeggiator and the trance gate playing](docs/demo.gif)](docs/demo.mp4)

**[Watch the 40-second demo with sound](docs/demo.mp4).** Every sound in it comes from BarrWave.

![The BarrWave window](docs/screenshot.png)

## Features

- **2 oscillators**: saw, square, triangle, sine and noise, with up to 8 unison voices, detune and stereo spread. The waveforms are band-limited, so they stay clean on high notes.
- **Instrument layer**: 25 built-in sounds, including piano, guitars, saxophone, brass, strings, vocals and drums, plus a drum kit with a different drum on every key. Or load your own WAV, AIFF, FLAC or OGG file. You can also drag a file onto the plugin window.
- **Filter**: low-pass, band-pass or high-pass, with resonance, envelope amount and key tracking. The mod wheel opens it up.
- **2 envelopes**: one for volume (amp) and one for the filter.
- **LFO**: modulates the cutoff and pitch.
- **Voice controls**: glide, pitch-bend range and velocity sensitivity. Up to 16 notes play at once.
- **Arpeggiator**: up, down, up-down, random, as played or chord, over 1 to 4 octaves. Draw how hard each of the 16 steps plays.
- **Trance gate**: draw a 16-step rhythm for the volume. Includes ready-made trance, offbeat and sidechain-pump rhythms.
- **Tempo sync**: the arpeggiator and gate lock to your song's beat. The delay can too.
- **Effects**: chorus, ping-pong delay and reverb, with a soft clipper on the output.
- **123 factory presets** in 15 categories: Drums, Basses, Arps, Vocals, Chords, Plucks, Guitars, Sax & Brass, Leads, Keys, Pads, Strings & Flutes, Mallets & Bells, Gates & Pumps and Effects.
- **Resizable window**: drag the corner. Hover over any control to see what it does.

All built-in instruments are synthesised in code, not recorded, so they are free to use and share. They sound like a synth's version of the real thing. For realistic vocals or saxophone, load a recording into the instrument layer.

### Drum kit keys

| Key | Drum | Key | Drum |
| --- | --- | --- | --- |
| C | Kick | F# | Closed hat |
| C# | Rimshot | G | Conga |
| D | Snare | G# | Shaker |
| D# | Clap | A | High conga |
| E | High snare | A# | Open hat |
| F | Low conga | B | High kick |

Drum presets that start with **Loop** play a beat while you hold one key.

## Quick start for melodic house

1. Set your song to about 122 to 126 BPM.
2. Hold a chord with **Pumping Chords** for the sidechain feel without a compressor.
3. Hold the same chord on a second BarrWave with **Arp Pluck**.
4. Hold the chord's lowest note on a third one with **Offbeat Bass**.
5. Play the melody with **Sunset Lead** or **Whistle Lead**.

## Download

**[Download BarrWave for Windows](https://github.com/Wls-barr17/BarrWave-free-flstudio-plugin/releases/latest)** (`BarrWave-Windows.zip`). It contains the VST3 plugin and `BarrWave.exe`, which plays without a DAW.

**[Download BarrWave for Linux (beta)](https://github.com/Wls-barr17/BarrWave-free-flstudio-plugin/releases/latest)** (`BarrWave-Linux.zip`). It works in native Linux DAWs and has had little testing. See `INSTALL-LINUX.txt` in the download.

Windows may warn you about an unknown publisher when you open `BarrWave.exe`, because the file isn't signed.

## Install in FL Studio (Windows)

1. Unzip the download. Copy the **BarrWave.vst3** folder to `C:\Program Files\Common Files\VST3`.
2. In FL Studio, open **Options > Manage plugins** and click **Find plugins**.
3. Add **BarrWave** from the plugin list (Generators) to the Channel Rack.

> **Linux:** FL Studio has no native Linux version. If you run FL Studio on Linux through Wine, use the **Windows** build and copy it into Wine's `C:\Program Files\Common Files\VST3`. The Linux build works in native Linux DAWs such as Bitwig, REAPER and Ardour.

## Build it on your own computer

**Windows**

1. Install [Visual Studio Community](https://visualstudio.microsoft.com/vs/community/) (2022 or 2026). In the installer, tick **Desktop development with C++**.
2. Install [Git for Windows](https://git-scm.com/download/win).
3. Double-click `build-windows.bat`.

The first build downloads JUCE and takes 5 to 10 minutes.

**Linux (Ubuntu/Debian)**

```bash
bash build-linux.sh
```

This installs the build tools, builds the plugin and copies it to `~/.vst3`.

## Project layout

| File | What it does |
| --- | --- |
| `Source/Parameters.h` | Every knob: its name, range and default |
| `Source/DSP.h` | Oscillators, filter and the first three built-in sounds |
| `Source/Instruments.h` | Generators for the other instruments and the drums |
| `Source/SynthVoice.h` | One playing note: oscillators, sample, filter and envelopes |
| `Source/Sequencer.h` | Arpeggiator and trance gate |
| `Source/PluginProcessor.cpp` | Plugin core: MIDI, LFO, effects, presets and save/load |
| `Source/PluginEditor.cpp` | The on-screen panel |
| `Source/Presets.h` | Factory presets |
| `tests/RenderTest.cpp` | Loads the built plugin, renders every preset to WAV and checks for silence or errors. Also tests the arpeggiator and gate |
| `tests/UiSnapshot.cpp` | Draws the plugin window to a PNG |
| `tools/DemoVideo.cpp` | Plays the demo song and draws the video frames |

To add a preset, copy one of the entries in `Source/Presets.h`, give it a unique name, change its values, then rebuild.

To build the tests, run `build-windows.bat -DBARRWAVE_TESTS=ON`, then `cmake --build build --config Release --target RenderTest UiSnapshot`.

## Licence

BarrWave is free and open-source software under the [GNU AGPLv3](https://www.gnu.org/licenses/agpl-3.0.html), which matches the free licence of [JUCE](https://juce.com), the framework it is built with. You can use, change and share it. If you share a changed version, you must share its source code under the same licence. Music you make with it is entirely yours.

See [LICENSE](LICENSE) for the full text and [NOTICE](NOTICE) for the copyright notice.
