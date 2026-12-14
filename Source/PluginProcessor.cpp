#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"

using namespace fh;

BarrWaveProcessor::BarrWaveProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "BarrWave", createLayout())
{
    auto p = [this] (const juce::String& pid)
    {
        auto* v = apvts.getRawParameterValue (pid);
        jassert (v != nullptr);
        return v;
    };

    const char names[2] = { 'A', 'B' };
    for (int i = 0; i < 2; ++i)
    {
        auto& o = shared.osc[i];
        const char w = names[i];
        o.wave = p (id::osc (w, "wave"));     o.oct = p (id::osc (w, "oct"));
        o.semi = p (id::osc (w, "semi"));     o.fine = p (id::osc (w, "fine"));
        o.level = p (id::osc (w, "level"));   o.voices = p (id::osc (w, "voices"));
        o.detune = p (id::osc (w, "detune")); o.spread = p (id::osc (w, "spread"));
    }

    shared.smpSource = p (id::smpSource); shared.smpLevel = p (id::smpLevel); shared.smpRoot = p (id::smpRoot);
    shared.smpTune = p (id::smpTune);     shared.smpLoop = p (id::smpLoop);   shared.smpStart = p (id::smpStart);
    shared.fltMode = p (id::fltMode);     shared.fltCutoff = p (id::fltCutoff); shared.fltRes = p (id::fltRes);
    shared.fltEnv = p (id::fltEnv);       shared.fltKey = p (id::fltKey);
    shared.ampA = p (id::ampA);  shared.ampD = p (id::ampD);  shared.ampS = p (id::ampS);  shared.ampR = p (id::ampR);
    shared.fenvA = p (id::fenvA); shared.fenvD = p (id::fenvD); shared.fenvS = p (id::fenvS); shared.fenvR = p (id::fenvR);
    shared.lfoCutoff = p (id::lfoCutoff); shared.lfoPitch = p (id::lfoPitch);
    shared.glide = p (id::glide); shared.bendRange = p (id::bendRange); shared.velSens = p (id::velSens);

    lfoShape = p (id::lfoShape); lfoRate = p (id::lfoRate);
    chorusMix = p (id::chorusMix); delayTime = p (id::delayTime); delayFb = p (id::delayFb);
    delayMix = p (id::delayMix); reverbSize = p (id::reverbSize); reverbMix = p (id::reverbMix);
    master = p (id::master);
    delaySync = p (id::delaySync);

    arpParams.on = p (id::arpOn);           arpParams.mode = p (id::arpMode);     arpParams.rate = p (id::arpRate);
    arpParams.octaves = p (id::arpOctaves); arpParams.length = p (id::arpLength); arpParams.swing = p (id::arpSwing);
    arpParams.steps = p (id::arpSteps);
    gateParams.on = p (id::gateOn);         gateParams.rate = p (id::gateRate);   gateParams.depth = p (id::gateDepth);
    gateParams.smooth = p (id::gateSmooth); gateParams.swing = p (id::gateSwing); gateParams.steps = p (id::gateSteps);
    for (int i = 0; i < maxSteps; ++i)
    {
        arpParams.levels[(size_t) i] = p (id::step ("arp", i));
        gateParams.levels[(size_t) i] = p (id::step ("gate", i));
    }

    builtin::bank();   // build the instruments now, not on the audio thread

    formatManager.registerBasicFormats();

    constexpr int numVoices = 16;
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new HybridVoice (shared));
    synth.addSound (new HybridSound());
}

//==============================================================================
void BarrWaveProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    lfoBuffer.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
    clockBuffer.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0);
    freePpq = 0.0;
    keysDown.fill (false);
    numKeysDown = 0;
    arp.prepare (sampleRate);
    gate.prepare (sampleRate);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, samplesPerBlock), 2 };
    chorus.prepare (spec);
    chorus.setRate (0.6f);
    chorus.setDepth (0.35f);
    chorus.setCentreDelay (9.0f);
    chorus.setFeedback (0.0f);
    reverb.prepare (spec);

    delayBuffer.setSize (2, (int) (sampleRate * 2.1) + 1);
    delayBuffer.clear();
    delayWrite = 0;
    delaySamples.reset (sampleRate, 0.15);
    delaySamples.setCurrentAndTargetValue (delayTime->load() * (float) sampleRate);

    masterGain.reset (sampleRate, 0.02);
    masterGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (master->load()));
}

