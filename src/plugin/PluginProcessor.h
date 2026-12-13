// FRACTURE — JUCE audio processor.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.

#pragma once

#include <atomic>

#include <juce_audio_processors/juce_audio_processors.h>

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

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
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

    juce::AudioProcessorValueTreeState apvts;

    // Read by the editor (message thread), written by the audio thread.
    std::atomic<bool> qualityPending { false };
    std::atomic<int> activeQuality { 0 };
    std::atomic<double> currentSampleRate { 0.0 };

    static constexpr int stateVersion = 1;

private:
    void process (juce::AudioBuffer<float>&, bool forceBypass);
    fracture::EngineSettings readSettings() const;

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
    } raw;
    juce::AudioParameterBool* bypassParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FractureProcessor)
};
