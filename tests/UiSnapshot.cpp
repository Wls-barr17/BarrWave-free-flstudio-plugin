// Draws the plugin window to a PNG, with a preset loaded and a chord held.
//
// Usage: UiSnapshot <output.png> [preset number] [scale]

#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2)
        return 1;

    BarrWaveProcessor processor;
    processor.setPlayConfigDetails (0, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);
    processor.setCurrentProgram (argc > 2 ? juce::String (argv[2]).getIntValue() : 0);

    for (int i = 0; i < 60; ++i)
    {
        juce::AudioBuffer<float> audio (2, 512);
        juce::MidiBuffer midi;
        if (i == 0)
            for (int note : { 48, 60, 64, 67, 71 })
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), 0);
        processor.processBlock (audio, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    const float scale = argc > 3 ? juce::String (argv[3]).getFloatValue() : 1.0f;
    editor->setSize ((int) (MainPanel::width * scale), (int) (MainPanel::height * scale));

    auto file = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
    file.deleteFile();
    juce::FileOutputStream out (file);
    const bool ok = out.openedOk()
                 && juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds()), out);
    return ok ? 0 : 1;
}