void BarrWaveProcessor::reset()
{
    synth.allNotesOff (0, false);
    keyboardState.reset();
    keysDown.fill (false);
    numKeysDown = 0;
    freePpq = 0.0;
    arp.reset();
    gate.reset();
    delayBuffer.clear();
    chorus.reset();
    reverb.reset();
}

bool BarrWaveProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void BarrWaveProcessor::fillLfo (int numSamples)
{
    if ((int) lfoBuffer.size() < numSamples)
        lfoBuffer.resize ((size_t) numSamples);   // only if the host sends a bigger block than promised

    const double inc = lfoRate->load() / getSampleRate();
    const int shape = (int) lfoShape->load();

    for (int i = 0; i < numSamples; ++i)
    {
        const float ph = (float) lfoPhase;
        float v = 0.0f;
        switch (shape)
        {
            case 0:  v = std::sin (twoPi * ph); break;               // sine
            case 1:  v = 1.0f - 4.0f * std::abs (ph - 0.5f); break;  // triangle
            case 2:  v = 1.0f - 2.0f * ph; break;                    // saw down
            default: v = ph < 0.5f ? 1.0f : -1.0f; break;            // square
        }
        lfoBuffer[(size_t) i] = v;
        lfoPhase += inc;
        if (lfoPhase >= 1.0) lfoPhase -= 1.0;
    }
    shared.lfo = lfoBuffer.data();
}

void BarrWaveProcessor::fillClock (const juce::MidiBuffer& midi, int numSamples)
{
    if ((int) clockBuffer.size() < numSamples)
        clockBuffer.resize ((size_t) numSamples);

    bool hostPlaying = false;
    if (auto* host = getPlayHead())
    {
        if (const auto position = host->getPosition())
        {
            if (const auto hostBpm = position->getBpm())
                if (*hostBpm > 1.0)
                    bpm = *hostBpm;

            if (position->getIsPlaying())
                if (const auto ppq = position->getPpqPosition())
                {
                    hostPlaying = true;
                    freePpq = *ppq;
                }
        }
    }

    ppqPerSample = bpm / (60.0 * getSampleRate());

    auto next = midi.cbegin();
    for (int i = 0; i < numSamples; ++i)
    {
        for (; next != midi.cend() && (*next).samplePosition <= i; ++next)
        {
            const auto msg = (*next).getMessage();
            if (msg.isNoteOnOrOff())
            {
                auto& down = keysDown[(size_t) msg.getNoteNumber()];
                if (msg.isNoteOn() && numKeysDown == 0 && ! hostPlaying)
                    freePpq = 0.0;
                if (down != msg.isNoteOn())
                {
                    down = msg.isNoteOn();
                    numKeysDown += down ? 1 : -1;
                }
            }
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            {
                keysDown.fill (false);
                numKeysDown = 0;
            }
        }
        clockBuffer[(size_t) i] = freePpq;
        freePpq += ppqPerSample;
    }
}

void BarrWaveProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const double sr = getSampleRate();

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    // Pick up a newly loaded user sample, if any (never blocks the audio thread)
    {
        const juce::SpinLock::ScopedTryLockType lock (sampleLock);
        if (lock.isLocked() && hasPendingSample)
        {
            std::swap (shared.userSample, pendingSample);   // old sample is freed later on the message thread
            hasPendingSample = false;
        }
    }

    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (msg.isController() && msg.getControllerNumber() == 1)
            shared.modWheel = (float) msg.getControllerValue() / 127.0f;
    }

    fillLfo (numSamples);
    fillClock (midi, numSamples);

    {
        Arpeggiator::Settings s;
        s.on = arpParams.on->load() > 0.5f;
        s.mode = (int) arpParams.mode->load();
        s.rate = (int) arpParams.rate->load();
        s.octaves = (int) arpParams.octaves->load();
        s.steps = (int) arpParams.steps->load();
        s.length = arpParams.length->load();
        s.swing = arpParams.swing->load();
        for (size_t i = 0; i < s.levels.size(); ++i)
            s.levels[i] = arpParams.levels[i]->load();
        arp.process (midi, clockBuffer.data(), ppqPerSample, numSamples, s);
    }

    buffer.clear();
    synth.renderNextBlock (buffer, midi, 0, numSamples);

    if (buffer.getNumChannels() < 2)
        return;

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> ctx (block);

    // Chorus ------------------------------------------------------------------
    const float cMix = chorusMix->load();
    if (cMix > 0.001f)
    {
        chorus.setMix (cMix * 0.5f);
        chorus.process (ctx);
    }

    // Trance gate: before the delay and reverb, so their tails ring through the gaps
    {
        TranceGate::Settings s;
        s.on = gateParams.on->load() > 0.5f;
        s.rate = (int) gateParams.rate->load();
        s.steps = (int) gateParams.steps->load();
        s.depth = gateParams.depth->load();
        s.smooth = gateParams.smooth->load();
        s.swing = gateParams.swing->load();
        for (size_t i = 0; i < s.levels.size(); ++i)
            s.levels[i] = gateParams.levels[i]->load();
        gate.process (buffer.getWritePointer (0), buffer.getWritePointer (1), clockBuffer.data(), numSamples, s);
    }

    // Stereo delay with smoothed time ------------------------------------------------
    const float dMix = delayMix->load();
    const float fb = delayFb->load();
    constexpr float syncBeats[] = { 0.0f, 1.0f, 0.75f, 0.5f, 1.0f / 3.0f, 0.25f };
    const int sync = juce::jlimit (0, 5, (int) delaySync->load());
    const float delaySeconds = sync == 0 ? delayTime->load() : syncBeats[sync] * 60.0f / (float) bpm;
    delaySamples.setTargetValue (juce::jmin (2.0f, delaySeconds) * (float) sr);
    const int dLen = delayBuffer.getNumSamples();
    auto* L = buffer.getWritePointer (0);
    auto* R = buffer.getWritePointer (1);
    auto* dl = delayBuffer.getWritePointer (0);
    auto* dr = delayBuffer.getWritePointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        const float d = juce::jlimit (1.0f, (float) (dLen - 2), delaySamples.getNextValue());
        float readPos = (float) delayWrite - d;
        if (readPos < 0.0f) readPos += (float) dLen;
        const int r0 = (int) readPos;
        const int r1 = (r0 + 1) % dLen;
        const float frac = readPos - (float) r0;
        const float outL = dl[r0] + frac * (dl[r1] - dl[r0]);
        const float outR = dr[r0] + frac * (dr[r1] - dr[r0]);

        // Ping-pong: each side feeds the other
        dl[delayWrite] = L[i] + outR * fb;
        dr[delayWrite] = R[i] + outL * fb;
        delayWrite = (delayWrite + 1) % dLen;

        L[i] += outL * dMix;
        R[i] += outR * dMix;
    }

    // Reverb ------------------------------------------------------------------
    const float rMix = reverbMix->load();
    if (rMix > 0.001f)
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = reverbSize->load();
        rp.damping = 0.4f;
        rp.width = 1.0f;
        rp.wetLevel = rMix * 0.6f;
        rp.dryLevel = 1.0f - rMix * 0.4f;
        reverb.setParameters (rp);
        reverb.process (ctx);
    }

    // Master volume + soft clipper ------------------------------------------------
    masterGain.setTargetValue (juce::Decibels::decibelsToGain (master->load()));
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = masterGain.getNextValue();
        L[i] = std::tanh (L[i] * g);
        R[i] = std::tanh (R[i] * g);
    }
}

