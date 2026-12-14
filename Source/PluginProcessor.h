#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "SynthVoice.h"
#include "Sequencer.h"

class BarrWaveProcessor : public juce::AudioProcessor
{
public:
    BarrWaveProcessor();
    ~BarrWaveProcessor() override = default;

    // AudioProcessor ------------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "BarrWave"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Sample layer ----------------------------------------------------------------
    // Loads an audio file for the "User File" sample source. Call from the message thread.
    bool loadUserSample (const juce::File& file);
    juce::String getUserSampleName() const;

    juce::AudioProcessorValueTreeState apvts;

    juce::MidiKeyboardState keyboardState;   // the on-screen keyboard
    int getArpStep() const  { return arp.currentStep; }    // -1 when idle
    int getGateStep() const { return gate.currentStep; }

private:
    void fillLfo (int numSamples);
    void fillClock (const juce::MidiBuffer& midi, int numSamples);

    // Musical clock: follows the host while it plays, otherwise runs freely and restarts
    // when the first key of a phrase goes down.
    std::vector<double> clockBuffer;   // position in quarter notes, one per sample
    double freePpq = 0.0, ppqPerSample = 0.0, bpm = 124.0;
    std::array<bool, 128> keysDown {};
    int numKeysDown = 0;

    fh::Arpeggiator arp;
    fh::TranceGate gate;

    struct StepParams
    {
        std::atomic<float>* on = nullptr, *mode = nullptr, *rate = nullptr, *octaves = nullptr, *length = nullptr,
                          * depth = nullptr, *smooth = nullptr, *swing = nullptr, *steps = nullptr;
        std::array<std::atomic<float>*, fh::maxSteps> levels {};
    };
    StepParams arpParams, gateParams;

    juce::Synthesiser synth;
    fh::SharedState shared;

    // LFO
    std::vector<float> lfoBuffer;
    double lfoPhase = 0.0;
    std::atomic<float>* lfoShape = nullptr, *lfoRate = nullptr;

    // Effects
    juce::dsp::Chorus<float> chorus;
    juce::dsp::Reverb reverb;
    juce::AudioBuffer<float> delayBuffer;
    int delayWrite = 0;
    juce::SmoothedValue<float> delaySamples;
    std::atomic<float>* chorusMix = nullptr, *delayTime = nullptr, *delaySync = nullptr, *delayFb = nullptr, *delayMix = nullptr,
                      * reverbSize = nullptr, *reverbMix = nullptr, *master = nullptr;
    juce::SmoothedValue<float> masterGain;

    // User sample hand-over between the message thread and the audio thread
    juce::AudioFormatManager formatManager;
    juce::SpinLock sampleLock;
    fh::SamplePtr pendingSample;   // written by message thread
    bool hasPendingSample = false;
    juce::String userSamplePath;

    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BarrWaveProcessor)
};
