#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

//==============================================================================
// Colours. Each kind of control has its own colour, so you can find things fast.
//==============================================================================
namespace theme
{
inline const juce::Colour background { 0xff141a2e }, panel { 0xff1e2640 }, well { 0xff11162a }, control { 0xff2b3557 },
                          text { 0xfff3efe6 }, dim { 0xff9aa5c4 },
                          coral { 0xffff7a59 },    // oscillators
                          sun { 0xffffc24b },      // sample layer
                          sky { 0xff5cc8ff },      // filter
                          pink { 0xffff7eb6 },     // envelopes, LFO, voice
                          mint { 0xff5fe0b0 },     // arpeggiator
                          violet { 0xffa596ff };   // gate, effects

juce::Font font (float size, bool bold = false);
}

class BarrWaveLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BarrWaveLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return theme::font (14.0f); }
    juce::Font getPopupMenuFont() override                { return theme::font (15.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return theme::font (14.0f); }
};

//==============================================================================
// One control (knob, drop-down or switch) bound to a parameter.
//==============================================================================
class ParamControl : public juce::Component
{
public:
    ParamControl (juce::AudioProcessorValueTreeState& state, const juce::String& paramID,
                  const juce::String& label, const juce::String& help, juce::Colour accent);
    void resized() override;

private:
    juce::Label label;
    std::unique_ptr<juce::Slider> slider;
    std::unique_ptr<juce::ComboBox> combo;
    std::unique_ptr<juce::ToggleButton> toggle;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> toggleAttach;
};

//==============================================================================
// A small picture of what the knobs are doing. Filter and envelope pictures can be dragged.
//==============================================================================
class Display : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum Type { Wave, Filter, Envelope, Lfo };

    Display (juce::AudioProcessorValueTreeState&, Type, const juce::StringArray& paramIDs, juce::Colour);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void refresh();   // repaints if a parameter has changed

private:
    float real (int index) const       { return params[(size_t) index]->convertFrom0to1 (params[(size_t) index]->getValue()); }
    float normalised (int index) const { return params[(size_t) index]->getValue(); }

    Type type;
    juce::Colour colour;
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<float> lastValues;
    std::vector<int> dragging;
    juce::Point<float> dragStart;
    std::vector<float> dragStartValues;
};

//==============================================================================
// 16 bars you can draw on. Used by the arpeggiator and the gate.
//==============================================================================
class StepGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    StepGrid (juce::AudioProcessorValueTreeState&, const juce::String& prefix, juce::Colour);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    void setPattern (const char* digits);
    void refresh (int playingStep);

private:
    void draw (const juce::MouseEvent&);
    void edit (int step, float value);
    int stepAt (float x) const;

    juce::Colour colour;
    std::array<juce::RangedAudioParameter*, 16> levels {};
    juce::RangedAudioParameter* on = nullptr, *count = nullptr;
    std::array<float, 18> lastValues {};
    std::array<bool, 16> editing {};
    int playing = -1, lastDrawn = -1;
    bool erasing = false;
    float lastDrawnValue = 0.0f;
};

//==============================================================================
// Everything on the panel, laid out at a fixed size. The editor scales it.
//==============================================================================
class MainPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int width = 1200, height = 780;
    static inline const juce::Rectangle<int> headerArea { 300, 14, 100, 32 };   // preset category

    explicit MainPanel (BarrWaveProcessor&);
    ~MainPanel() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;

    void loadSample (const juce::File&);
    void setDropHighlight (bool);

private:
    struct Section { juce::String title; juce::Colour colour; juce::Rectangle<int> bounds; };

    ParamControl* delayTimeControl = nullptr;

    ParamControl* add (const juce::String& paramID, const juce::String& label, const juce::String& help,
                       juce::Colour, juce::Rectangle<int> bounds);
    Display* addDisplay (Display::Type, const juce::StringArray& ids, const juce::String& help, juce::Colour, juce::Rectangle<int>);
    void addSection (const juce::String& title, juce::Colour, juce::Rectangle<int>);
    void addOscillator (char which, int x);
    void addPatternMenu (juce::ComboBox&, StepGrid&, juce::Rectangle<int>,
                         std::vector<std::pair<juce::String, const char*>>);
    void selectPreset (int index);
    void stepPreset (int direction);
    void chooseSample();
    void timerCallback() override;

    BarrWaveProcessor& processor;
    std::vector<Section> sections;
    std::vector<std::unique_ptr<ParamControl>> controls;
    std::vector<std::unique_ptr<Display>> displays;

    juce::ComboBox presetBox;
    juce::TextButton previousPreset { "<" }, nextPreset { ">" };
    std::vector<int> presetOrder;
    int lastProgram = -1;

    juce::Label volumeLabel;
    juce::Slider volume { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::AudioProcessorValueTreeState::SliderAttachment volumeAttach;

    juce::TextButton loadButton { "Load sample..." };
    juce::Label sampleName;
    juce::Rectangle<int> dropZone;
    bool dropHighlight = false;
    std::unique_ptr<juce::FileChooser> chooser;

    StepGrid arpGrid, gateGrid;
    juce::ComboBox arpPatterns, gatePatterns;
    juce::MidiKeyboardComponent keyboard;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainPanel)
};

//==============================================================================
class BarrWaveEditor : public juce::AudioProcessorEditor,
                         public juce::FileDragAndDropTarget
{
public:
    explicit BarrWaveEditor (BarrWaveProcessor&);
    ~BarrWaveEditor() override;

    void paint (juce::Graphics& g) override { g.fillAll (theme::background); }
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { panel.setDropHighlight (true); }
    void fileDragExit (const juce::StringArray&) override            { panel.setDropHighlight (false); }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    BarrWaveLookAndFeel lnf;
    MainPanel panel;
    juce::TooltipWindow tooltips { this, 500 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BarrWaveEditor)
};
