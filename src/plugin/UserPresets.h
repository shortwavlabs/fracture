// FRACTURE — user presets: named sounds saved as files, apart from the ten
// factory presets (which stay the host's program list).
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// A user preset stores the sound: the twelve pots, Quality, Seed Mode, AUTO GAIN
// and Output Trim (kStoredIds). Input calibration, the editor size, Bypass,
// Freeze and Seed are never stored and never changed by a load.
//
//   <folder>/<name>.fracturepreset   macOS: ~/Library/Application Support/Shortwav Labs/FRACTURE/Presets
//   <FracturePreset formatVersion="1" pluginVersion="0.4.0"> <PARAM id="density" value="0.9"/> ... </FracturePreset>
//
// A file is read and validated completely before anything is applied. Writes go
// to a hidden temporary file next to the target, are size-checked and replace
// the target with one rename. Deleting moves the file to the Trash, or fails.
// Message-thread work only: never called from the audio callback.

#pragma once

#include <array>

#include <juce_audio_processors/juce_audio_processors.h>

namespace fracture::userpresets
{
inline constexpr int kFormatVersion = 1;
inline constexpr auto kExtension = ".fracturepreset";
inline constexpr auto kRootTag = "FracturePreset";
inline constexpr int kMaxNameLength = 64;
inline constexpr juce::int64 kMaxFileBytes = 64 * 1024;

inline constexpr std::array<const char*, 16> kStoredIds {
    "density", "time", "size", "shape", "pitch", "feedback", "mix", "reverb",
    "timeRandom", "sizeRandom", "shapeRandom", "pitchRandom",
    "quality", "seedMode", "autoGain", "outputTrim" };

using Values = std::array<float, kStoredIds.size()>;  // plain values, kStoredIds order

struct Outcome
{
    juce::String error, name;  // error to show the user, or the stored name
    bool ok() const noexcept { return error.isEmpty(); }
};

juce::File defaultDirectory();

// Empty when |name| may name a new preset, else the reason, for the user.
juce::String nameError (const juce::String& name);

juce::String serialise (const Values&);
// Fills |out| only when it returns no error.
juce::String parse (const juce::String& text, const juce::AudioProcessorValueTreeState&, Values& out);

class Library
{
public:
    // moveDeletedToTrash = false only in tests, which must not fill the Trash.
    explicit Library (juce::File directory = defaultDirectory(), bool moveDeletedToTrash = true)
        : dir (std::move (directory)), trash (moveDeletedToTrash) {}

    const juce::File& directory() const noexcept { return dir; }
    juce::StringArray names() const;                      // natural, case-insensitive order
    juce::String find (const juce::String& name) const;   // the listed name equal ignoring case, or empty
    Outcome save (const juce::String& name, const Values&, bool overwrite) const;
    Outcome load (const juce::String& name, const juce::AudioProcessorValueTreeState&, Values& out) const;
    Outcome rename (const juce::String& from, const juce::String& to) const;
    Outcome remove (const juce::String& name) const;

private:
    juce::File fileFor (const juce::String& name) const { return dir.getChildFile (name + kExtension); }

    juce::File dir;
    bool trash;
};

// Test seam: makes the next writes fail at one step (0: no fault).
enum class WriteFault { none, create, shortWrite, rename };
void injectWriteFault (WriteFault);
} // namespace fracture::userpresets
