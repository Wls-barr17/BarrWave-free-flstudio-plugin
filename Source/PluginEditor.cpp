#include "PluginEditor.h"
#include "Parameters.h"
#include "Presets.h"

using namespace fh;
using APVTS = juce::AudioProcessorValueTreeState;

namespace
{
constexpr int margin = 10, gap = 8, titleH = 28, cellW = 64, cellH = 78;

void setGesture (juce::RangedAudioParameter& p, bool begin)
{
    if (begin) p.beginChangeGesture();
    else       p.endChangeGesture();
}
}

juce::Font theme::font (float size, bool bold)
{
   #if JUCE_WINDOWS
    return juce::FontOptions ("Bahnschrift", size, bold ? juce::Font::bold : juce::Font::plain);
   #else
    return juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain);
   #endif
}

//==============================================================================
// Look and feel
//==============================================================================
BarrWaveLookAndFeel::BarrWaveLookAndFeel()
{
    const auto clear = juce::Colours::transparentBlack;
    setColour (juce::ResizableWindow::backgroundColourId, theme::background);
    setColour (juce::Slider::textBoxTextColourId, theme::text);
    setColour (juce::Slider::textBoxOutlineColourId, clear);
    setColour (juce::Slider::textBoxBackgroundColourId, clear);
    setColour (juce::Slider::trackColourId, theme::text);
    setColour (juce::Slider::backgroundColourId, theme::control);
    setColour (juce::Slider::thumbColourId, theme::text);
    setColour (juce::Label::textColourId, theme::dim);
    setColour (juce::ComboBox::backgroundColourId, theme::control);
    setColour (juce::ComboBox::textColourId, theme::text);
    setColour (juce::ComboBox::outlineColourId, clear);
    setColour (juce::ComboBox::arrowColourId, theme::dim);
    setColour (juce::PopupMenu::backgroundColourId, theme::panel);
    setColour (juce::PopupMenu::textColourId, theme::text);
    setColour (juce::PopupMenu::headerTextColourId, theme::sun);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::control);
    setColour (juce::PopupMenu::highlightedTextColourId, theme::text);
    setColour (juce::TextButton::buttonColourId, theme::control);
    setColour (juce::TextButton::textColourOffId, theme::text);
    setColour (juce::TooltipWindow::backgroundColourId, theme::text);
    setColour (juce::TooltipWindow::textColourId, theme::background);
    setColour (juce::TooltipWindow::outlineColourId, clear);
}

void BarrWaveLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                              float startAngle, float endAngle, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const auto centre = bounds.getCentre();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float arcR = radius - 2.0f;
    const float angle = startAngle + pos * (endAngle - startAngle);
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    const juce::PathStrokeType stroke (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (theme::well);
    g.strokePath (track, stroke);

    // Two-way knobs fill from the middle
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (accent);
        g.strokePath (value, stroke);
    }

    const float bodyR = arcR - 5.0f;
    g.setColour (s.isMouseOverOrDragging() ? theme::control.brighter (0.25f) : theme::control);
    g.fillEllipse (juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre));

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -bodyR + 2.0f, 3.0f, bodyR * 0.55f, 1.5f);
    g.setColour (theme::text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void BarrWaveLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto fill = box.findColour (juce::ComboBox::backgroundColourId);
    g.setColour (box.isMouseOver (true) ? fill.brighter (0.15f) : fill);
    g.fillRoundedRectangle (0.0f, 0.0f, (float) w, (float) h, 5.0f);

    const float ax = (float) w - 11.0f, ay = (float) h * 0.5f;
    juce::Path arrow;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

void BarrWaveLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    l.setBounds (4, 1, box.getWidth() - 20, box.getHeight() - 2);
    l.setFont (getComboBoxFont (box));
}

void BarrWaveLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    const bool on = b.getToggleState();
    const auto track = juce::Rectangle<float> (34.0f, 18.0f).withCentre (b.getLocalBounds().toFloat().getCentre());
    const auto colour = on ? b.findColour (juce::ToggleButton::tickColourId) : theme::control;

    g.setColour (over ? colour.brighter (0.15f) : colour);
    g.fillRoundedRectangle (track, 9.0f);
    g.setColour (on ? theme::background : theme::dim);
    g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ on ? track.getRight() - 9.0f : track.getX() + 9.0f, track.getCentreY() }));
}

void BarrWaveLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& colour, bool over, bool down)
{
    g.setColour (down ? colour.darker (0.2f) : over ? colour.brighter (0.15f) : colour);
    g.fillRoundedRectangle (b.getLocalBounds().toFloat(), 5.0f);
}

juce::Label* BarrWaveLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (slider);
    l->setFont (theme::font (14.0f));
    return l;
}

