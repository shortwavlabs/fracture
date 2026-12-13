// FRACTURE — temporary native engineering editor (P0). Not the product UI.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.

#include "PluginEditor.h"
#include "factory_presets.h"

namespace
{
constexpr juce::uint32 seedLockHoldMs = 4000;  // beads/ui.cc long_press_duration[SWITCH_SEED]
const juce::Colour background { 0xff15171a }, panel { 0xff20242a }, accent { 0xffe0a040 };
}

FractureEditor::FractureEditor (FractureProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    const std::pair<const char*, const char*> primaryIds[] = {
        { ids::density, "DENSITY" }, { ids::time, "TIME" }, { ids::size, "SIZE" }, { ids::shape, "SHAPE" },
        { ids::pitch, "PITCH" }, { ids::feedback, "FEEDBACK" }, { ids::mix, "MIX" }, { ids::reverb, "REVERB" } };
    const std::pair<const char*, const char*> randomIds[] = {
        { ids::timeRandom, "TIME RND" }, { ids::sizeRandom, "SIZE RND" },
        { ids::shapeRandom, "SHAPE RND" }, { ids::pitchRandom, "PITCH RND" } };
    for (size_t i = 0; i < primary.size(); ++i) setupKnob (primary[i], primaryIds[i].first, primaryIds[i].second);
    for (size_t i = 0; i < random.size(); ++i)  setupKnob (random[i], randomIds[i].first, randomIds[i].second);

    for (auto* b : { &freezeButton, &bypassButton, &autoGainButton })
    {
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonOnColourId, accent);
        b->setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        addAndMakeVisible (*b);
    }
    freezeButton.onClick = [this] { setParam (ids::freeze, plain (ids::freeze) >= 0.5f ? 0.0f : 1.0f); };
    bypassButton.onClick = [this] { setParam (ids::bypass, plain (ids::bypass) >= 0.5f ? 0.0f : 1.0f); };
    autoGainButton.onClick = [this] { setParam (ids::autoGain, plain (ids::autoGain) >= 0.5f ? 0.0f : 1.0f); };

    seedButton.setButtonText ("SEED / TAP");
    seedButton.setColour (juce::TextButton::buttonOnColourId, accent);
    seedButton.onPress = [this]
    {
        seedPressedAt = juce::Time::getMillisecondCounter();
        if (plain (ids::seedMode) < 0.5f)
            setParam (ids::seedMode, 1.0f);  // continuous -> gated, as a press does upstream
        setParam (ids::seed, 1.0f);
    };
    seedButton.onRelease = [this]
    {
        setParam (ids::seed, 0.0f);
        if (juce::Time::getMillisecondCounter() - seedPressedAt >= seedLockHoldMs)
            setParam (ids::seedMode, 0.0f);  // long hold re-locks continuous triggering
    };
    addAndMakeVisible (seedButton);

    seedModeButton.onClick = [this] { setParam (ids::seedMode, plain (ids::seedMode) >= 0.5f ? 0.0f : 1.0f); };
    addAndMakeVisible (seedModeButton);

    qualityBox.addItem ("Digital", 1);
    qualityBox.addItem ("Vintage Digital", 2);
    qualityBox.addItem ("Clean Tape", 3);
    qualityBox.addItem ("Dirty Tape", 4);
    qualityBox.onChange = [this] { setParam (ids::quality, float (qualityBox.getSelectedItemIndex())); };
    addAndMakeVisible (qualityBox);

    for (size_t i = 0; i < fracture::kFactoryPresets.size(); ++i)
        presetBox.addItem (fracture::kFactoryPresets[i].name, int (i) + 1);
    presetBox.onChange = [this]
    {
        if (const int i = presetBox.getSelectedItemIndex(); i >= 0)
            recallPreset (i);
    };
    prevPreset.onClick = [this] { stepPreset (-1); };
    nextPreset.onClick = [this] { stepPreset (1); };
    presetLabel.setText ("PRESET", juce::dontSendNotification);
    presetLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    for (juce::Component* c : { (juce::Component*) &presetLabel, (juce::Component*) &prevPreset,
                                (juce::Component*) &presetBox, (juce::Component*) &nextPreset })
        addAndMakeVisible (c);

    status.setFont (juce::FontOptions (12.0f));
    status.setColour (juce::Label::textColourId, juce::Colours::lightgrey);
    status.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (status);

    setSize (820, 504);
    timerCallback();
    startTimerHz (30);
}

