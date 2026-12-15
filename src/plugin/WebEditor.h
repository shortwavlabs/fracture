// FRACTURE — the production editor: a WebView page (web/) over the processor.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// The processor stays authoritative. Parameters reach the page through one
// WebSliderRelay each, linked by PolledWebLink (no parameter listeners: host
// automation costs the audio thread nothing on the editor's behalf). Everything
// else (preset selection and library, calibration, size, the input meter) is polled
// by the same 30 Hz message-thread timer and sent only when it changed.

#pragma once

#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"
#include "PolledWebLink.h"

class FractureWebEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FractureWebEditor (FractureProcessor&);
    ~FractureWebEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;

    // False where the platform's WebView cannot run the page (Windows without the
    // WebView2 runtime): createEditor then opens the native engineering editor.
    static bool webViewAvailable();
    // The size actually used: the saved one, or the largest that fits the screen.
    static int effectiveSizeIndex (int saved, juce::Rectangle<int> screenArea);

    // Test seams: the page boundary, without a page.
    const juce::WebBrowserComponent::Options& browserOptions() const noexcept { return options; }
    float relayValue (const juce::String& parameterId) const;
    const juce::var& lastStatus() const noexcept { return status; }
    const juce::var& lastTexts() const noexcept { return texts; }
    float lastMeterDb() const noexcept { return meterDb; }
    int pageSyncCount() const noexcept { return pageSyncs; }  // the page calls fractureSync once it has started
    void poll() { timerCallback(); }

    static constexpr juce::uint32 kSeedLockHoldMs = 4000;  // beads/ui.cc long_press_duration[SWITCH_SEED]
    static constexpr float kMeterFloorDb = -60.0f;

private:
    void timerCallback() override;
    juce::var makeStatus() const;
    void sendStatus (bool force);
    void sendMeter();
    void sendTexts();
    void resendAll();
    void applySize (int index);
    void pressSeed (bool down);
    juce::WebBrowserComponent::Options makeOptions();
    juce::var presetOperation (const juce::Array<juce::var>& args);

    FractureProcessor& proc;
    std::vector<juce::RangedAudioParameter*> params;            // every parameter, in host order
    std::vector<std::unique_ptr<juce::WebSliderRelay>> relays;  // one per parameter, before the browser
    juce::WebBrowserComponent::Options options;
    juce::WebBrowserComponent browser;
    std::vector<std::unique_ptr<fracture::PolledWebLink>> links;  // after the browser
    std::vector<float> textValues;  // the value each parameter's text was last sent for
    juce::var status;
    juce::String statusJson;
    juce::var texts;  // the last fractureText event
    juce::StringArray userNames;  // the library's names, rescanned only when its revision changes
    uint32_t userNamesRevision = 0;
    bool userNamesValid = false;
    float meterDb = kMeterFloorDb;
    int pageSyncs = 0;
    bool seedHeld = false;
    juce::uint32 seedPressedAt = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractureWebEditor)
};