//==============================================================================
// ParamControl
//==============================================================================
ParamControl::ParamControl (APVTS& state, const juce::String& paramID, const juce::String& text,
                            const juce::String& help, juce::Colour accent)
{
    auto* param = state.getParameter (paramID);
    jassert (param != nullptr);

    label.setText (text, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (theme::font (13.0f));
    label.setMinimumHorizontalScale (0.8f);
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
    {
        combo = std::make_unique<juce::ComboBox>();
        combo->addItemList (choice->choices, 1);
        combo->setTooltip (help);
        combo->setColour (juce::ComboBox::arrowColourId, accent);
        addAndMakeVisible (*combo);
        comboAttach = std::make_unique<APVTS::ComboBoxAttachment> (state, paramID, *combo);
    }
    else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
    {
        toggle = std::make_unique<juce::ToggleButton>();
        toggle->setTitle (param->getName (64));
        toggle->setTooltip (help);
        toggle->setColour (juce::ToggleButton::tickColourId, accent);
        addAndMakeVisible (*toggle);
        toggleAttach = std::make_unique<APVTS::ButtonAttachment> (state, paramID, *toggle);
    }
    else
    {
        slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
        slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, cellW, 16);
        slider->setColour (juce::Slider::rotarySliderFillColourId, accent);
        slider->setTooltip (help);
        slider->setTitle (param->getName (64));
        addAndMakeVisible (*slider);
        sliderAttach = std::make_unique<APVTS::SliderAttachment> (state, paramID, *slider);
        slider->setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    }
}

void ParamControl::resized()
{
    auto b = getLocalBounds();

    // Without a label the control fills its whole area
    if (label.getText().isNotEmpty())
        label.setBounds (b.removeFromTop (16));

    if (slider != nullptr)      slider->setBounds (b);
    else if (combo != nullptr)  combo->setBounds (b.withHeight (juce::jmin (24, b.getHeight())).translated (0, label.getText().isNotEmpty() ? 8 : 0));
    else if (toggle != nullptr) toggle->setBounds (b.withHeight (juce::jmin (40, b.getHeight())));
}

//==============================================================================
// Display
//==============================================================================
Display::Display (APVTS& state, Type t, const juce::StringArray& ids, juce::Colour c) : type (t), colour (c)
{
    for (auto& pid : ids)
    {
        params.push_back (state.getParameter (pid));
        jassert (params.back() != nullptr);
    }
    lastValues.assign (params.size(), -1.0f);
    if (type == Filter || type == Envelope)
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void Display::refresh()
{
    bool changed = false;
    for (size_t i = 0; i < params.size(); ++i)
    {
        const float v = params[i]->getValue();
        changed = changed || v != lastValues[i];
        lastValues[i] = v;
    }
    if (changed)
        repaint();
}

void Display::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.setColour (theme::well);
    g.fillRoundedRectangle (area, 5.0f);

    const auto r = area.reduced (7.0f, 8.0f);
    juce::Path path;
    juce::Point<float> handle;
    bool hasHandle = false;

    auto plot = [&] (auto&& valueAt)   // valueAt (0..1) returns -1..1
    {
        const int points = juce::jmax (2, (int) r.getWidth() * 2);
        for (int i = 0; i <= points; ++i)
        {
            const float x = (float) i / (float) points;
            const juce::Point<float> p (r.getX() + x * r.getWidth(), r.getCentreY() - valueAt (x) * r.getHeight() * 0.5f);
            if (i == 0) path.startNewSubPath (p); else path.lineTo (p);
        }
    };

    if (type == Wave)
    {
        const int wave = (int) real (0);
        juce::Random noise (7);
        plot ([&] (float x)
        {
            const float ph = std::fmod (x * 2.0f, 1.0f);
            switch (wave)
            {
                case 0:  return 2.0f * ph - 1.0f;
                case 1:  return ph < 0.5f ? 1.0f : -1.0f;
                case 2:  return 1.0f - 4.0f * std::abs (ph - 0.5f);
                case 3:  return std::sin (twoPi * ph);
                default: return noise.nextFloat() * 1.6f - 0.8f;
            }
        });
    }
    else if (type == Lfo)
    {
        const int shape = (int) real (0);
        plot ([&] (float x)
        {
            const float ph = std::fmod (x * 2.0f, 1.0f);
            switch (shape)
            {
                case 0:  return std::sin (twoPi * ph);
                case 1:  return 1.0f - 4.0f * std::abs (ph - 0.5f);
                case 2:  return 1.0f - 2.0f * ph;
                default: return ph < 0.5f ? 1.0f : -1.0f;
            }
        });
    }
    else if (type == Filter)
    {
        // Same response as fh::SVFilter, from 20 Hz to 20 kHz and -36 to +30 dB
        const int mode = (int) real (0);
        const float cutoff = real (1), k = 2.0f - 1.96f * real (2);
        auto response = [&] (float hz)
        {
            const float w = hz / cutoff, re = 1.0f - w * w, im = k * w;
            const float top = mode == 0 ? 1.0f : mode == 1 ? w : w * w;
            const float db = juce::Decibels::gainToDecibels (top / std::sqrt (re * re + im * im), -100.0f);
            return juce::jlimit (-1.0f, 1.0f, (db + 3.0f) / 33.0f);
        };
        plot ([&] (float x) { return response (20.0f * std::pow (1000.0f, x)); });
        const float x = std::log (cutoff / 20.0f) / std::log (1000.0f);
        handle = { r.getX() + x * r.getWidth(), r.getCentreY() - response (cutoff) * r.getHeight() * 0.5f };
        hasHandle = true;
    }
    else
    {
        // Knob positions, not seconds, so that short and long times both stay readable
        const float unit = r.getWidth() / 3.6f;
        const float a = normalised (0) * unit, d = normalised (1) * unit, rel = normalised (3) * unit;
        const float sustainY = r.getBottom() - normalised (2) * r.getHeight();
        path.startNewSubPath (r.getX(), r.getBottom());
        path.lineTo (r.getX() + a, r.getY());
        handle = { r.getX() + a + d, sustainY };
        path.quadraticTo (r.getX() + a + d * 0.3f, sustainY, handle.x, handle.y);
        path.lineTo (handle.x + unit * 0.6f, sustainY);
        path.quadraticTo (handle.x + unit * 0.6f + rel * 0.3f, r.getBottom(), handle.x + unit * 0.6f + rel, r.getBottom());
        hasHandle = true;
    }

    g.saveState();
    g.reduceClipRegion (getLocalBounds());
    if (type == Filter || type == Envelope)
    {
        auto fill = path;
        fill.lineTo (path.getCurrentPosition().x, area.getBottom());
        fill.lineTo (r.getX(), area.getBottom());
        fill.closeSubPath();
        g.setColour (colour.withAlpha (0.16f));
        g.fillPath (fill);
    }
    g.setColour (colour);
    g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (hasHandle)
    {
        g.setColour (theme::text);
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (handle));
    }
    g.restoreState();
}

