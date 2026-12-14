// FRACTURE — JUCE audio processor.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.

#include "PluginProcessor.h"
#include "PluginEditor.h"
#if FRACTURE_WEB_EDITOR
 #include "WebEditor.h"
#endif
#include "factory_presets.h"

namespace
{
using fracture::ApplyPotLaw;
using fracture::PotLaw;

// Every knob stores its raw pot position in [0, 1]; the engine applies the
// upstream laws. Text shows what the position means.
std::unique_ptr<juce::AudioParameterFloat> pot (const char* id, const char* name, float def,
                                                std::function<juce::String (float)> text)
{
    return std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (0.0f, 1.0f), def,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [text] (float v, int) { return text (v); }));
}

juce::String percent (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }

// Upstream, no CV (randomized_parameter.h): clockwise moves every grain toward a
// random value by the amount; anticlockwise draws a per-grain amount up to 3x, a
// more uneven scatter.
juce::String bipolar (float v)
{
    const int amount = juce::roundToInt (ApplyPotLaw (PotLaw::kAttenuverter, v) * 100.0f);
    if (amount == 0) return "off";
    return (amount > 0 ? "+" : "") + juce::String (amount) + "%";
}

juce::String semitones (float v)
{
    const float st = ApplyPotLaw (PotLaw::kDetune, v);
    return juce::String (st, std::abs (st - std::round (st)) < 0.05f ? 0 : 1) + " st";
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    // Defaults: an audible guitar texture. Random grains right of the density
    // centre (the centre itself makes no periodic grains), Time near the newest
    // audio, moderate feedback, randomization off. Density 0.9 / Mix 0.6: with
    // plucked input the wet sits about 10 dB under the dry (0.8 / 0.5: about 20 dB).
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back (pot (ids::density, "Density", 0.90f, percent));
    p.push_back (pot (ids::time, "Time", 0.20f, percent));
    p.push_back (pot (ids::size, "Size", 0.55f,
                      [] (float v) { return v > 0.99f ? juce::String ("delay") : percent (v); }));
    p.push_back (pot (ids::shape, "Shape", 0.40f, percent));
    p.push_back (pot (ids::pitch, "Pitch", 0.50f, semitones));
    p.push_back (pot (ids::feedback, "Feedback", 0.30f, percent));
    p.push_back (pot (ids::mix, "Mix", 0.60f, percent));
    p.push_back (pot (ids::reverb, "Reverb", 0.30f, percent));
    p.push_back (pot (ids::timeRandom, "Time Random", 0.50f, bipolar));
    p.push_back (pot (ids::sizeRandom, "Size Random", 0.50f, bipolar));
    p.push_back (pot (ids::shapeRandom, "Shape Random", 0.50f, bipolar));
    p.push_back (pot (ids::pitchRandom, "Pitch Random", 0.50f, bipolar));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::freeze, 1 }, "Freeze", false));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::seed, 1 }, "Seed", false));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { ids::seedMode, 1 }, "Seed Mode", juce::StringArray { "Continuous", "Gated" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { ids::quality, 1 }, "Quality",
        juce::StringArray { "Digital", "Vintage Digital", "Clean Tape", "Dirty Tape" }, 0));
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::bypass, 1 }, "Bypass", false));
    // P1. Hint 2: higher than every P0 parameter, so it is listed after them in AU hosts.
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ids::autoGain, 2 }, "Auto Gain", false));
    // P3. Hint 3: after every P0 and P1 parameter in AU hosts. 0.01 dB steps,
    // snapped in decimal so that 0 dB (the default) is exactly 0.
    p.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { ids::outputTrim, 3 }, "Output Trim",
        juce::NormalisableRange<float> (
            -24.0f, 12.0f,
            [] (float a, float b, float x) { return a + (b - a) * x; },
            [] (float a, float b, float v) { return (v - a) / (b - a); },
            [] (float a, float b, float v) { return juce::jlimit (a, b, std::round (v * 100.0f) / 100.0f); }),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (
            [] (float v, int) { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; })));
    return { p.begin(), p.end() };
}
}  // namespace

