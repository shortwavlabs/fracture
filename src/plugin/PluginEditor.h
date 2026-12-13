// FRACTURE — temporary native engineering editor (P0). Not the product UI.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// The editor registers no parameter listeners: a 30 Hz timer polls parameter
// values, so host automation costs the audio thread nothing on its behalf.

#pragma once

#include <array>

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"

class FractureEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FractureEditor (FractureProcessor&);
    ~FractureEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::RangedAudioParameter* param = nullptr;
        juce::Slider slider;
        juce::Label label;
    };

    // SEED: momentary press; pressing in continuous mode switches to gated and a
    // 4 s hold returns to continuous, as on the hardware (beads/ui.cc).
    class SeedButton final : public juce::TextButton
    {
    public:
        std::function<void()> onPress, onRelease;
        void mouseDown (const juce::MouseEvent& e) override { TextButton::mouseDown (e); if (onPress) onPress(); }
        void mouseUp (const juce::MouseEvent& e) override   { TextButton::mouseUp (e); if (onRelease) onRelease(); }
    };

    void timerCallback() override;
    void recallPreset (int index);
    void stepPreset (int delta);
    void setupKnob (Knob&, const char* id, const juce::String& name);
    void setParam (const char* id, float plainValue);
    float plain (const char* id) const;

    FractureProcessor& proc;
    std::array<Knob, 8> primary;
    std::array<Knob, 4> random;
    juce::TextButton freezeButton { "FREEZE" }, seedModeButton, bypassButton { "BYPASS" },
        autoGainButton { "AUTO GAIN" };
    SeedButton seedButton;
    juce::ComboBox qualityBox;
    juce::Label status;
    juce::uint32 seedPressedAt = 0;
    // Factory presets: the list shows the preset the parameters match, or the
    // last one recalled marked "edited". Nothing here is saved with the state.
    juce::TextButton prevPreset { "<" }, nextPreset { ">" };
    juce::ComboBox presetBox;
    juce::Label presetLabel;
    int lastPreset = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractureEditor)
};