void Display::mouseDown (const juce::MouseEvent& e)
{
    if (type == Wave || type == Lfo)
    {
        // Click for the next shape
        auto* p = params[0];
        const int count = p->getNumSteps();
        setGesture (*p, true);
        p->setValueNotifyingHost (p->convertTo0to1 ((float) (((int) real (0) + 1) % count)));
        setGesture (*p, false);
        refresh();
        return;
    }

    if (type == Filter)
        dragging = { 1, 2 };
    else
    {
        // Left part: attack. Middle: decay and sustain. Right: release.
        const float x = e.position.x / (float) getWidth();
        const float unit = 1.0f / 3.6f;
        const float decayEnd = (normalised (0) + normalised (1)) * unit;
        if (x < normalised (0) * unit * 0.6f + 0.03f) dragging = { 0 };
        else if (x > decayEnd + 0.4f * unit)          dragging = { 3 };
        else                                          dragging = { 1, 2 };
    }

    dragStart = e.position;
    dragStartValues.clear();
    for (int i : dragging)
    {
        dragStartValues.push_back (normalised (i));
        setGesture (*params[(size_t) i], true);
    }
}

void Display::mouseDrag (const juce::MouseEvent& e)
{
    const float dx = (e.position.x - dragStart.x) / (float) getWidth() * (type == Envelope ? 3.6f : 1.0f);
    const float dy = (dragStart.y - e.position.y) / (float) getHeight();

    for (size_t n = 0; n < dragging.size(); ++n)
    {
        auto* p = params[(size_t) dragging[n]];
        float value = dragStartValues[n];

        if (type == Filter && n == 0)
        {
            // The picture's axis is in octaves, the knob's is not
            const float startHz = p->convertFrom0to1 (value);
            value = p->convertTo0to1 (juce::jlimit (20.0f, 20000.0f, startHz * std::pow (1000.0f, dx)));
        }
        else
            value += n == 0 ? dx : dy;

        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, value));
    }
    refresh();
}

void Display::mouseUp (const juce::MouseEvent&)
{
    for (int i : dragging)
        setGesture (*params[(size_t) i], false);
    dragging.clear();
}

//==============================================================================
// StepGrid
//==============================================================================
StepGrid::StepGrid (APVTS& state, const juce::String& prefix, juce::Colour c) : colour (c)
{
    for (int i = 0; i < 16; ++i)
        levels[(size_t) i] = state.getParameter (id::step (prefix, i));
    on = state.getParameter (prefix + "_on");
    count = state.getParameter (prefix + "_steps");
}

void StepGrid::refresh (int playingStep)
{
    bool changed = playing != playingStep;
    playing = playingStep;
    for (size_t i = 0; i < lastValues.size(); ++i)
    {
        const float v = i < 16 ? levels[i]->getValue() : i == 16 ? on->getValue() : count->getValue();
        changed = changed || v != lastValues[i];
        lastValues[i] = v;
    }
    if (changed)
        repaint();
}

void StepGrid::paint (juce::Graphics& g)
{
    const bool isOn = on->getValue() > 0.5f;
    const int used = juce::roundToInt (count->convertFrom0to1 (count->getValue()));
    const float w = (float) getWidth() / 16.0f;

    for (int i = 0; i < 16; ++i)
    {
        const auto cell = juce::Rectangle<float> ((float) i * w, 0.0f, w, (float) getHeight()).reduced (1.5f, 0.0f);
        const bool active = i < used;
        const bool beat = i % 4 == 0;

        g.setColour (active ? (beat ? theme::well.brighter (0.12f) : theme::well) : theme::well.withAlpha (0.35f));
        g.fillRoundedRectangle (cell, 3.0f);

        const float level = levels[(size_t) i]->getValue();
        if (level > 0.01f && active)
        {
            auto bar = cell.withTop (cell.getBottom() - juce::jmax (3.0f, level * cell.getHeight()));
            g.setColour (i == playing && isOn ? theme::text : colour.withAlpha (isOn ? (beat ? 1.0f : 0.78f) : 0.3f));
            g.fillRoundedRectangle (bar, 3.0f);
        }
        else if (i == playing && isOn)
        {
            g.setColour (theme::text.withAlpha (0.35f));
            g.fillRoundedRectangle (cell, 3.0f);
        }
    }
}