FractureProcessor::FractureProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::mono(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FRACTURE", createLayout())
{
    auto r = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    raw = { r (ids::density), r (ids::time), r (ids::size), r (ids::shape), r (ids::pitch),
            r (ids::feedback), r (ids::mix), r (ids::reverb),
            r (ids::timeRandom), r (ids::sizeRandom), r (ids::shapeRandom), r (ids::pitchRandom),
            r (ids::freeze), r (ids::seed), r (ids::seedMode), r (ids::quality), r (ids::bypass), r (ids::autoGain),
            r (ids::outputTrim) };
    bypassParam = dynamic_cast<juce::AudioParameterBool*> (apvts.getParameter (ids::bypass));
}

bool FractureProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Mono guitar or stereo in, always stereo out.
    const auto in = layouts.getMainInputChannelSet();
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

fracture::EngineSettings FractureProcessor::readSettings() const
{
    fracture::EngineSettings s;
    s.pots.density = raw.density->load();
    s.pots.time = raw.time->load();
    s.pots.size = raw.size->load();
    s.pots.shape = raw.shape->load();
    s.pots.pitch = raw.pitch->load();
    s.pots.feedback = raw.feedback->load();
    s.pots.mix = raw.mix->load();
    s.pots.reverb = raw.reverb->load();
    s.pots.time_random = raw.timeRandom->load();
    s.pots.size_random = raw.sizeRandom->load();
    s.pots.shape_random = raw.shapeRandom->load();
    s.pots.pitch_random = raw.pitchRandom->load();
    s.freeze = raw.freeze->load() >= 0.5f;
    s.seed_pressed = raw.seed->load() >= 0.5f;
    s.seed_gated = raw.seedMode->load() >= 0.5f;
    s.quality = static_cast<fracture::Quality> (juce::jlimit (0, fracture::kNumQualities - 1,
                                                               juce::roundToInt (raw.quality->load())));
    s.bypass = raw.bypass->load() >= 0.5f;
    s.auto_gain = raw.autoGain->load() >= 0.5f;
    // Calibration and trim: exactly 1 at +12 dBu and 0 dB (the signal unchanged).
    const float cal = inputCalibrationDbu.load (std::memory_order_relaxed);
    const float trimDb = raw.outputTrim->load();
    s.input_gain = juce::exactlyEqual (cal, kHouseReferenceDbu) ? 1.0f : std::pow (10.0f, (cal - kHouseReferenceDbu) / 20.0f);
    const float trim = juce::exactlyEqual (trimDb, 0.0f) ? 1.0f : std::pow (10.0f, trimDb / 20.0f);
    s.output_gain = trim / s.input_gain;
    return s;
}

void FractureProcessor::prepareToPlay (double sampleRate, int)
{
    engine.Prepare (sampleRate, readSettings(), getTotalNumInputChannels() == 1);
    setLatencySamples (engine.latency());
    currentSampleRate.store (sampleRate);
    activeQuality.store (static_cast<int> (engine.active_quality()));
    qualityPending.store (false);
}

void FractureProcessor::process (juce::AudioBuffer<float>& buffer, bool forceBypass)
{
    juce::ScopedNoDenormals noDenormals;
    auto settings = readSettings();
    settings.bypass = settings.bypass || forceBypass;

    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || getTotalNumInputChannels() < 1)
    {
        buffer.clear();
        return;
    }
    // In place: the engine reads each input sample before writing that output sample.
    const float* inL = buffer.getReadPointer (0);
    const float* inR = getTotalNumInputChannels() > 1 ? buffer.getReadPointer (1) : nullptr;
    engine.Process (inL, inR, buffer.getWritePointer (0), buffer.getWritePointer (1), n, settings);
    const float peak = engine.input_peak();
    for (float shown = inputPeak.load (std::memory_order_relaxed);
         peak > shown && ! inputPeak.compare_exchange_weak (shown, peak, std::memory_order_relaxed);) {}
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, n);

    qualityPending.store (engine.config_pending(), std::memory_order_relaxed);
    activeQuality.store (static_cast<int> (engine.active_quality()), std::memory_order_relaxed);
}

void FractureProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    process (buffer, false);
}

void FractureProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    process (buffer, true);  // same latency-aligned, crossfaded bypass
}

// Session state beside the parameters. Calibration is stored in half-dB steps,
// an integer, so a host's decimal-comma locale cannot change it.
static constexpr const char* kCalibrationProperty = "inputCalibrationHalfDbu";
static constexpr const char* kEditorSizeProperty = "editorSize";
// The last program applied: a host that replays its stored program number after
// a restore (VST3's Program parameter) then finds it current and applies nothing.
static constexpr const char* kProgramProperty = "lastProgram";

void FractureProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", stateVersion, nullptr);
    state.setProperty (kCalibrationProperty, juce::roundToInt (inputCalibrationDbu.load() * 2.0f), nullptr);
    state.setProperty (kEditorSizeProperty, editorSize.load(), nullptr);
    state.setProperty (kProgramProperty, lastProgram.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void FractureProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    // The recorded buffer is not saved, so a restored Freeze would hold silence;
    // Seed is a momentary press. Both restore released.
    for (auto* child : xml->getChildIterator())
        if (child->hasTagName ("PARAM")
            && (child->getStringAttribute ("id") == ids::freeze || child->getStringAttribute ("id") == ids::seed))
            child->setAttribute ("value", 0.0);
    // Session state, restored without telling the host; absent in older states.
    const int half = xml->getIntAttribute (kCalibrationProperty, juce::roundToInt (kHouseReferenceDbu * 2.0f));
    inputCalibrationDbu.store (juce::jlimit (kCalibrationMinDbu, kCalibrationMaxDbu, float (half) * 0.5f));
    setEditorSize (xml->getIntAttribute (kEditorSizeProperty, kDefaultEditorSize));
    const int program = juce::jlimit (0, getNumPrograms() - 1, xml->getIntAttribute (kProgramProperty, 0));
    xml->removeAttribute (kCalibrationProperty);
    xml->removeAttribute (kEditorSizeProperty);
    xml->removeAttribute (kProgramProperty);
    // A parameter the state does not mention (AUTO GAIN in a P0 state) takes its
    // default: APVTS's child-added listener does that (JUCE 9.0.3; tested).
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    // A host may have set a parameter between its steps (a switch to 0.39):
    // AudioParameterBool keeps that raw value, and replaceState skips a value
    // equal to the snapped one, so the host would keep reading 0.39. Put every
    // parameter on its step (JUCE 9.0.3; found by pluginval 1.0.4, seed 0xacebb6).
    for (auto* param : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            const float v = ranged->getValue(), legal = ranged->convertTo0to1 (ranged->convertFrom0to1 (v));
            if (std::abs (v - legal) > 1e-6f)
                ranged->setValueNotifyingHost (legal);
        }
    // The values now come from the host: no preset is selected.
    presetKind.store (int (PresetKind::none));
    factorySelection.store (-1);
    lastProgram.store (program);
    selectionRevision.fetch_add (1);
}

