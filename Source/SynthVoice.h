#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Instruments.h"
#include "Parameters.h"

namespace fh
{
//==============================================================================
// Everything a voice needs from the processor. Filled once by the processor.
//==============================================================================
struct SharedState
{
    struct OscParams
    {
        std::atomic<float>* wave = nullptr, *oct = nullptr, *semi = nullptr, *fine = nullptr, *level = nullptr,
                          * voices = nullptr, *detune = nullptr, *spread = nullptr;
    };

    OscParams osc[2];

    std::atomic<float>* smpSource = nullptr, *smpLevel = nullptr, *smpRoot = nullptr, *smpTune = nullptr,
                      * smpLoop = nullptr, *smpStart = nullptr;
    std::atomic<float>* fltMode = nullptr, *fltCutoff = nullptr, *fltRes = nullptr, *fltEnv = nullptr, *fltKey = nullptr;
    std::atomic<float>* ampA = nullptr, *ampD = nullptr, *ampS = nullptr, *ampR = nullptr;
    std::atomic<float>* fenvA = nullptr, *fenvD = nullptr, *fenvS = nullptr, *fenvR = nullptr;
    std::atomic<float>* lfoCutoff = nullptr, *lfoPitch = nullptr;
    std::atomic<float>* glide = nullptr, *bendRange = nullptr, *velSens = nullptr;

    // Per-block data written by the processor on the audio thread
    const float* lfo = nullptr;        // one LFO value (-1..1) per sample of the current block
    float modWheel = 0.0f;             // 0..1
    float lastNote = -1.0f;            // for glide
    SamplePtr userSample;              // may be null
};

class HybridSound : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

//==============================================================================
class HybridVoice : public juce::SynthesiserVoice
{
public:
    explicit HybridVoice (SharedState& s) : shared (s), rng (juce::Random::getSystemRandom().nextInt()) {}

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<HybridSound*> (s) != nullptr; }

    void setCurrentPlaybackSampleRate (double newRate) override
    {
        SynthesiserVoice::setCurrentPlaybackSampleRate (newRate);
        if (newRate > 0)
        {
            ampEnv.setSampleRate (newRate);
            filterEnv.setSampleRate (newRate);
        }
    }

    void startNote (int midiNote, float velocity, juce::SynthesiserSound*, int pitchWheel) override
    {
        targetNote = (float) midiNote;

        const float glideTime = shared.glide->load();
        currentNote = (glideTime > 0.0005f && shared.lastNote >= 0.0f) ? shared.lastNote : targetNote;
        shared.lastNote = targetNote;

        const float sens = shared.velSens->load();
        velocityGain = 1.0f - sens * (1.0f - velocity);
        pitchWheelMoved (pitchWheel);

        for (auto& o : oscs) o.reset (rng);
        filter.reset();

        // Pick the sample for this note and keep a reference while it plays
        const int src = (int) shared.smpSource->load();
        sampleRoot = 60.0f;
        if (src == srcDrumKit)
        {
            // Every key is a different drum, always played at its own pitch
            const auto& piece = drumKitMap[(size_t) (midiNote % 12)];
            sample = builtin::bank()[(size_t) piece.source];
            sampleRoot = (float) midiNote - piece.semitones;
        }
        else if (src >= srcUserFile)
        {
            sample = shared.userSample;
            sampleRoot = shared.smpRoot->load();
        }
        else
            sample = builtin::bank()[(size_t) src];

        samplePos = sample != nullptr ? (double) shared.smpStart->load() * sample->buffer.getNumSamples() : 0.0;
        samplePlaying = sample != nullptr && sample->buffer.getNumSamples() > 1;

        updateEnvelopes();
        ampEnv.noteOn();
        filterEnv.noteOn();
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff)
        {
            ampEnv.noteOff();
            filterEnv.noteOff();
        }
        else
        {
            ampEnv.reset();
            filterEnv.reset();
            sample.reset();
            clearCurrentNote();
        }
    }

    void pitchWheelMoved (int value) override
    {
        bend = ((float) value - 8192.0f) / 8192.0f;   // -1..1
    }

    void controllerMoved (int, int) override {}

    using SynthesiserVoice::renderNextBlock;

    void renderNextBlock (juce::AudioBuffer<float>& out, int startSample, int numSamples) override
    {
        if (! isVoiceActive())
            return;

        updateEnvelopes();

        const double sr = getSampleRate();
        auto* outL = out.getWritePointer (0);
        auto* outR = out.getNumChannels() > 1 ? out.getWritePointer (1) : nullptr;

        // Read parameters once per block
        Wave waves[2];
        float oscLevel[2], oscOffset[2], detune[2], spread[2];
        int unison[2];
        for (int i = 0; i < 2; ++i)
        {
            auto& p = shared.osc[i];
            waves[i] = (Wave) (int) p.wave->load();
            oscLevel[i] = p.level->load();
            oscOffset[i] = 12.0f * p.oct->load() + p.semi->load() + 0.01f * p.fine->load();
            unison[i] = (int) p.voices->load();
            detune[i] = p.detune->load();
            spread[i] = p.spread->load();
        }

        const float smpLevel = shared.smpLevel->load();
        const float smpTune = shared.smpTune->load();
        const bool smpLoop = shared.smpLoop->load() > 0.5f;
        const float smpStart = shared.smpStart->load();

        const auto fMode = (SVFilter::Mode) (int) shared.fltMode->load();
        const float baseCutoff = shared.fltCutoff->load();
        const float res = shared.fltRes->load();
        const float envAmt = shared.fltEnv->load();
        const float keyTrack = shared.fltKey->load();
        const float lfoCut = shared.lfoCutoff->load();
        const float lfoPitch = shared.lfoPitch->load();
        const float bendSemis = bend * shared.bendRange->load();

        const float glideTime = shared.glide->load();
        const float glideCoef = glideTime > 0.0005f ? 1.0f - std::exp (-1.0f / (glideTime * 0.25f * (float) sr)) : 1.0f;

        constexpr int controlRate = 32;

        for (int pos = 0; pos < numSamples; pos += controlRate)
        {
            const int chunk = juce::jmin (controlRate, numSamples - pos);
            const int idx = startSample + pos;
            const float lfo = shared.lfo != nullptr ? shared.lfo[idx] : 0.0f;

            // Glide toward the target note
            for (int i = 0; i < chunk; ++i)
                currentNote += (targetNote - currentNote) * glideCoef;
            if (std::abs (targetNote - currentNote) < 0.001f) currentNote = targetNote;

            const float notePitch = currentNote + bendSemis + lfo * lfoPitch;

            for (int o = 0; o < 2; ++o)
                if (oscLevel[o] > 0.0f)
                    oscs[o].setPitch (juce::MidiMessage::getMidiNoteInHertz (0) * std::pow (2.0, (notePitch + oscOffset[o]) / 12.0),
                                      sr, unison[o], detune[o], spread[o]);

            // Filter cutoff in octaves around the knob value
            const float fenv = filterEnvValue;
            const float octaves = envAmt * 8.0f * fenv
                                + lfoCut * 4.0f * lfo
                                + keyTrack * (notePitch - 60.0f) / 12.0f
                                + shared.modWheel * 3.0f;
            filter.set (baseCutoff * std::pow (2.0f, octaves), res, sr);

            // Sample playback speed
            double sampleInc = 0.0;
            if (samplePlaying && smpLevel > 0.0f)
                sampleInc = (sample->sampleRate / sr) * std::pow (2.0, (notePitch + smpTune - sampleRoot) / 12.0);

            for (int i = 0; i < chunk; ++i)
            {
                float l = 0.0f, r = 0.0f;

                for (int o = 0; o < 2; ++o)
                {
                    if (oscLevel[o] <= 0.0f) continue;
                    float ol, orr;
                    oscs[o].process (waves[o], rng, ol, orr);
                    l += ol * oscLevel[o];
                    r += orr * oscLevel[o];
                }

                if (sampleInc > 0.0)
                {
                    float sl, sr2;
                    readSample (sl, sr2, smpLoop, smpStart);
                    l += sl * smpLevel;
                    r += sr2 * smpLevel;
                    advanceSample (sampleInc, smpLoop, smpStart);
                }

                filterEnvValue = filterEnv.getNextSample();
                const float amp = ampEnv.getNextSample() * velocityGain * 0.5f;

                l = filter.process (l, 0, fMode) * amp;
                r = filter.process (r, 1, fMode) * amp;

                outL[idx + i] += l;
                if (outR != nullptr) outR[idx + i] += r;
            }

            if (! ampEnv.isActive())
            {
                sample.reset();
                clearCurrentNote();
                break;
            }
        }
    }