int StepGrid::stepAt (float x) const
{
    return juce::jlimit (0, 15, (int) (x / (float) getWidth() * 16.0f));
}

void StepGrid::edit (int step, float value)
{
    auto* p = levels[(size_t) step];
    if (! editing[(size_t) step])
    {
        editing[(size_t) step] = true;
        setGesture (*p, true);
    }
    p->setValueNotifyingHost (value);
}

void StepGrid::draw (const juce::MouseEvent& e)
{
    float value = erasing ? 0.0f : juce::jlimit (0.0f, 1.0f, 1.0f - e.position.y / (float) getHeight());
    if (value > 0.93f) value = 1.0f;   // easy to hit full and silent
    if (value < 0.07f) value = 0.0f;

    // Fill in any steps skipped by a fast drag
    const int step = stepAt (e.position.x);
    const int from = lastDrawn < 0 ? step : lastDrawn;
    const int direction = step >= from ? 1 : -1;
    for (int s = from; ; s += direction)
    {
        const float t = step == from ? 1.0f : (float) (s - from) / (float) (step - from);
        edit (s, lastDrawn < 0 ? value : lastDrawnValue + t * (value - lastDrawnValue));
        if (s == step) break;
    }
    lastDrawn = step;
    lastDrawnValue = value;
    refresh (playing);
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    erasing = e.mods.isPopupMenu();
    lastDrawn = -1;
    draw (e);
}

void StepGrid::mouseDrag (const juce::MouseEvent& e) { draw (e); }

void StepGrid::mouseUp (const juce::MouseEvent&)
{
    for (size_t i = 0; i < editing.size(); ++i)
        if (editing[i])
        {
            setGesture (*levels[i], false);
            editing[i] = false;
        }
}

void StepGrid::setPattern (const char* digits)
{
    auto set = [] (juce::RangedAudioParameter* p, float value)
    {
        setGesture (*p, true);
        p->setValueNotifyingHost (value);
        setGesture (*p, false);
    };
    for (size_t i = 0; i < 16; ++i)
        set (levels[i], (float) (digits[i] - '0') / 9.0f);
    set (count, 1.0f);
    set (on, 1.0f);   // choosing a rhythm means you want to hear it
}

