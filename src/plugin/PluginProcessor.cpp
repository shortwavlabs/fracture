// FRACTURE — JUCE audio processor.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.

#include "PluginProcessor.h"
#include "PluginEditor.h"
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
            r (ids::freeze), r (ids::seed), r (ids::seedMode), r (ids::quality), r (ids::bypass), r (ids::autoGain) };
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

void FractureProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", stateVersion, nullptr);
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
    // A parameter the state does not mention (AUTO GAIN in a P0 state) takes its
    // default: APVTS's child-added listener does that (JUCE 9.0.3; tested).
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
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

juce::AudioProcessorEditor* FractureProcessor::createEditor()
{
    return new FractureEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FractureProcessor();
}