void FractureProcessor::setInputCalibrationDbu (float dbu)
{
    const float snapped = juce::jlimit (kCalibrationMinDbu, kCalibrationMaxDbu, std::round (dbu * 2.0f) * 0.5f);
    if (! std::isfinite (dbu) || juce::exactlyEqual (snapped, inputCalibrationDbu.load()))
        return;
    inputCalibrationDbu.store (snapped);
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

namespace
{
using PotMember = float fracture::PotPositions::*;
const std::pair<const char*, PotMember> presetPots[] = {
    { ids::density, &fracture::PotPositions::density }, { ids::time, &fracture::PotPositions::time },
    { ids::size, &fracture::PotPositions::size }, { ids::shape, &fracture::PotPositions::shape },
    { ids::pitch, &fracture::PotPositions::pitch }, { ids::feedback, &fracture::PotPositions::feedback },
    { ids::mix, &fracture::PotPositions::mix }, { ids::reverb, &fracture::PotPositions::reverb },
    { ids::timeRandom, &fracture::PotPositions::time_random },
    { ids::sizeRandom, &fracture::PotPositions::size_random },
    { ids::shapeRandom, &fracture::PotPositions::shape_random },
    { ids::pitchRandom, &fracture::PotPositions::pitch_random } };
}

void FractureProcessor::applyFactoryPreset (int index)
{
    if (index < 0 || index >= int (fracture::kFactoryPresets.size()))
        return;
    const auto& preset = fracture::kFactoryPresets[size_t (index)];
    auto set = [this] (const char* id, float plain)
    {
        auto* p = apvts.getParameter (id);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    };
    // Freeze first: a frozen engine holds a quality change back.
    for (auto* id : { ids::freeze, ids::seed, ids::autoGain, ids::bypass })
        set (id, 0.0f);
    for (const auto& [id, member] : presetPots)
        set (id, preset.pots.*member);
    set (ids::quality, float (int (preset.quality)));
    set (ids::seedMode, preset.seed_gated ? 1.0f : 0.0f);
    selectFactory (index);
}

int FractureProcessor::matchingFactoryPreset() const
{
    auto plain = [this] (const char* id)
    {
        auto* p = apvts.getParameter (id);
        return p->convertFrom0to1 (p->getValue());
    };
    for (size_t i = 0; i < fracture::kFactoryPresets.size(); ++i)
    {
        const auto& preset = fracture::kFactoryPresets[i];
        bool same = juce::roundToInt (plain (ids::quality)) == int (preset.quality)
                    && (plain (ids::seedMode) >= 0.5f) == preset.seed_gated;
        for (const auto& [id, member] : presetPots)
            same = same && std::abs (plain (id) - preset.pots.*member) < 1.0e-4f;
        if (same)
            return int (i);
    }
    return -1;
}

// --- Host programs and user presets -----------------------------------------

namespace
{
std::atomic<uint32_t> libraryRevision { 0 };  // process-wide: other instances re-list the folder
constexpr float kModifiedTolerance = 1.0e-5f;  // normalised: a host's float/double echo is not an edit
}

uint32_t FractureProcessor::userPresetLibraryRevision() noexcept { return libraryRevision.load(); }

int FractureProcessor::getNumPrograms() { return int (fracture::kFactoryPresets.size()); }

int FractureProcessor::getCurrentProgram()
{
    const int match = matchingFactoryPreset();
    return match >= 0 ? match : lastProgram.load();
}

void FractureProcessor::setCurrentProgram (int index)
{
    if (index >= 0 && index < getNumPrograms())
        applyFactoryPreset (index);
}

const juce::String FractureProcessor::getProgramName (int index)
{
    if (index < 0 || index >= getNumPrograms())
        return {};
    return fracture::kFactoryPresets[size_t (index)].name;
}

void FractureProcessor::selectFactory (int index)
{
    factorySelection.store (index);
    lastProgram.store (index);
    presetKind.store (int (PresetKind::factory));
    selectionRevision.fetch_add (1);
}

void FractureProcessor::selectUser (const juce::String& name)
{
    userPresetName = name;
    for (size_t i = 0; i < userReference.size(); ++i)
        if (auto* p = apvts.getParameter (fracture::userpresets::kStoredIds[i]))
            userReference[i].store (p->getValue());
    presetKind.store (int (PresetKind::user));
    factorySelection.store (-1);
    selectionRevision.fetch_add (1);
}

bool FractureProcessor::userValuesModified() const
{
    for (size_t i = 0; i < userReference.size(); ++i)
        if (auto* p = apvts.getParameter (fracture::userpresets::kStoredIds[i]))
            if (std::abs (p->getValue() - userReference[i].load()) > kModifiedTolerance)
                return true;
    return false;
}

FractureProcessor::PresetState FractureProcessor::getPresetState() const
{
    PresetState s;
    const int match = matchingFactoryPreset();
    switch (PresetKind (presetKind.load()))
    {
        case PresetKind::user:
            s.kind = PresetKind::user;
            s.userName = userPresetName;
            s.modified = userValuesModified();
            break;
        case PresetKind::factory:
            s.kind = PresetKind::factory;
            s.factoryIndex = factorySelection.load();
            s.modified = match != s.factoryIndex;
            break;
        case PresetKind::none:
            if (match >= 0)
            {
                s.kind = PresetKind::factory;  // a restored project that sounds as a preset
                s.factoryIndex = match;
            }
            break;
    }
    return s;
}

fracture::userpresets::Outcome FractureProcessor::loadUserPreset (const juce::String& name)
{
    fracture::userpresets::Values values {};
    auto outcome = library.load (name, apvts, values);
    if (! outcome.ok())
        return outcome;
    auto set = [this] (const char* id, float plain)
    {
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (plain));
            p->endChangeGesture();
        }
    };
    // As a factory recall: Freeze and Seed released, Bypass off; then the sound.
    for (auto* id : { ids::freeze, ids::seed, ids::bypass })
        set (id, 0.0f);
    for (size_t i = 0; i < values.size(); ++i)
        set (fracture::userpresets::kStoredIds[i], values[i]);
    selectUser (outcome.name);
    return outcome;
}