//==============================================================================
// MainPanel
//==============================================================================
MainPanel::MainPanel (BarrWaveProcessor& p)
    : processor (p),
      volumeAttach (p.apvts, id::master, volume),
      arpGrid (p.apvts, "arp", theme::mint),
      gateGrid (p.apvts, "gate", theme::violet),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    // Header --------------------------------------------------------------------
    const auto& presets = factoryPresets();
    auto* menu = presetBox.getRootMenu();
    for (auto& category : presetCategories)
    {
        juce::PopupMenu sounds;
        for (int i = 0; i < (int) presets.size(); ++i)
            if (category == presets[(size_t) i].category)
            {
                sounds.addItem (i + 1, presets[(size_t) i].name);
                presetOrder.push_back (i);
            }
        menu->addSubMenu (category + "  (" + juce::String (sounds.getNumItems()) + ")", sounds);
    }
    jassert (presetOrder.size() == presets.size());

    presetBox.setTooltip ("Pick a sound. Sounds are grouped by type.");
    presetBox.setColour (juce::ComboBox::arrowColourId, theme::sun);
    presetBox.onChange = [this] { selectPreset (presetBox.getSelectedId() - 1); };
    previousPreset.setTooltip ("Previous sound");
    nextPreset.setTooltip ("Next sound");
    previousPreset.onClick = [this] { stepPreset (-1); };
    nextPreset.onClick = [this] { stepPreset (1); };
    previousPreset.setBounds (410, 14, 32, 32);
    presetBox.setBounds (448, 14, 300, 32);
    nextPreset.setBounds (754, 14, 32, 32);
    addAndMakeVisible (previousPreset);
    addAndMakeVisible (presetBox);
    addAndMakeVisible (nextPreset);

    volumeLabel.setText ("Volume", juce::dontSendNotification);
    volumeLabel.setFont (theme::font (14.0f));
    volumeLabel.setBounds (900, 14, 60, 32);
    addAndMakeVisible (volumeLabel);
    volume.setTextBoxStyle (juce::Slider::TextBoxRight, false, 66, 20);
    volume.setTooltip ("Overall loudness of the plugin");
    volume.setDoubleClickReturnValue (true, -6.0);
    volume.setBounds (958, 14, 232, 32);
    addAndMakeVisible (volume);

    // Row 1: sound sources ---------------------------------------------------------
    addOscillator ('A', margin);
    addOscillator ('B', margin + 390 + gap);

    const int y1 = 60;
    {
        const int x = margin + 2 * (390 + gap), w = width - margin - x;
        addSection ("INSTRUMENT", theme::sun, { x, y1, w, 194 });
        const int left = x + 10, leftW = w - 2 * cellW - 26;
        add (id::smpSource, "", "Which instrument or drum to layer with the oscillators", theme::sun, { left, y1 + titleH + 4, leftW, 24 });
        dropZone = { left, y1 + titleH + 36, leftW, 62 };
        sampleName.setFont (theme::font (13.0f));
        sampleName.setJustificationType (juce::Justification::centred);
        sampleName.setColour (juce::Label::textColourId, theme::text);
        sampleName.setInterceptsMouseClicks (false, false);
        sampleName.setBounds (dropZone.reduced (6));
        addAndMakeVisible (sampleName);
        loadButton.setTooltip ("Load a WAV, AIFF, FLAC or OGG file from your computer");
        loadButton.onClick = [this] { chooseSample(); };
        loadButton.setBounds (left, y1 + titleH + 106, leftW - 92, 28);
        addAndMakeVisible (loadButton);
        add (id::smpLoop, "", "Loop: keep repeating the sample while a key is held", theme::sun, { left + leftW - 42, y1 + titleH + 106, 42, 28 });

        const int kx = x + w - 2 * cellW - 6;
        add (id::smpLevel, "Level", "How loud the instrument is. 0% turns it off.", theme::sun, { kx, y1 + titleH, cellW, cellH });
        add (id::smpStart, "Start", "Skip the beginning of the sample", theme::sun, { kx + cellW, y1 + titleH, cellW, cellH });
        add (id::smpRoot, "Root", "The note your own file was recorded at. Set this so it plays in tune.", theme::sun, { kx, y1 + titleH + cellH + 4, cellW, cellH });
        add (id::smpTune, "Tune", "Shift the sample's pitch in semitones", theme::sun, { kx + cellW, y1 + titleH + cellH + 4, cellW, cellH });
    }

    // Row 2: filter and envelopes ---------------------------------------------------
    const int y2 = y1 + 194 + gap, h2 = titleH + cellH + 8;
    {
        int x = margin;
        addSection ("FILTER", theme::sky, { x, y2, 390, h2 });
        addDisplay (Display::Filter, { id::fltMode, id::fltCutoff, id::fltRes }, "Drag sideways for cutoff, up and down for resonance",
                    theme::sky, { x + 10, y2 + titleH + 2, 112, cellH - 2 });
        add (id::fltMode, "", "Low-pass keeps the lows, high-pass keeps the highs, band-pass keeps the middle", theme::sky, { x + 270, y2 + 4, 112, 22 });
        int kx = x + 126;
        add (id::fltCutoff, "Cutoff", "Lower is darker and softer, higher is brighter", theme::sky, { kx, y2 + titleH, cellW, cellH });
        add (id::fltRes, "Reso", "Emphasises the cutoff point. High values sound sharp and squelchy.", theme::sky, { kx += cellW, y2 + titleH, cellW, cellH });
        add (id::fltEnv, "Env", "How much the filter envelope moves the cutoff. Turn up for plucks.", theme::sky, { kx += cellW, y2 + titleH, cellW, cellH });
        add (id::fltKey, "Key", "Makes higher notes brighter", theme::sky, { kx += cellW, y2 + titleH, cellW, cellH });

        auto envelope = [&] (const juce::String& title, int ex, int w, const juce::StringArray& ids, const juce::String& what)
        {
            addSection (title, theme::pink, { ex, y2, w, h2 });
            addDisplay (Display::Envelope, ids, "Drag the left side for attack, the middle for decay and sustain, the right for release",
                        theme::pink, { ex + 10, y2 + titleH + 2, w - 4 * cellW - 22, cellH - 2 });
            const int k0 = ex + w - 4 * cellW - 6;
            add (ids[0], "Attack", "Time for the " + what + " to rise after you press a key", theme::pink, { k0, y2 + titleH, cellW, cellH });
            add (ids[1], "Decay", "Time for the " + what + " to fall to the sustain level", theme::pink, { k0 + cellW, y2 + titleH, cellW, cellH });
            add (ids[2], "Sustain", "Level of the " + what + " while you hold the key", theme::pink, { k0 + 2 * cellW, y2 + titleH, cellW, cellH });
            add (ids[3], "Release", "Time for the " + what + " to fade after you let go", theme::pink, { k0 + 3 * cellW, y2 + titleH, cellW, cellH });
        };
        envelope ("VOLUME ENVELOPE", margin + 398, 387, { id::ampA, id::ampD, id::ampS, id::ampR }, "volume");
        envelope ("FILTER ENVELOPE", margin + 398 + 395, 387, { id::fenvA, id::fenvD, id::fenvS, id::fenvR }, "filter");
    }

    // Row 3: LFO, voice and effects ---------------------------------------------------
    const int y3 = y2 + h2 + gap;
    {
        int x = margin;
        addSection ("LFO", theme::pink, { x, y3, 326, h2 });
        addDisplay (Display::Lfo, { id::lfoShape }, "Click for the next shape", theme::pink, { x + 10, y3 + titleH + 2, 112, cellH - 2 });
        add (id::lfoShape, "", "Shape of the repeating movement", theme::pink, { x + 206, y3 + 4, 112, 22 });
        add (id::lfoRate, "Rate", "Speed of the movement", theme::pink, { x + 126, y3 + titleH, cellW, cellH });
        add (id::lfoCutoff, "To filter", "How much the LFO moves the filter: wobble", theme::pink, { x + 126 + cellW, y3 + titleH, cellW, cellH });
        add (id::lfoPitch, "To pitch", "How much the LFO moves the pitch: vibrato", theme::pink, { x + 126 + 2 * cellW, y3 + titleH, cellW, cellH });

        x += 326 + gap;
        addSection ("PLAYING", theme::pink, { x, y3, 3 * cellW + 16, h2 });
        add (id::glide, "Glide", "Slide from one note to the next", theme::pink, { x + 8, y3 + titleH, cellW, cellH });
        add (id::bendRange, "Bend", "How far the pitch wheel bends, in semitones", theme::pink, { x + 8 + cellW, y3 + titleH, cellW, cellH });
        add (id::velSens, "Velocity", "How much playing harder makes the sound louder", theme::pink, { x + 8 + 2 * cellW, y3 + titleH, cellW, cellH });

        x += 3 * cellW + 16 + gap;
        const int w = width - margin - x;
        addSection ("EFFECTS", theme::violet, { x, y3, w, h2 });
        const int fy = y3 + titleH;
        int fx = x + 12;
        add (id::chorusMix, "Chorus", "Makes the sound wider and thicker", theme::violet, { fx, fy, cellW, cellH });
        fx += cellW + 30;
        add (id::delaySync, "Delay sync", "Echo timing locked to your song's tempo. Free uses the Time knob.", theme::violet, { fx, fy, 86, cellH });
        fx += 90;
        delayTimeControl = add (id::delayTime, "Time", "Echo time. Used only when Delay sync is set to Free.", theme::violet, { fx, fy, cellW, cellH });
        add (id::delayFb, "Feedback", "How many times the echo repeats", theme::violet, { fx += cellW, fy, cellW, cellH });
        add (id::delayMix, "Delay", "How loud the echoes are", theme::violet, { fx += cellW, fy, cellW, cellH });
        fx += cellW + 30;
        add (id::reverbSize, "Size", "Size of the room", theme::violet, { fx, fy, cellW, cellH });
        add (id::reverbMix, "Reverb", "How much room sound is added", theme::violet, { fx + cellW, fy, cellW, cellH });
    }

    // Row 4: rhythm ---------------------------------------------------------------------
    const int y4 = y3 + h2 + gap, h4 = titleH + cellH + 72;
    {
        const int w = (width - 2 * margin - gap) / 2;
        const int ky = y4 + titleH;
        const juce::Rectangle<int> gridArea (10, titleH + cellH + 4, w - 20, 60);

        int x = margin;
        addSection ("ARPEGGIATOR", theme::mint, { x, y4, w, h4 });
        add (id::arpOn, "", "Turn held chords into a rhythmic pattern of notes", theme::mint, { x + w - 48, y4 + 4, 40, 22 });
        add (id::arpMode, "Order", "The order your held notes are played in. Chord plays them all together.", theme::mint, { x + 10, ky, 100, cellH });
        add (id::arpRate, "Speed", "Length of one step", theme::mint, { x + 116, ky, 76, cellH });
        addPatternMenu (arpPatterns, arpGrid, { x + 198, ky + 24, 110, 24 },
                        { { "All steps", "9999999999999999" }, { "Accents", "9555955595559555" }, { "Offbeat", "0090009000900090" },
                          { "Rolling bass", "0799079907990799" }, { "Tresillo", "9009009090090090" }, { "Syncopated", "9069069090690690" },
                          { "Gallop", "9077907790779077" } });
        int kx = x + w - 4 * cellW - 6;
        add (id::arpOctaves, "Octaves", "Repeat the notes over this many octaves", theme::mint, { kx, ky, cellW, cellH });
        add (id::arpLength, "Length", "Short for plucky notes, 100% for connected notes", theme::mint, { kx += cellW, ky, cellW, cellH });
        add (id::arpSwing, "Swing", "Delays every second step for a groovier feel", theme::mint, { kx += cellW, ky, cellW, cellH });
        add (id::arpSteps, "Steps", "How many steps before the pattern repeats", theme::mint, { kx += cellW, ky, cellW, cellH });
        arpGrid.setTooltip ("Draw how hard each step plays. Right-click to silence a step.");
        arpGrid.setBounds (gridArea.translated (x, y4));
        addAndMakeVisible (arpGrid);

        x += w + gap;
        addSection ("TRANCE GATE", theme::violet, { x, y4, w, h4 });
        add (id::gateOn, "", "Chop the sound into a rhythm", theme::violet, { x + w - 48, y4 + 4, 40, 22 });
        add (id::gateRate, "Speed", "Length of one step", theme::violet, { x + 10, ky, 76, cellH });
        addPatternMenu (gatePatterns, gateGrid, { x + 92, ky + 24, 124, 24 },
                        { { "Sidechain pump", "0589058905890589" }, { "Trance", "9069069069069069" }, { "Syncopated", "9069069090690690" },
                          { "Offbeat", "0099009900990099" }, { "Eighths", "9090909090909090" }, { "Tresillo", "9909909099099090" },
                          { "Build-up", "9090909099999999" } });
        kx = x + w - 4 * cellW - 6;
        add (id::gateDepth, "Depth", "How quiet the gaps get", theme::violet, { kx, ky, cellW, cellH });
        add (id::gateSmooth, "Smooth", "Low is sharp and choppy, high is soft and pumping", theme::violet, { kx += cellW, ky, cellW, cellH });
        add (id::gateSwing, "Swing", "Delays every second step for a groovier feel", theme::violet, { kx += cellW, ky, cellW, cellH });
        add (id::gateSteps, "Steps", "How many steps before the pattern repeats", theme::violet, { kx += cellW, ky, cellW, cellH });
        gateGrid.setTooltip ("Draw how loud each step is. Right-click to silence a step.");
        gateGrid.setBounds (gridArea.translated (x, y4));
        addAndMakeVisible (gateGrid);
    }

    // Keyboard ------------------------------------------------------------------------------
    const int y5 = y4 + h4 + gap;
    keyboard.setAvailableRange (24, 108);
    keyboard.setKeyWidth ((float) (width - 2 * margin) / 50.0f);   // C1 to C8 has 50 white keys
    keyboard.setOctaveForMiddleC (5);   // same octave numbers as FL Studio
    keyboard.setScrollButtonsVisible (false);
    keyboard.setWantsKeyboardFocus (false);   // leave the computer keyboard to the host
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, theme::text);
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, theme::background);
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, theme::dim.withAlpha (0.6f));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, theme::coral);
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, theme::sun.withAlpha (0.5f));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    keyboard.setBounds (margin, y5, width - 2 * margin, height - margin - y5);
    addAndMakeVisible (keyboard);

    setSize (width, height);
    timerCallback();
    startTimerHz (30);
}