//==============================================================================
juce::AudioProcessorEditor* BarrWaveProcessor::createEditor()
{
    return new BarrWaveEditor (*this);
}

int BarrWaveProcessor::getNumPrograms()
{
    return (int) factoryPresets().size();
}

const juce::String BarrWaveProcessor::getProgramName (int index)
{
    const auto& list = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) list.size()) ? juce::String (list[(size_t) index].category) + " - " + list[(size_t) index].name : juce::String();
}

void BarrWaveProcessor::setCurrentProgram (int index)
{
    const auto& list = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) list.size()))
        return;

    currentProgram = index;

    // Reset everything to defaults, then apply the preset's values
    for (auto* param : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());

    for (const auto& [pid, value] : list[(size_t) index].values)
        if (auto* ranged = apvts.getParameter (pid))
            ranged->setValueNotifyingHost (ranged->convertTo0to1 (value));

    auto applyPattern = [this] (const juce::String& prefix, const char* pattern)
    {
        for (int i = 0; i < maxSteps && pattern[i] != 0; ++i)
            if (auto* param = apvts.getParameter (id::step (prefix, i)))
                param->setValueNotifyingHost ((float) (pattern[i] - '0') / 9.0f);
    };
    applyPattern ("arp", list[(size_t) index].arpPattern);
    applyPattern ("gate", list[(size_t) index].gatePattern);
}

//==============================================================================
void BarrWaveProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("samplePath", userSamplePath, nullptr);
    // By name, so that projects still find their preset when the list changes
    state.setProperty ("preset", juce::String (factoryPresets()[(size_t) currentProgram].name), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BarrWaveProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    const auto presetName = state.getProperty ("preset").toString();
    currentProgram = 0;
    for (size_t i = 0; i < factoryPresets().size(); ++i)
        if (presetName == factoryPresets()[i].name)
            currentProgram = (int) i;
    const juce::String path = state.getProperty ("samplePath").toString();
    apvts.replaceState (state);

    if (path.isNotEmpty())
    {
        const juce::File f (path);
        if (f.existsAsFile())
            loadUserSample (f);
    }
}

//==============================================================================
bool BarrWaveProcessor::loadUserSample (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr)
        return false;

    constexpr double maxSeconds = 60.0;
    const auto length = (int) juce::jmin ((double) reader->lengthInSamples, reader->sampleRate * maxSeconds);
    if (length < 2)
        return false;

    auto data = std::make_shared<SampleData>();
    data->sampleRate = reader->sampleRate;
    data->name = file.getFileNameWithoutExtension();
    const int channels = (int) juce::jmin (2u, reader->numChannels);
    data->buffer.setSize (channels, length);
    reader->read (&data->buffer, 0, length, 0, true, channels > 1);

    SamplePtr oldSample;
    {
        const juce::SpinLock::ScopedLockType lock (sampleLock);
        oldSample = std::move (pendingSample);   // free any previous one here, not on the audio thread
        pendingSample = std::move (data);
        hasPendingSample = true;
    }

    userSamplePath = file.getFullPathName();
    apvts.state.setProperty ("samplePath", userSamplePath, nullptr);

    // Switch the layer to the user's file so they hear it straight away
    if (auto* src = apvts.getParameter (id::smpSource))
        src->setValueNotifyingHost (src->convertTo0to1 ((float) srcUserFile));
    if (auto* lvl = apvts.getParameter (id::smpLevel))
        if (lvl->convertFrom0to1 (lvl->getValue()) < 0.01f)
            lvl->setValueNotifyingHost (lvl->convertTo0to1 (0.8f));

    return true;
}

juce::String BarrWaveProcessor::getUserSampleName() const
{
    return userSamplePath.isEmpty() ? juce::String ("No file loaded")
                                    : juce::File (userSamplePath).getFileNameWithoutExtension();
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BarrWaveProcessor();
}