fracture::userpresets::Outcome FractureProcessor::saveUserPreset (const juce::String& name, bool overwrite)
{
    fracture::userpresets::Values values {};
    for (size_t i = 0; i < values.size(); ++i)
    {
        auto* p = apvts.getParameter (fracture::userpresets::kStoredIds[i]);
        values[i] = p != nullptr ? p->convertFrom0to1 (p->getValue()) : 0.0f;
    }
    auto outcome = library.save (name, values, overwrite);
    if (outcome.ok())
    {
        libraryRevision.fetch_add (1);
        selectUser (outcome.name);
    }
    return outcome;
}

fracture::userpresets::Outcome FractureProcessor::renameUserPreset (const juce::String& from, const juce::String& to)
{
    const auto stored = library.find (from);
    auto outcome = library.rename (from, to);
    if (outcome.ok())
    {
        libraryRevision.fetch_add (1);
        if (PresetKind (presetKind.load()) == PresetKind::user && userPresetName.equalsIgnoreCase (stored))
        {
            userPresetName = outcome.name;  // the selection follows its file; values and references stay
            selectionRevision.fetch_add (1);
        }
    }
    return outcome;
}

fracture::userpresets::Outcome FractureProcessor::deleteUserPreset (const juce::String& name)
{
    auto outcome = library.remove (name);
    if (outcome.ok())
    {
        libraryRevision.fetch_add (1);
        if (PresetKind (presetKind.load()) == PresetKind::user && userPresetName.equalsIgnoreCase (outcome.name))
        {
            presetKind.store (int (PresetKind::none));  // the sound stays; no preset is selected
            selectionRevision.fetch_add (1);
        }
    }
    return outcome;
}

void FractureProcessor::stepPreset (int delta)
{
    const int factoryCount = getNumPrograms();
    const auto users = library.names();
    const int count = factoryCount + users.size();
    const auto state = getPresetState();
    int from = -1;
    if (state.kind == PresetKind::factory)
        from = state.factoryIndex;
    else if (state.kind == PresetKind::user)
        if (const int u = users.indexOf (state.userName, true); u >= 0)
            from = factoryCount + u;
    const int to = from < 0 ? (delta > 0 ? 0 : count - 1) : ((from + delta) % count + count) % count;
    if (to < factoryCount)
        applyFactoryPreset (to);
    else
        loadUserPreset (users[to - factoryCount]);
}

juce::AudioProcessorEditor* FractureProcessor::createEditor()
{
#if FRACTURE_WEB_EDITOR
    // The native engineering editor stays for diagnostics: FRACTURE_NATIVE_EDITOR=1 in the
    // host's environment, or a system whose WebView cannot run the page.
    if (juce::SystemStats::getEnvironmentVariable ("FRACTURE_NATIVE_EDITOR", {}) != "1"
        && FractureWebEditor::webViewAvailable())
        return new FractureWebEditor (*this);
#endif
    return new FractureEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FractureProcessor();
}