MainPanel::~MainPanel() = default;

void MainPanel::addSection (const juce::String& title, juce::Colour colour, juce::Rectangle<int> bounds)
{
    sections.push_back ({ title, colour, bounds });
}

ParamControl* MainPanel::add (const juce::String& paramID, const juce::String& label, const juce::String& help,
                              juce::Colour colour, juce::Rectangle<int> bounds)
{
    controls.push_back (std::make_unique<ParamControl> (processor.apvts, paramID, label, help, colour));
    auto* c = controls.back().get();
    c->setBounds (bounds);
    addAndMakeVisible (*c);
    return c;
}

Display* MainPanel::addDisplay (Display::Type type, const juce::StringArray& ids, const juce::String& help,
                                juce::Colour colour, juce::Rectangle<int> bounds)
{
    displays.push_back (std::make_unique<Display> (processor.apvts, type, ids, colour));
    auto* d = displays.back().get();
    d->setTooltip (help);
    d->setBounds (bounds);
    addAndMakeVisible (*d);
    return d;
}

void MainPanel::addOscillator (char which, int x)
{
    const auto c = theme::coral;
    const int y = 60;
    auto pid = [which] (const char* name) { return id::osc (which, name); };

    addSection (juce::String ("OSCILLATOR ") + which, c, { x, y, 390, 194 });
    addDisplay (Display::Wave, { pid ("wave") }, "Click for the next waveform", c, { x + 10, y + titleH + 4, 112, 98 });
    add (pid ("wave"), "", "The basic tone. Saw is bright, square is hollow, triangle and sine are soft.", c, { x + 10, y + titleH + 110, 112, 26 });

    const int kx = x + 126, ky = y + titleH, ky2 = ky + cellH + 4;
    add (pid ("level"),  "Level",    "How loud this oscillator is. 0% turns it off.", c, { kx, ky, cellW, cellH });
    add (pid ("voices"), "Unison",   "Stacks copies of the sound. More copies sound bigger.", c, { kx + cellW, ky, cellW, cellH });
    add (pid ("detune"), "Detune",   "Spreads the copies out of tune for a fat supersaw. Needs Unison above 1.", c, { kx + 2 * cellW, ky, cellW, cellH });
    add (pid ("spread"), "Width",    "Spreads the copies from left to right. Needs Unison above 1.", c, { kx + 3 * cellW, ky, cellW, cellH });
    add (pid ("oct"),    "Octave",   "Shift the pitch by octaves", c, { kx, ky2, cellW, cellH });
    add (pid ("semi"),   "Semitone", "Shift the pitch by semitones", c, { kx + cellW, ky2, cellW, cellH });
    add (pid ("fine"),   "Fine",     "Shift the pitch by tiny amounts", c, { kx + 2 * cellW, ky2, cellW, cellH });
}