private:
    void updateEnvelopes()
    {
        ampEnv.setParameters ({ shared.ampA->load(), shared.ampD->load(), shared.ampS->load(), shared.ampR->load() });
        filterEnv.setParameters ({ shared.fenvA->load(), shared.fenvD->load(), shared.fenvS->load(), shared.fenvR->load() });
    }

    int loopBegin (float startFrac) const
    {
        const int n = sample->buffer.getNumSamples();
        return juce::jlimit (0, n - 2, juce::jmax (sample->loopStart, (int) (startFrac * (float) n)));
    }

    void readSample (float& l, float& r, bool loop, float startFrac) const
    {
        const auto& buf = sample->buffer;
        const int n = buf.getNumSamples();
        const int i0 = (int) samplePos;
        if (! samplePlaying || i0 >= n) { l = r = 0.0f; return; }

        const int i1 = i0 + 1 < n ? i0 + 1 : (loop ? loopBegin (startFrac) : n - 1);
        const float frac = (float) (samplePos - i0);
        const float* c0 = buf.getReadPointer (0);
        l = c0[i0] + frac * (c0[i1] - c0[i0]);

        if (buf.getNumChannels() > 1)
        {
            const float* c1 = buf.getReadPointer (1);
            r = c1[i0] + frac * (c1[i1] - c1[i0]);
        }
        else
            r = l;
    }

    void advanceSample (double inc, bool loop, float startFrac)
    {
        samplePos += inc;
        const double n = (double) sample->buffer.getNumSamples();
        if (samplePos >= n)
        {
            if (loop)
            {
                const double loopStart = loopBegin (startFrac);
                const double loopLen = n - loopStart;
                samplePos = loopStart + std::fmod (samplePos - loopStart, loopLen);
            }
            else
                samplePlaying = false;
        }
    }

    SharedState& shared;
    juce::Random rng;

    UnisonOscillator oscs[2];
    SVFilter filter;
    juce::ADSR ampEnv, filterEnv;
    float filterEnvValue = 0.0f;

    float targetNote = 60.0f, currentNote = 60.0f, bend = 0.0f, velocityGain = 1.0f;

    SamplePtr sample;
    float sampleRoot = 60.0f;
    double samplePos = 0.0;
    bool samplePlaying = false;
};
} // namespace fh
