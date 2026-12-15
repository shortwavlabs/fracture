// FRACTURE — JUCE audio processor.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.

#pragma once

#include <atomic>

#include <juce_audio_processors/juce_audio_processors.h>

#include "UserPresets.h"
#include "engine.h"

namespace ids {
// Stable parameter IDs: never rename or reorder (automation, AU order).
inline constexpr const char* density = "density";
inline constexpr const char* time = "time";
inline constexpr const char* size = "size";
inline constexpr const char* shape = "shape";
inline constexpr const char* pitch = "pitch";
inline constexpr const char* feedback = "feedback";
inline constexpr const char* mix = "mix";
inline constexpr const char* reverb = "reverb";
inline constexpr const char* timeRandom = "timeRandom";
inline constexpr const char* sizeRandom = "sizeRandom";
inline constexpr const char* shapeRandom = "shapeRandom";
inline constexpr const char* pitchRandom = "pitchRandom";
inline constexpr const char* freeze = "freeze";
inline constexpr const char* seed = "seed";
inline constexpr const char* seedMode = "seedMode";
inline constexpr const char* quality = "quality";
inline constexpr const char* bypass = "bypass";
// Added in P1 with version hint 2, so the AU parameter order of P0 is kept.
inline constexpr const char* autoGain = "autoGain";
// Added in P3 with version hint 3: listed after every earlier parameter.
inline constexpr const char* outputTrim = "outputTrim";
}  // namespace ids

class FractureProcessor final : public juce::AudioProcessor
{
public:
    FractureProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return fracture::kTailSeconds; }

    // Host programs: the ten factory presets, in their fixed order. The current
    // program is derived from the values (a matching preset), else the last one
    // applied, so a restored project never reports a stale selection as applied.
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    // Factory presets (src/engine/factory_presets.h), message thread only. A
    // recall sets every pot, Quality and Seed Mode with host gestures, releases
    // Freeze and Seed and turns AUTO GAIN and Bypass off. No preset index is
    // stored: the state stays parameter values only, and the selection shown is
    // derived from them.
    void applyFactoryPreset (int index);
    int matchingFactoryPreset() const;  // -1: the parameters match no preset

    // Interface calibration, "0 dBFS = N dBu" (docs/P3-INTEGRATION.md §3):
    // session state, not a parameter; saved with the host state, never in presets.
    static constexpr float kCalibrationMinDbu = -10.0f, kCalibrationMaxDbu = 24.0f;
    static constexpr float kCalibrationStepDb = 0.5f, kHouseReferenceDbu = 12.0f;
    float getInputCalibrationDbu() const noexcept { return inputCalibrationDbu.load(); }
    void setInputCalibrationDbu (float dbu);  // snapped and clamped; tells the host

    // Editor size (session state): an index into kEditorSizes, logical px, square.
    static constexpr int kEditorSizes[] = { 620, 720, 840, 980 };
    static constexpr int kNumEditorSizes = 4, kDefaultEditorSize = 1;
    int getEditorSize() const noexcept { return editorSize.load(); }
    void setEditorSize (int index) { editorSize.store (juce::jlimit (0, kNumEditorSizes - 1, index)); }

    // Input meter: the largest |input x calibration| since the last call.
    float takeInputPeak() noexcept { return inputPeak.exchange (0.0f); }

    // Preset selection and user presets. Changes happen on the message thread
    // (host program changes on the host's thread); reads use atomics.
    enum class PresetKind { none, factory, user };
    struct PresetState
    {
        PresetKind kind = PresetKind::none;
        int factoryIndex = -1;
        juce::String userName;  // kind user
        bool modified = false;
    };
    PresetState getPresetState() const;  // message thread
    uint32_t presetSelectionRevision() const noexcept { return selectionRevision.load(); }
    static uint32_t userPresetLibraryRevision() noexcept;
    juce::StringArray getUserPresetNames() const { return library.names(); }
    fracture::userpresets::Outcome loadUserPreset (const juce::String& name);
    fracture::userpresets::Outcome saveUserPreset (const juce::String& name, bool overwrite);
    fracture::userpresets::Outcome renameUserPreset (const juce::String& from, const juce::String& to);
    fracture::userpresets::Outcome deleteUserPreset (const juce::String& name);
    void stepPreset (int delta);  // factory presets, then user presets, wrapping
    void setUserPresetLibrary (fracture::userpresets::Library l) { library = std::move (l); }  // tests

    juce::AudioProcessorValueTreeState apvts;

    // Read by the editor (message thread), written by the audio thread.
    std::atomic<bool> qualityPending { false };
    std::atomic<int> activeQuality { 0 };
    std::atomic<double> currentSampleRate { 0.0 };

    static constexpr int stateVersion = 1;

    // What the next block uses (public for tests): parameters, calibration, trim.
    fracture::EngineSettings readSettings() const;

private:
    void process (juce::AudioBuffer<float>&, bool forceBypass);

    fracture::Engine engine;

    struct Raw
    {
        std::atomic<float>* density; std::atomic<float>* time; std::atomic<float>* size;
        std::atomic<float>* shape; std::atomic<float>* pitch; std::atomic<float>* feedback;
        std::atomic<float>* mix; std::atomic<float>* reverb;
        std::atomic<float>* timeRandom; std::atomic<float>* sizeRandom;
        std::atomic<float>* shapeRandom; std::atomic<float>* pitchRandom;
        std::atomic<float>* freeze; std::atomic<float>* seed; std::atomic<float>* seedMode;
        std::atomic<float>* quality; std::atomic<float>* bypass; std::atomic<float>* autoGain;
        std::atomic<float>* outputTrim;
    } raw;
    juce::AudioParameterBool* bypassParam = nullptr;

    void selectFactory (int index);
    void selectUser (const juce::String& name);
    bool userValuesModified() const;

    std::atomic<float> inputCalibrationDbu { kHouseReferenceDbu };
    std::atomic<int> editorSize { kDefaultEditorSize };
    std::atomic<float> inputPeak { 0.0f };

    // A new instance is the Fracture preset (the default values), so an edit reads "Fracture (modified)".
    std::atomic<int> presetKind { int (PresetKind::factory) };
    std::atomic<int> factorySelection { 0 }, lastProgram { 0 };
    std::atomic<uint32_t> selectionRevision { 0 };
    std::array<std::atomic<float>, fracture::userpresets::kStoredIds.size()> userReference {};  // normalised
    juce::String userPresetName;  // message thread
    fracture::userpresets::Library library;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractureProcessor)
};