void MainPanel::addPatternMenu (juce::ComboBox& box, StepGrid& grid, juce::Rectangle<int> bounds,
                                std::vector<std::pair<juce::String, const char*>> patterns)
{
    for (int i = 0; i < (int) patterns.size(); ++i)
        box.addItem (patterns[(size_t) i].first, i + 1);
    box.setTextWhenNothingSelected ("Choose...");
    box.setTooltip ("Start from a ready-made rhythm");
    box.onChange = [&box, &grid, patterns]
    {
        const int index = box.getSelectedId() - 1;
        if (index >= 0)
            grid.setPattern (patterns[(size_t) index].second);
        box.setSelectedId (0, juce::dontSendNotification);   // it's an action, the pattern can be edited afterwards
    };
    box.setBounds (bounds);
    addAndMakeVisible (box);
}

void MainPanel::selectPreset (int index)
{
    if (index < 0)
        return;
    processor.setCurrentProgram (index);
    processor.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withProgramChanged (true));
}

void MainPanel::stepPreset (int direction)
{
    const auto it = std::find (presetOrder.begin(), presetOrder.end(), processor.getCurrentProgram());
    const int count = (int) presetOrder.size();
    const int position = it == presetOrder.end() ? 0 : (int) std::distance (presetOrder.begin(), it);
    selectPreset (presetOrder[(size_t) ((position + direction + count) % count)]);
    timerCallback();
}