FractureEditor::~FractureEditor()
{
    stopTimer();
}

void FractureEditor::setupKnob (Knob& k, const char* id, const juce::String& name)
{
    k.param = proc.apvts.getParameter (id);
    auto& s = k.slider;
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 90, 18);
    s.setRange (0.0, 1.0);
    s.setDoubleClickReturnValue (true, k.param->getDefaultValue());
    s.setColour (juce::Slider::rotarySliderFillColourId, accent);
    auto* param = k.param;
    s.textFromValueFunction = [param] (double v) { return param->getText (float (v), 32); };
    s.onDragStart = [param] { param->beginChangeGesture(); };
    s.onDragEnd = [param] { param->endChangeGesture(); };
    s.onValueChange = [param, &s]
    {
        const bool dragging = s.isMouseButtonDown();
        if (! dragging) param->beginChangeGesture();
        param->setValueNotifyingHost (float (s.getValue()));
        if (! dragging) param->endChangeGesture();
    };
    addAndMakeVisible (s);

    k.label.setText (name, juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    addAndMakeVisible (k.label);
}

float FractureEditor::plain (const char* id) const
{
    auto* p = proc.apvts.getParameter (id);
    return p->convertFrom0to1 (p->getValue());
}

void FractureEditor::setParam (const char* id, float plainValue)
{
    auto* p = proc.apvts.getParameter (id);
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
    p->endChangeGesture();
}

void FractureEditor::recallPreset (int index)
{
    lastPreset = index;
    proc.applyFactoryPreset (index);
    timerCallback();
}

void FractureEditor::stepPreset (int delta)
{
    const int count = int (fracture::kFactoryPresets.size());
    int from = proc.matchingFactoryPreset();
    if (from < 0) from = lastPreset;
    recallPreset (from < 0 ? (delta > 0 ? 0 : count - 1) : (from + delta + count) % count);
}

void FractureEditor::timerCallback()
{
    for (auto* group : { primary.data(), random.data() })
    {
        const size_t count = group == primary.data() ? primary.size() : random.size();
        for (size_t i = 0; i < count; ++i)
        {
            auto& k = group[i];
            const double v = k.param->getValue();
            if (! k.slider.isMouseButtonDown() && v != k.slider.getValue())
                k.slider.setValue (v, juce::dontSendNotification);
        }
    }
    freezeButton.setToggleState (plain (ids::freeze) >= 0.5f, juce::dontSendNotification);
    bypassButton.setToggleState (plain (ids::bypass) >= 0.5f, juce::dontSendNotification);
    autoGainButton.setToggleState (plain (ids::autoGain) >= 0.5f, juce::dontSendNotification);
    seedButton.setToggleState (plain (ids::seed) >= 0.5f, juce::dontSendNotification);
    const bool gated = plain (ids::seedMode) >= 0.5f;
    seedModeButton.setButtonText (gated ? "SEED: GATED" : "SEED: CONTINUOUS");
    const int q = juce::roundToInt (plain (ids::quality));
    if (qualityBox.getSelectedItemIndex() != q)
        qualityBox.setSelectedItemIndex (q, juce::dontSendNotification);

    if (const int match = proc.matchingFactoryPreset(); match >= 0)
    {
        lastPreset = match;
        if (presetBox.getSelectedItemIndex() != match)
            presetBox.setSelectedItemIndex (match, juce::dontSendNotification);
    }
    else
    {
        const juce::String text = lastPreset >= 0
            ? juce::String (fracture::kFactoryPresets[size_t (lastPreset)].name) + " (edited)"
            : juce::String ("Custom settings");
        if (presetBox.getText() != text)
            presetBox.setText (text, juce::dontSendNotification);
    }

    juce::StringArray notes;
    const double sr = proc.currentSampleRate.load();
    if (sr > 0.0) notes.add (juce::String (sr / 1000.0, 1) + " kHz");
    if (proc.qualityPending.load()) notes.add ("quality change waits for Freeze off");
    if (plain (ids::size) > 0.99f) notes.add ("delay mode: Density/Time set the delay, Seed taps tempo (unauditioned)");
    if (plain (ids::freeze) >= 0.5f) notes.add ("FROZEN");
    notes.add ("factory presets provisional until the owner's audition");
    status.setText (notes.joinIntoString ("  |  "), juce::dontSendNotification);
}

void FractureEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    auto area = getLocalBounds().reduced (10);
    auto header = area.removeFromTop (34);
    area.removeFromTop (34);  // preset row
    g.setColour (accent);
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawText ("FRACTURE", header.removeFromLeft (200), juce::Justification::centredLeft);
    g.setColour (juce::Colours::grey);
    g.setFont (juce::FontOptions (12.0f));
    // UTF-8 source text must be marked as such: a plain literal is read as ASCII.
    g.drawText (juce::String (juce::CharPointer_UTF8 (
                    "granular texture | based on Beads DSP by \xc3\x89milie Gillet (MIT) | temporary editor")),
                header, juce::Justification::centredRight);
    g.setColour (panel);
    g.fillRoundedRectangle (area.removeFromTop (330).toFloat(), 6.0f);
}

void FractureEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    area.removeFromTop (34);
    auto presets = area.removeFromTop (34).reduced (0, 3);
    presetLabel.setBounds (presets.removeFromLeft (70));
    prevPreset.setBounds (presets.removeFromLeft (32));
    presetBox.setBounds (presets.removeFromLeft (260).reduced (4, 0));
    nextPreset.setBounds (presets.removeFromLeft (32));
    auto knobs = area.removeFromTop (330).reduced (8);
    const int cellW = knobs.getWidth() / 6;
    const int rowH = knobs.getHeight() / 2;

    auto place = [&] (Knob& k, juce::Rectangle<int> cell)
    {
        k.label.setBounds (cell.removeFromTop (18));
        k.slider.setBounds (cell.reduced (4, 0));
    };
    auto top = knobs.removeFromTop (rowH);
    auto bottom = knobs;
    // Row 1: Density Time Size Shape | Pitch Feedback
    // Row 2: four randomizers         | Mix Reverb
    for (int i = 0; i < 6; ++i) place (primary[size_t (i)], top.removeFromLeft (cellW));
    for (int i = 0; i < 4; ++i) place (random[size_t (i)], bottom.removeFromLeft (cellW));
    place (primary[6], bottom.removeFromLeft (cellW));
    place (primary[7], bottom.removeFromLeft (cellW));

    area.removeFromTop (10);
    auto buttons = area.removeFromTop (44);
    const int bw = buttons.getWidth() / 6;
    freezeButton.setBounds (buttons.removeFromLeft (bw).reduced (4));
    seedButton.setBounds (buttons.removeFromLeft (bw).reduced (4));
    seedModeButton.setBounds (buttons.removeFromLeft (bw).reduced (4));
    qualityBox.setBounds (buttons.removeFromLeft (bw).reduced (4, 10));
    autoGainButton.setBounds (buttons.removeFromLeft (bw).reduced (4));
    bypassButton.setBounds (buttons.reduced (4));
    area.removeFromTop (6);
    status.setBounds (area.removeFromTop (22));
}