void MainPanel::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);

    g.setColour (theme::text);
    g.setFont (theme::font (28.0f, true));
    g.drawText ("BarrWave", margin + 4, 12, 160, 36, juce::Justification::centredLeft);
    g.setColour (theme::dim);
    g.setFont (theme::font (13.0f));
    g.drawText ("Free and open source", margin + 150, 15, 150, 34, juce::Justification::centredLeft);
    g.setColour (theme::sun);
    g.drawText (factoryPresets()[(size_t) processor.getCurrentProgram()].category, headerArea, juce::Justification::centredRight);

    for (auto& s : sections)
    {
        g.setColour (theme::panel);
        g.fillRoundedRectangle (s.bounds.toFloat(), 7.0f);
        g.setColour (s.colour);
        g.setFont (theme::font (14.0f, true));
        g.drawText (s.title, s.bounds.withHeight (titleH).reduced (10, 0).translated (0, 1), juce::Justification::centredLeft);
    }

    g.setColour (dropHighlight ? theme::sun.withAlpha (0.25f) : theme::well);
    g.fillRoundedRectangle (dropZone.toFloat(), 5.0f);

    g.setColour (theme::dim);
    g.setFont (theme::font (13.0f));
    g.drawText ("Loop", loadButton.getRight() + 4, loadButton.getY(), 42, loadButton.getHeight(), juce::Justification::centredRight);

    auto menuLabel = [&g] (const juce::ComboBox& box)
    {
        g.drawText ("Rhythm", box.getBounds().withY (box.getY() - 24).withHeight (16), juce::Justification::centred);
    };
    menuLabel (arpPatterns);
    menuLabel (gatePatterns);
}

void MainPanel::paintOverChildren (juce::Graphics& g)
{
    if (dropHighlight)
    {
        g.setColour (theme::sun);
        g.drawRoundedRectangle (dropZone.toFloat().reduced (1.0f), 5.0f, 2.0f);
    }
}

void MainPanel::resized() {}

void MainPanel::timerCallback()
{
    const int program = processor.getCurrentProgram();
    if (program != lastProgram)
    {
        lastProgram = program;
        presetBox.setSelectedId (program + 1, juce::dontSendNotification);
        repaint (headerArea);
    }

    const bool userFile = (int) processor.apvts.getRawParameterValue (id::smpSource)->load() == srcUserFile;
    sampleName.setText (userFile ? processor.getUserSampleName() : juce::String ("Drop an audio file here"), juce::dontSendNotification);

    // The time knob does nothing while the delay follows the tempo
    const bool freeDelay = processor.apvts.getRawParameterValue (id::delaySync)->load() < 0.5f;
    delayTimeControl->setEnabled (freeDelay);
    delayTimeControl->setAlpha (freeDelay ? 1.0f : 0.35f);

    for (auto& d : displays)
        d->refresh();
    arpGrid.refresh (processor.getArpStep());
    gateGrid.refresh (processor.getGateStep());
}

void MainPanel::setDropHighlight (bool shouldHighlight)
{
    dropHighlight = shouldHighlight;
    repaint();
}

void MainPanel::loadSample (const juce::File& file)
{
    if (! processor.loadUserSample (file))
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "BarrWave",
                                                "Couldn't read that file. Try a WAV, AIFF, FLAC or OGG file.");
}

void MainPanel::chooseSample()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (file.existsAsFile())
                                  loadSample (file);
                          });
}

//==============================================================================
// Editor: scales the panel to the window
//==============================================================================
BarrWaveEditor::BarrWaveEditor (BarrWaveProcessor& p) : AudioProcessorEditor (&p), panel (p)
{
    addAndMakeVisible (panel);
    setLookAndFeel (&lnf);   // after adding the panel, so every control picks it up

    setResizable (true, true);
    setResizeLimits (MainPanel::width * 6 / 10, MainPanel::height * 6 / 10, MainPanel::width * 2, MainPanel::height * 2);
    getConstrainer()->setFixedAspectRatio ((double) MainPanel::width / MainPanel::height);
    setSize (MainPanel::width, MainPanel::height);
}

BarrWaveEditor::~BarrWaveEditor()
{
    setLookAndFeel (nullptr);
}

void BarrWaveEditor::resized()
{
    panel.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) MainPanel::width,
                                                      (float) getHeight() / (float) MainPanel::height));
}

bool BarrWaveEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    return files.size() > 0 && juce::File (files[0]).hasFileExtension ("wav;aif;aiff;flac;ogg");
}

void BarrWaveEditor::filesDropped (const juce::StringArray& files, int, int)
{
    panel.setDropHighlight (false);
    if (! files.isEmpty())
        panel.loadSample (juce::File (files[0]));
}
