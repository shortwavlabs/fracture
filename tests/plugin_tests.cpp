// FRACTURE — plug-in level tests (JUCE, headless). Usage: fracture_plugin_tests [snapshot.png]
// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs; see LICENSE and docs/LICENSING.md.

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <thread>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "factory_presets.h"
#if FRACTURE_WEB_EDITOR
 #include "WebEditor.h"
#endif

// --- Audio-thread allocation counter (macOS malloc_logger hook) -----------------
// Counts every malloc/calloc/realloc on one chosen thread, operator new included.
// macOS only: elsewhere the stress runs but allocations are NOT MEASURED.
#if defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
#define FRACTURE_SANITIZED 1  // their allocators bypass malloc_logger
#endif
#endif
#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#endif
#if defined(__APPLE__) && ! defined(FRACTURE_SANITIZED)
#include <execinfo.h>
#include <pthread.h>
extern "C" {
typedef void(malloc_logger_t)(uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t);
extern malloc_logger_t* malloc_logger;
}
static std::atomic<pthread_t> g_watched { nullptr };
static std::atomic<int> g_allocations { 0 };
// The call stacks of the first few counted allocations (backtrace() does not allocate).
static void* g_stacks[4][16];
static int g_depths[4];
static void CountAllocations (uint32_t type, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
{
    if ((type & 2u) != 0 && pthread_equal (pthread_self(), g_watched.load (std::memory_order_relaxed)))
    {
        const int i = g_allocations.fetch_add (1, std::memory_order_relaxed);
        if (i < 4) g_depths[i] = backtrace (g_stacks[i], 16);
    }
}
static void printStacks (int count)
{
    for (int i = 0; i < std::min (count, 4); ++i)
    {
        char** names = backtrace_symbols (g_stacks[i], g_depths[i]);
        std::printf ("    allocation %d:\n", i + 1);
        for (int f = 1; f < g_depths[i] && f < 9; ++f) std::printf ("      %s\n", names[f]);
        std::free (names);
    }
}
static void watchThisThread() { g_watched.store (pthread_self()); g_allocations.store (0); }
static void unwatch() { g_watched.store (nullptr); }
static constexpr bool kCountsAllocations = true;
#else
static std::atomic<int> g_allocations { 0 };
static void printStacks (int) {}
static void watchThisThread() {}
static void unwatch() {}
static constexpr bool kCountsAllocations = false;
#endif

static int g_failures = 0;
#define CHECK(cond, ...)                                                        \
    do {                                                                        \
        if (! (cond)) {                                                         \
            ++g_failures;                                                       \
            std::printf ("  FAIL line %d: %s — ", __LINE__, #cond);            \
            std::printf (__VA_ARGS__);                                          \
            std::printf ("\n");                                                 \
        }                                                                       \
    } while (0)

static void fillGuitar (juce::AudioBuffer<float>& b, double rate, int64_t& n)
{
    for (int i = 0; i < b.getNumSamples(); ++i, ++n)
    {
        const double t = double (n) / rate;
        const float v = float (0.4 * std::exp (-std::fmod (t, 0.5) * 6.0) * std::sin (juce::MathConstants<double>::twoPi * 196.0 * t));
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            b.setSample (ch, i, v);
    }
}

static void setParam (FractureProcessor& p, const char* id, float plain)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (plain));
}

static float getPlain (FractureProcessor& p, const char* id)
{
    auto* param = p.apvts.getParameter (id);
    return param->convertFrom0to1 (param->getValue());
}

static void testLayoutsAndAudio()
{
    std::printf ("layouts, latency, audio at 44.1/48/96 kHz, both input layouts\n");
    FractureProcessor p;
    CHECK (p.getTotalNumInputChannels() == 1 && p.getTotalNumOutputChannels() == 2, "default not mono->stereo");
    juce::AudioProcessor::BusesLayout l;
    l.inputBuses.add (juce::AudioChannelSet::stereo());
    l.outputBuses.add (juce::AudioChannelSet::stereo());
    CHECK (p.checkBusesLayoutSupported (l), "stereo->stereo refused");
    l.outputBuses.getReference (0) = juce::AudioChannelSet::mono();
    CHECK (! p.checkBusesLayoutSupported (l), "mono output accepted");

    for (bool stereoIn : { false, true })
    {
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            FractureProcessor q;
            if (stereoIn)
            {
                juce::AudioProcessor::BusesLayout s;
                s.inputBuses.add (juce::AudioChannelSet::stereo());
                s.outputBuses.add (juce::AudioChannelSet::stereo());
                CHECK (q.setBusesLayout (s), "could not set stereo input");
            }
            q.prepareToPlay (rate, 512);
            CHECK (q.getLatencySamples() > 0 && q.getLatencySamples() < 400, "latency %d", q.getLatencySamples());
            juce::AudioBuffer<float> b (2, 512);
            juce::MidiBuffer m;
            int64_t n = 0;
            double energy = 0.0;
            bool finite = true;
            for (int k = 0; k < int (rate * 4.0 / 512); ++k)
            {
                fillGuitar (b, rate, n);
                q.processBlock (b, m);
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 512; ++i)
                    {
                        const float v = b.getSample (ch, i);
                        finite = finite && std::isfinite (v);
                        energy += double (v) * v;
                    }
            }
            const double rms = std::sqrt (energy / (rate * 4.0 * 2.0));
            CHECK (finite && rms > 0.01, "%s %.0f Hz: rms %f finite %d", stereoIn ? "stereo" : "mono", rate, rms, finite);
            std::printf ("  %-6s in  %6.0f Hz  latency %3d  output rms %.3f\n", stereoIn ? "stereo" : "mono",
                         rate, q.getLatencySamples(), rms);
        }
    }
}

static const std::pair<const char*, float> kStateValues[] = {
    { ids::density, 0.31f }, { ids::time, 0.77f }, { ids::size, 0.12f }, { ids::shape, 0.9f },
    { ids::pitch, 0.66f }, { ids::feedback, 0.44f }, { ids::mix, 0.21f }, { ids::reverb, 0.83f },
    { ids::timeRandom, 0.1f }, { ids::sizeRandom, 0.95f }, { ids::shapeRandom, 0.3f },
    { ids::pitchRandom, 0.7f }, { ids::seedMode, 1.0f }, { ids::quality, 2.0f }, { ids::bypass, 1.0f },
    { ids::freeze, 1.0f }, { ids::seed, 1.0f }, { ids::autoGain, 1.0f } };

static void checkStateValues (FractureProcessor& b, const char* what)
{
    for (auto& v : kStateValues)
    {
        const bool released = juce::String (v.first) == ids::freeze || juce::String (v.first) == ids::seed;
        // P0 had no AUTO GAIN: its states restore with it off.
        const bool newerThanP0 = juce::String (v.first) == ids::autoGain && juce::String (what) == "P0 state";
        const float want = released || newerThanP0 ? 0.0f : v.second;
        CHECK (std::abs (getPlain (b, v.first) - want) < 1e-4f, "%s: %s restored %f, want %f", what, v.first,
               getPlain (b, v.first), want);
    }
}

static juce::MemoryBlock stateWithTestValues()
{
    FractureProcessor a;
    for (auto& v : kStateValues) setParam (a, v.first, v.second);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    return state;
}

static void testStateRoundTrip()
{
    std::printf ("state round trip\n");
    const juce::MemoryBlock state = stateWithTestValues();
    FractureProcessor b;
    b.setStateInformation (state.getData(), int (state.getSize()));
    checkStateValues (b, "round trip");
    // Garbage and foreign state are ignored, not crashes.
    const char junk[] = "not a state";
    b.setStateInformation (junk, int (sizeof (junk)));
    CHECK (std::abs (getPlain (b, ids::density) - 0.31f) < 1e-4f, "junk state changed parameters");
}

// A state saved by the approved P0 build (tests/fixtures/p0-state.bin, written
// by --write-p0-state at the P0 source) must keep restoring.
// D5: the state holds parameters only, never captured audio: its size does
// not change with what the instance has recorded.
// pluginval 1.0.4, seed 0xacebb6 (CI run 49388422820): a host sets a switch
// between steps (Seed to 0.391); AudioParameterBool keeps that raw value, and
// APVTS's restore skips a value equal to the snapped one (0), so the host kept
// reading 0.391 after the restore. The restore must leave every parameter on a
// legal step.
static void testRestoreSnapsBetweenSteps()
{
    std::printf ("restore leaves every parameter on a legal step\n");
    FractureProcessor p;
    setParam (p, ids::autoGain, 1.0f);  // so that 0.7 snaps to the stored value too
    juce::MemoryBlock state;
    p.getStateInformation (state);
    const std::pair<const char*, float> between[] = {
        { ids::seed, 0.391151f }, { ids::freeze, 0.3f }, { ids::bypass, 0.45f }, { ids::autoGain, 0.7f },
    };
    for (auto [id, raw] : between)
        p.apvts.getParameter (id)->setValueNotifyingHost (raw);
    p.setStateInformation (state.getData(), int (state.getSize()));
    for (auto* param : p.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param);
        const float v = ranged->getValue(), legal = ranged->convertTo0to1 (ranged->convertFrom0to1 (v));
        CHECK (std::abs (v - legal) < 1e-6f, "%s left at %.6f after a restore (legal %.6f)",
               ranged->paramID.toRawUTF8(), double (v), double (legal));
    }
    for (auto* id : { ids::seed, ids::freeze, ids::bypass })
        CHECK (juce::exactlyEqual (p.apvts.getParameter (id)->getValue(), 0.0f), "%s not restored to 0", id);
    CHECK (juce::exactlyEqual (p.apvts.getParameter (ids::autoGain)->getValue(), 1.0f), "autoGain not restored to 1");
}

static void testStateExcludesAudio()
{
    std::printf ("state excludes captured audio\n");
    FractureProcessor fresh, played;
    played.prepareToPlay (48000.0, 512);
    juce::AudioBuffer<float> b (2, 512);
    juce::MidiBuffer m;
    int64_t n = 0;
    for (int k = 0; k < 300; ++k) { fillGuitar (b, 48000.0, n); played.processBlock (b, m); }
    juce::MemoryBlock a, c;
    fresh.getStateInformation (a);
    played.getStateInformation (c);
    CHECK (a == c, "state changed after recording audio (%d vs %d bytes)", int (a.getSize()), int (c.getSize()));
    CHECK (c.getSize() < 4096, "state is %d bytes", int (c.getSize()));
    std::printf ("  %d bytes, identical before and after recording 3.2 s\n", int (c.getSize()));
}

static void testP0State()
{
    std::printf ("P0 state restores\n");
    juce::MemoryBlock p0;
    CHECK (juce::File (FRACTURE_FIXTURES_DIR "/p0-state.bin").loadFileAsData (p0), "missing P0 state fixture");
    FractureProcessor b;
    setParam (b, ids::autoGain, 1.0f);  // must not survive a P0 state
    b.setStateInformation (p0.getData(), int (p0.getSize()));
    checkStateValues (b, "P0 state");
}

// Delivers the message thread's pending work for about |seconds|.
#if ! defined(__APPLE__)
// Implemented in juce_Messaging_linux.cpp and juce_Messaging_windows.cpp (JUCE's plug-in client and file chooser
// declare it the same way): JUCE_MODAL_LOOPS_PERMITTED is off, so runDispatchLoopUntil does not exist.
namespace juce::detail { bool dispatchNextMessageOnSystemQueue (bool returnIfNoPendingMessages); }
#endif

// Runs the message loop for a while, so that messages (a web page's native calls, timers) are delivered.
static void pumpMessages (double seconds)
{
#if defined(__APPLE__)
    CFRunLoopRunInMode (kCFRunLoopDefaultMode, seconds, false);
#else
    const double end = juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0;
    while (juce::Time::getMillisecondCounterHiRes() < end)
        if (! juce::detail::dispatchNextMessageOnSystemQueue (true))
            std::this_thread::sleep_for (std::chrono::milliseconds (1));
#endif
}

enum class EditorCase { closed, open, stockWebAttachments };

static void testAudioThreadAllocations (EditorCase editorCase)
{
    static const char* const names[] = { "closed", "open", "none, JUCE's stock web attachments (negative control)" };
    std::printf ("audio-thread allocations, editor %s, automation from the audio thread\n", names[int (editorCase)]);
    FractureProcessor p;
    p.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    if (editorCase == EditorCase::open)
    {
        editor.reset (p.createEditor());
        const auto& opened = *editor;
        std::printf ("  editor: %s\n", typeid (opened).name());
    }
    // The control: relays linked by JUCE's own attachments, which listen to the
    // parameters and post from the audio thread. The count must see them.
    std::vector<std::unique_ptr<juce::WebSliderRelay>> relays;
    std::vector<std::unique_ptr<juce::WebSliderParameterAttachment>> stock;
    if (editorCase == EditorCase::stockWebAttachments)
        for (auto* param : p.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            {
                relays.push_back (std::make_unique<juce::WebSliderRelay> (ranged->paramID));
                stock.push_back (std::make_unique<juce::WebSliderParameterAttachment> (*ranged, *relays.back()));
            }

    std::atomic<int> counted { -1 }, control { -1 };
    std::atomic<bool> finished { false };
    std::thread audio ([&]
    {
        juce::AudioBuffer<float> b (2, 256);
        juce::MidiBuffer m;
        int64_t n = 0;
        auto block = [&] (int k)
        {
            fillGuitar (b, 48000.0, n);
            // A DAW playing automation: new values every callback, every kind.
            setParam (p, ids::density, 0.5f + 0.4f * float (k % 7) / 7.0f);
            setParam (p, ids::pitch, float (k % 11) / 11.0f);
            setParam (p, ids::mix, float (k % 5) / 5.0f);
            setParam (p, ids::freeze, float ((k / 50) % 2));
            setParam (p, ids::seed, float (k % 9 == 0));
            setParam (p, ids::quality, float ((k / 200) % 4));
            setParam (p, ids::bypass, float ((k / 300) % 2));
            setParam (p, ids::autoGain, float ((k / 70) % 2));
            p.processBlock (b, m);
        };
        for (int k = 0; k < 400; ++k) block (k);  // warm-up: first-touch thread-local storage
        watchThisThread();
        for (int k = 400; k < 4000; ++k) block (k);
        counted.store (g_allocations.load());
        // Positive control: must be seen. volatile stops clang eliding the malloc/free pair.
        void* volatile probe = std::malloc (64);
        control.store (g_allocations.load() - counted.load());
        std::free (probe);
        unwatch();
        finished.store (true);
    });
    // The message thread runs meanwhile, as in a host: the editor's timer polls, and
    // anything the audio thread posted is delivered (so it can post again).
    while (! finished.load())
        pumpMessages (0.005);
    audio.join();
    if (! kCountsAllocations)
    {
        std::printf ("  allocations: NOT MEASURED (the counter needs macOS, without a sanitizer); stress ran, 3600 callbacks\n");
        return;
    }
    CHECK (control.load() >= 1, "positive control not counted: the counter is blind");
    if (editorCase == EditorCase::stockWebAttachments)
        CHECK (counted.load() > 0, "JUCE's stock web attachments allocated nothing: the count cannot see what the editor avoids");
    else
        CHECK (counted.load() == 0, "%d allocations on the audio thread", counted.load());
    std::printf ("  allocations in 3600 callbacks: %d (positive control seen: %s)\n", counted.load(),
                 control.load() >= 1 ? "yes" : "NO");
}

// Logic addresses AU parameters by their index in JUCE's list: sorted by the
// ID's hash (masked to 31 bits), then stable-sorted by version hint. The P0
// list below is frozen; parameters added later must come after it.
static void testAuParameterOrder()
{
    std::printf ("AU parameter order (as JUCE's AU wrapper lists it)\n");
    static const char* const p0Order[] = {
        "mix", "seed", "size", "time", "pitch", "shape", "quality", "timeRandom", "bypass",
        "shapeRandom", "freeze", "seedMode", "pitchRandom", "reverb", "density", "feedback", "sizeRandom" };
    struct Entry { juce::String id; int hash, hint; };
    FractureProcessor p;
    std::vector<Entry> now;
    for (auto* param : p.getParameters())
        if (auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*> (param))
            now.push_back ({ w->getParameterID(), w->getParameterID().hashCode() & 0x7fffffff, param->getVersionHint() });
    std::sort (now.begin(), now.end(), [] (auto& a, auto& b) { return a.hash < b.hash; });
    std::stable_sort (now.begin(), now.end(), [] (auto& a, auto& b) { return a.hint < b.hint; });
    CHECK (now.size() == 19, "%d parameters, want P0's 17, autoGain (P1) and outputTrim (P3)", int (now.size()));
    for (size_t i = 0; i < 17 && i < now.size(); ++i)
        CHECK (now[i].id == p0Order[i], "AU index %d: %s, P0 had %s", int (i), now[i].id.toRawUTF8(), p0Order[i]);
    CHECK (now.size() > 18 && now[17].id == ids::autoGain, "autoGain is not at its P1 index 17");
    CHECK (now.back().id == ids::outputTrim, "outputTrim is not listed last");
}

// C2: allocations from the very first callback of a new audio thread: cold
// start, a change of audio thread, and a repeated prepare.
static void testFirstCallbackAllocations()
{
    std::printf ("audio-thread allocations from the first callback (macOS check)\n");
    FractureProcessor p;
    p.prepareToPlay (48000.0, 64);
    auto run = [&] (const char* what)
    {
        int counted = 0;
        std::thread audio ([&]
        {
            juce::AudioBuffer<float> b (2, 64);
            juce::MidiBuffer m;
            int64_t n = 0;
            watchThisThread();
            for (int k = 0; k < 200; ++k)
            {
                fillGuitar (b, 48000.0, n);
                p.processBlock (b, m);
            }
            counted = g_allocations.load();
            unwatch();
        });
        audio.join();
        if (! kCountsAllocations) { std::printf ("  %s: NOT MEASURED\n", what); return; }
        // Exactly one: dyld creating the thread_local RNG state (stmlib overlay)
        // on its first use on this thread. Documented; see docs/evidence.
        std::printf ("  %s: %d allocations in the first 200 callbacks\n", what, counted);
        CHECK (counted == 1, "%s: %d allocations, want exactly the one thread_local instantiation", what, counted);
        if (counted != 1) printStacks (counted);
    };
    run ("cold start, first audio thread");
    run ("same instance, a new audio thread");
    p.prepareToPlay (48000.0, 64);
    run ("after a repeated prepare, a new audio thread");
}

// C3 and C6: callback times, report only (a shared CI runner's numbers are
// not the product's). Steady state at 48 kHz in 64- and 32-frame blocks with
// automation; and every one of the 12 media changes, whose callback clears
// and re-initialises the recorded buffer.
static void testCallbackTiming()
{
    std::printf ("callback times (Release build, this machine; report only)\n");
    using clock = std::chrono::steady_clock;
    for (int block : { 64, 32 })
    {
        FractureProcessor p;
        p.prepareToPlay (48000.0, block);
        juce::AudioBuffer<float> b (2, block);
        juce::MidiBuffer m;
        int64_t n = 0;
        std::vector<double> times;
        const int callbacks = int (30.0 * 48000.0 / block);
        times.reserve (size_t (callbacks));
        for (int k = 0; k < callbacks; ++k)
        {
            if (k % 50 == 0) setParam (p, ids::size, float ((k / 50) % 10) / 10.0f);
            fillGuitar (b, 48000.0, n);
            const auto t0 = clock::now();
            p.processBlock (b, m);
            times.push_back (std::chrono::duration<double, std::micro> (clock::now() - t0).count());
        }
        std::vector<double> sorted (times.begin() + 100, times.end());  // after the first callbacks
        std::sort (sorted.begin(), sorted.end());
        double mean = 0.0;
        for (double t : sorted) mean += t;
        mean /= double (sorted.size());
        const double period = 1e6 * block / 48000.0;
        std::printf ("  48 kHz / %d (period %.0f us), Digital, 30 s: mean %.1f us (%.1f%%), p99 %.1f, "
                     "max %.1f us (%.1f%%); first callback %.1f us\n", block, period, mean, 100.0 * mean / period,
                     sorted[size_t (0.99 * double (sorted.size()))], sorted.back(), 100.0 * sorted.back() / period,
                     times.front());

        // Second pass: caches flushed (128 MB written) before every callback
        // while the change is pending, so the clear runs from cold memory.
        std::vector<unsigned char> flush (size_t (128) << 20);
        for (bool cold : { false, true })
        {
        double worst = 0.0;
        for (int from = 0; from < 4; ++from)
            for (int to = 0; to < 4; ++to)
            {
                if (from == to) continue;
                setParam (p, ids::quality, float (from));
                for (int k = 0; k < int (48000 / block); ++k) { fillGuitar (b, 48000.0, n); p.processBlock (b, m); }
                CHECK (p.activeQuality.load() == from, "medium %d not active", from);
                setParam (p, ids::quality, float (to));
                double at_switch = -1.0, others = 0.0;
                for (int k = 0; k < int (48000 / block); ++k)
                {
                    fillGuitar (b, 48000.0, n);
                    if (cold && p.qualityPending.load())
                        for (size_t i = 0; i < flush.size(); i += 64) flush[i] = (unsigned char) (flush[i] + 1);
                    const int before = p.activeQuality.load();
                    const auto t0 = clock::now();
                    p.processBlock (b, m);
                    const double t = std::chrono::duration<double, std::micro> (clock::now() - t0).count();
                    if (before != p.activeQuality.load()) at_switch = t; else others = std::max (others, t);
                }
                CHECK (at_switch >= 0.0, "medium %d -> %d did not switch", from, to);
                if (! cold)
                    std::printf ("    %d -> %d: switching callback %.1f us (%.1f%%), others max %.1f us\n",
                                 from, to, at_switch, 100.0 * at_switch / period, others);
                worst = std::max (worst, at_switch);
            }
        std::printf ("  worst media change at 48 kHz / %d%s: %.1f us = %.1f%% of the period\n",
                     block, cold ? ", caches flushed" : "", worst, 100.0 * worst / period);
        }
    }
}

// C5: two instances with different settings, each on its own audio thread,
// while a third thread automates both and saves their state, give exactly
// what each gives alone. (Run under ThreadSanitizer too: build-san.)
static void testConcurrentInstances()
{
    std::printf ("two instances on two audio threads, automation and state saves from a third\n");
    auto configure = [] (FractureProcessor& p, int which)
    {
        setParam (p, ids::quality, which == 0 ? 0.0f : 3.0f);
        setParam (p, ids::timeRandom, which == 0 ? 0.8f : -0.6f);
        setParam (p, ids::pitchRandom, which == 0 ? 0.5f : 0.9f);
        setParam (p, ids::density, which == 0 ? 0.7f : 0.3f);
        p.prepareToPlay (48000.0, 64);
    };
    auto render = [] (FractureProcessor& p, std::vector<float>& out)
    {
        juce::AudioBuffer<float> b (2, 64);
        juce::MidiBuffer m;
        int64_t n = 0;
        for (int k = 0; k < 1500; ++k)
        {
            fillGuitar (b, 48000.0, n);
            p.processBlock (b, m);
            out.insert (out.end(), b.getReadPointer (0), b.getReadPointer (0) + 64);
        }
    };
    std::vector<float> alone[2], together[2];
    for (int w = 0; w < 2; ++w)
    {
        FractureProcessor p;
        configure (p, w);
        render (p, alone[w]);
    }
    FractureProcessor a, b;
    configure (a, 0);
    configure (b, 1);
    std::atomic<bool> done { false };
    std::thread ta ([&] { render (a, together[0]); });
    std::thread tb ([&] { render (b, together[1]); });
    std::thread host ([&]
    {
        // Gestures that leave each instance's values where they were, and saves.
        int k = 0;
        while (! done.load())
        {
            for (auto* p : { &a, &b })
            {
                auto* param = p->apvts.getParameter (ids::mix);
                param->setValueNotifyingHost (param->getValue());
                juce::MemoryBlock state;
                p->getStateInformation (state);
            }
            if (++k > 100000) break;
            std::this_thread::yield();
        }
    });
    ta.join();
    tb.join();
    done.store (true);
    host.join();
    for (int w = 0; w < 2; ++w)
        CHECK (together[w] == alone[w], "instance %d differs when run concurrently", w);
    CHECK (alone[0] != alone[1], "the two settings render the same");
}

// --- Factory presets: recall, host gestures, state, Freeze ---------------------
struct GestureCount final : juce::AudioProcessorListener
{
    std::map<int, int> begins, ends;  // by parameter index
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int i) override { ++begins[i]; }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int i) override { ++ends[i]; }
};

static void testFactoryPresets()
{
    std::printf ("factory presets\n");
    // The ids, names and order are permanent: a host program list or a saved
    // selection may come to depend on them.
    const char* const expected[][2] = { { "fracture", "Fracture" }, { "tape-echo", "Tape Echo" },
        { "afterglow", "Afterglow" }, { "celestial", "Celestial" }, { "displacement", "Displacement" },
        { "stutter", "Stutter" }, { "shatter", "Shatter" }, { "resonance", "Resonance" },
        { "suspension", "Suspension" }, { "degraded-memory", "Degraded Memory" } };
    CHECK (fracture::kFactoryPresets.size() == std::size (expected), "%zu presets", fracture::kFactoryPresets.size());
    for (size_t i = 0; i < std::min (fracture::kFactoryPresets.size(), std::size (expected)); ++i)
        CHECK (std::strcmp (fracture::kFactoryPresets[i].id, expected[i][0]) == 0
                   && std::strcmp (fracture::kFactoryPresets[i].name, expected[i][1]) == 0,
               "preset %zu is %s", i, fracture::kFactoryPresets[i].id);

    {
        FractureProcessor p;
        CHECK (p.matchingFactoryPreset() == 0, "a new instance is not Fracture (%d)", p.matchingFactoryPreset());
    }

    const int count = int (fracture::kFactoryPresets.size());
    int passed = 0;
    for (int i = 0; i < count; ++i)
    {
        const auto& preset = fracture::kFactoryPresets[size_t (i)];
        FractureProcessor p;
        p.prepareToPlay (48000.0, 256);
        juce::AudioBuffer<float> buffer (2, 256);
        juce::MidiBuffer midi;
        int64_t n = 0;
        // Start from the next preset, frozen, with everything a recall turns off on.
        p.applyFactoryPreset ((i + 1) % count);
        for (auto* id : { ids::freeze, ids::autoGain, ids::bypass })
            setParam (p, id, 1.0f);
        for (int b = 0; b < 200; ++b) { fillGuitar (buffer, 48000.0, n); p.processBlock (buffer, midi); }

        GestureCount gestures;
        p.addListener (&gestures);
        p.applyFactoryPreset (i);
        p.removeListener (&gestures);
        bool finite = true;
        for (int b = 0; b < 200; ++b)
        {
            fillGuitar (buffer, 48000.0, n);
            p.processBlock (buffer, midi);
            for (int c = 0; c < 2; ++c)
                for (int s = 0; s < buffer.getNumSamples(); ++s)
                    finite = finite && std::isfinite (buffer.getSample (c, s));
        }

        bool balanced = gestures.begins.size() == 18 && gestures.ends.size() == 18;
        for (const auto& [index, begun] : gestures.begins)
            balanced = balanced && begun == 1 && gestures.ends[index] == 1;
        juce::MemoryBlock state;
        p.getStateInformation (state);
        FractureProcessor restored;
        restored.setStateInformation (state.getData(), int (state.getSize()));

        const bool ok = p.matchingFactoryPreset() == i && finite && balanced
                        && getPlain (p, ids::freeze) == 0.0f && getPlain (p, ids::seed) == 0.0f
                        && getPlain (p, ids::bypass) == 0.0f && getPlain (p, ids::autoGain) == 0.0f
                        && p.activeQuality.load() == int (preset.quality) && ! p.qualityPending.load()
                        && restored.matchingFactoryPreset() == i;
        CHECK (ok, "%s: match %d, finite %d, gestures %zu/%zu balanced %d, freeze %.0f bypass %.0f auto gain %.0f, "
                   "quality %d (pending %d), restored match %d",
               preset.id, p.matchingFactoryPreset(), int (finite), gestures.begins.size(), gestures.ends.size(),
               int (balanced), getPlain (p, ids::freeze), getPlain (p, ids::bypass), getPlain (p, ids::autoGain),
               p.activeQuality.load(), int (p.qualityPending.load()), restored.matchingFactoryPreset());
        passed += ok ? 1 : 0;
    }
    std::printf ("  %d of %d recalled from the next preset, frozen with AUTO GAIN and Bypass on: values exact, "
                 "Freeze, Seed, AUTO GAIN and Bypass off, the quality applied, 18 balanced gestures, finite audio, "
                 "restored from the saved state\n", passed, count);

    // An edited value is no preset; restoring it brings the edit back.
    FractureProcessor p;
    p.applyFactoryPreset (8);
    setParam (p, ids::mix, 0.5f);
    CHECK (p.matchingFactoryPreset() == -1, "an edited Suspension still matches %d", p.matchingFactoryPreset());
}

// The editor's selector, clicked: ">" and "<" step and wrap; the list recalls.
static void testPresetSelector()
{
    std::printf ("preset selector (native engineering editor)\n");
    const int count = int (fracture::kFactoryPresets.size());
    FractureProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> editor (new FractureEditor (p));
    juce::TextButton* prev = nullptr;
    juce::TextButton* next = nullptr;
    juce::ComboBox* list = nullptr;
    for (auto* c : editor->getChildren())
    {
        if (auto* b = dynamic_cast<juce::TextButton*> (c))
        {
            if (b->getButtonText() == "<") prev = b;
            if (b->getButtonText() == ">") next = b;
        }
        if (auto* box = dynamic_cast<juce::ComboBox*> (c); box != nullptr && box->getNumItems() == count)
            list = box;
    }
    CHECK (prev != nullptr && next != nullptr && list != nullptr, "the selector's controls were not found");
    if (prev == nullptr || next == nullptr || list == nullptr)
        return;
    int steps[6];
    next->onClick();
    steps[0] = p.matchingFactoryPreset();  // 1
    prev->onClick();
    prev->onClick();
    steps[1] = p.matchingFactoryPreset();  // wraps back to the last
    list->setSelectedId (9, juce::sendNotificationSync);
    steps[2] = p.matchingFactoryPreset();  // Suspension
    next->onClick();
    steps[3] = p.matchingFactoryPreset();
    next->onClick();
    steps[4] = p.matchingFactoryPreset();  // wraps to the first
    setParam (p, ids::mix, 0.5f);
    next->onClick();
    steps[5] = p.matchingFactoryPreset();  // edited: steps on from the last recall
    const int want[6] = { 1, count - 1, 8, 9, 0, 1 };
    bool ok = true;
    for (int i = 0; i < 6; ++i)
        ok = ok && steps[i] == want[i];
    CHECK (ok, "selector steps %d %d %d %d %d %d", steps[0], steps[1], steps[2], steps[3], steps[4], steps[5]);
    std::printf ("  >, <, <, list 9, >, >, edit, > recall presets %d %d %d %d %d %d\n",
                 steps[0], steps[1], steps[2], steps[3], steps[4], steps[5]);
}

static juce::File scratchFolder (const char* name);

// The editor page's control map (docs/design, bundled into the page) against the
// processor: the same parameters, the same defaults, switch states on legal steps.
static void testEditorMapping()
{
    std::printf ("editor control map against the parameters\n");
    const juce::File design (FRACTURE_DESIGN_DIR);
    const auto mapping = juce::JSON::parse (design.getChildFile ("p2-mapping-v03.json"));
    const auto layout = juce::JSON::parse (design.getChildFile ("p3-layout.json"));
    FractureProcessor p;
    std::set<juce::String> mapped;
    int checked = 0;
    for (const auto& c : *mapping["controls"].getArray())
    {
        const auto hit = c["hit"].toString();
        CHECK (layout["hits"].hasProperty (hit), "control %s: no hit box %s", c["label"].toString().toRawUTF8(), hit.toRawUTF8());
        const auto id = c["parameter_id"].toString();
        if (id.isEmpty())
            continue;  // preset prev/next: actions, not parameters
        auto* param = p.apvts.getParameter (id);
        CHECK (param != nullptr, "mapped parameter '%s' does not exist", id.toRawUTF8());
        if (param == nullptr)
            continue;
        mapped.insert (id);
        const auto kind = c["kind"].toString();
        if (kind == "knob" || kind == "trim")
            CHECK (std::abs (float (c["default"]) - param->getDefaultValue()) < 1.0e-3f, "%s: page default %g, parameter default %g",
                   id.toRawUTF8(), double (c["default"]), double (param->getDefaultValue()));
        if (kind == "toggle")
            for (const auto& v : *c["state_values"].getArray())
            {
                const float plain = float (double (v)), back = param->convertFrom0to1 (param->convertTo0to1 (plain));
                CHECK (juce::exactlyEqual (plain, back), "%s: state value %g is not a step", id.toRawUTF8(), double (plain));
            }
        ++checked;
    }
    std::vector<juce::String> unmapped;
    for (auto* param : p.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param); r != nullptr && mapped.count (r->paramID) == 0)
            unmapped.push_back (r->paramID);
    // The output trim lives in the page's header, not on the pedal.
    CHECK (unmapped.size() == 1 && unmapped[0] == ids::outputTrim, "%d parameters have no control on the page", int (unmapped.size()));
    std::printf ("  %d mapped controls checked\n", checked);
}


#if FRACTURE_WEB_EDITOR
// Native function arguments as the page sends them. Not juce::Array's braced list: its
// template constructor reads { "text", 3 } as 3 characters of "text".
template <typename... Values>
static juce::Array<juce::var> args (Values... values)
{
    juce::Array<juce::var> a;
    (a.add (juce::var (values)), ...);
    return a;
}

// The web editor at the page boundary, without a page: the relay events and native
// functions the page uses, as it would send them.
static void testWebEditor()
{
    std::printf ("web editor bridge (relays, page edits, native functions)\n");
    namespace up = fracture::userpresets;
    FractureProcessor p;
    p.setUserPresetLibrary (up::Library (scratchFolder ("web-presets"), false));
    auto editor = std::make_unique<FractureWebEditor> (p);
    const auto& options = editor->browserOptions();
    auto call = [&] (const char* name, juce::Array<juce::var> args)
    {
        juce::var result;
        options.getNativeFunctions().at (name) (args, [&] (juce::var r) { result = r; });
        return result;
    };
    auto send = [&] (const juce::String& id, const char* type, juce::var value = {})
    {
        juce::DynamicObject::Ptr e { new juce::DynamicObject };
        e->setProperty ("eventType", type);
        if (! value.isVoid())
            e->setProperty ("value", value);
        for (auto& [eventId, listener] : options.getEventListeners())
            if (eventId.toString() == "__juce__slider" + id)
                listener (e.get());
    };
    struct Gestures final : juce::AudioProcessorParameter::Listener
    {
        int begins = 0, ends = 0;
        void parameterValueChanged (int, float) override {}
        void parameterGestureChanged (int, bool starting) override { ++(starting ? begins : ends); }
    } gestures;
    const auto approx = [] (float a, float b) { return std::abs (a - b) < 1e-4f; };

    // Every parameter has a relay holding its value; a host change reaches it on the next tick.
    int relayed = 0;
    for (auto* param : p.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
            relayed += approx (editor->relayValue (r->paramID), r->convertFrom0to1 (r->getValue())) ? 1 : 0;
    CHECK (relayed == int (p.getParameters().size()), "%d of %d relays hold their parameter", relayed, int (p.getParameters().size()));
    setParam (p, ids::time, 0.75f);
    editor->poll();
    CHECK (approx (editor->relayValue (ids::time), 0.75f), "host change not relayed: %g", editor->relayValue (ids::time));
    CHECK (editor->lastTexts()[ids::time].toString() == p.apvts.getParameter (ids::time)->getCurrentValueAsText(),
           "text for time: '%s'", editor->lastTexts()[ids::time].toString().toRawUTF8());

    // A page edit is one gesture; a drag is one gesture however many values it sends.
    auto* mix = p.apvts.getParameter (ids::mix);
    mix->addListener (&gestures);
    send (ids::mix, "valueChanged", 0.25);
    CHECK (approx (getPlain (p, ids::mix), 0.25f) && gestures.begins == 1 && gestures.ends == 1,
           "page edit: mix %g, gestures %d/%d", getPlain (p, ids::mix), gestures.begins, gestures.ends);
    send (ids::mix, "sliderDragStarted");
    for (double v : { 0.3, 0.4, 0.5 })
        send (ids::mix, "valueChanged", v);
    send (ids::mix, "sliderDragEnded");
    CHECK (approx (getPlain (p, ids::mix), 0.5f) && gestures.begins == 2 && gestures.ends == 2,
           "drag: mix %g, gestures %d/%d", getPlain (p, ids::mix), gestures.begins, gestures.ends);
    // A drag still open when the editor closes is ended by the editor.
    send (ids::mix, "sliderDragStarted");
    send (ids::mix, "valueChanged", 0.6);

    // A switch sent between its steps takes a step, and the page is shown the step.
    send (ids::freeze, "valueChanged", 0.7);
    CHECK (getPlain (p, ids::freeze) == 1.0f && approx (editor->relayValue (ids::freeze), 1.0f),
           "freeze 0.7 -> parameter %g, relay %g", getPlain (p, ids::freeze), editor->relayValue (ids::freeze));
    send (ids::freeze, "valueChanged", 0.0);

    // Presets: what the page may ask; anything else is refused and changes nothing.
    auto r = call ("fracturePreset", args ("factory", 3));
    CHECK (bool (r["ok"]) && p.matchingFactoryPreset() == 3 && int (r["state"]["preset"]["index"]) == 3,
           "factory 3: ok %d, match %d", int (bool (r["ok"])), p.matchingFactoryPreset());
    const juce::Array<juce::var> refused[] = { args(), args ("factory"), args ("factory", "3"), args ("factory", 10),
                                               args ("factory", -1), args ("step"), args ("save", 5), args ("rename", "x"),
                                               args ("nope"), args (42) };
    int kept = 0;
    for (const auto& malformed : refused)
        kept += (! bool (call ("fracturePreset", malformed)["ok"]) && p.matchingFactoryPreset() == 3) ? 1 : 0;
    CHECK (kept == int (std::size (refused)), "%d of %d malformed preset calls refused", kept, int (std::size (refused)));
    call ("fracturePreset", args ("step", 1));
    CHECK (p.matchingFactoryPreset() == 4, "step +1 from 3 -> %d", p.matchingFactoryPreset());
    r = call ("fracturePreset", args ("save", "Web One", false));
    CHECK (bool (r["ok"]) && r["state"]["user"].size() == 1 && r["state"]["preset"]["kind"].toString() == "user",
           "save: %s", r["error"].toString().toRawUTF8());
    r = call ("fracturePreset", args ("rename", "Web One", "Web Two"));
    CHECK (bool (r["ok"]) && r["state"]["user"][0].toString() == "Web Two", "rename: %s", r["error"].toString().toRawUTF8());
    r = call ("fracturePreset", args ("delete", "Web Two"));
    CHECK (bool (r["ok"]) && r["state"]["user"].size() == 0, "delete: %s", r["error"].toString().toRawUTF8());

    // Calibration and size: session state, checked and clamped by the processor.
    call ("fractureCalibration", args (18.5));
    call ("fractureCalibration", args ("30"));
    CHECK (juce::exactlyEqual (p.getInputCalibrationDbu(), 18.5f) && juce::exactlyEqual (float (editor->lastStatus()["calibration"]), 18.5f),
           "calibration %g", p.getInputCalibrationDbu());
    call ("fractureSize", args (2));
    for (const auto& bad : { juce::var (9), juce::var (-1), juce::var ("1") })
        call ("fractureSize", args (bad));
    // The choice is stored; the window is the largest size up to it that fits this machine's screen.
    const auto* screen = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    const int expected = FractureProcessor::kEditorSizes[FractureWebEditor::effectiveSizeIndex (2, screen->userBounds.toNearestInt())];
    CHECK (p.getEditorSize() == 2 && editor->getWidth() == expected && editor->getHeight() == expected,
           "size %d, editor %dx%d, expected %d", p.getEditorSize(), editor->getWidth(), editor->getHeight(), expected);
    CHECK (FractureWebEditor::effectiveSizeIndex (3, { 4096, 2160 }) == 3 && FractureWebEditor::effectiveSizeIndex (3, { 1440, 900 }) == 2
               && FractureWebEditor::effectiveSizeIndex (1, { 1024, 600 }) == 0,
           "small-screen fallback");

    // SEED / TAP: a press in continuous mode re-seeds in gated mode, as the hardware.
    setParam (p, ids::seedMode, 0.0f);
    call ("fractureSeed", args (true));
    const bool pressed = getPlain (p, ids::seed) == 1.0f && getPlain (p, ids::seedMode) == 1.0f;
    call ("fractureSeed", args (false));
    CHECK (pressed && getPlain (p, ids::seed) == 0.0f && getPlain (p, ids::seedMode) == 1.0f,
           "seed press/release: seed %g, mode %g", getPlain (p, ids::seed), getPlain (p, ids::seedMode));
    call ("fractureSeed", args (true));  // still held when the editor closes

    const int beginsBefore = gestures.begins, endsBefore = gestures.ends;
    editor.reset();
    mix->removeListener (&gestures);
    CHECK (gestures.ends == endsBefore + 1 && gestures.begins == beginsBefore, "open drag not ended at close: %d/%d",
           gestures.begins, gestures.ends);
    CHECK (getPlain (p, ids::seed) == 0.0f, "SEED left held after the editor closed");
}
#endif

#if FRACTURE_WEB_EDITOR
// The real page in the platform's real WebView (WKWebView, WebView2, WebKitGTK), in a window: it calls fractureSync
// only once it has loaded under its CSP, imported JUCE's interop library and found every relay. Then what it shows:
// a build with the production asset (FRACTURE_EXPECT_PEDAL) must reveal the 3D pedal's first frame, never the flat
// fallback, so a release build cannot pass with a page that gave up on the pedal; the public build shows the flat page.
static void testWebPageStarts()
{
   #if FRACTURE_EXPECT_PEDAL
    const bool expectPedal = true;
   #else
    const bool expectPedal = false;
   #endif
    std::printf ("web editor page in a window (the platform's WebView; %s build)\n", expectPedal ? "production" : "public");
    CHECK (FractureWebEditor::webViewAvailable(), "no WebView on this machine (Windows: the WebView2 runtime)");
    if (! FractureWebEditor::webViewAvailable())
        return;
    FractureProcessor p;
    auto editor = std::make_unique<FractureWebEditor> (p);
    editor->setOpaque (true);
    editor->addToDesktop (juce::ComponentPeer::windowHasTitleBar);
    editor->setVisible (true);
    const auto now = [] { return juce::Time::getMillisecondCounterHiRes(); };
    const double start = now();
    // The page calls fractureSync after createPedal (web/src/main.js): in a production build "started" includes
    // loading the whole 3D pedal, about 3 s with a GPU and much longer on CI's GPU-less virtual machines (software
    // WebGL). The flat page keeps 30 s. A longer wait relaxes nothing that is checked: the pedal must be revealed.
    const double startBudgetMs = expectPedal ? 600000.0 : 30000.0;
    while (editor->pageSyncCount() == 0 && now() - start < startBudgetMs)
        pumpMessages (0.05);
    CHECK (editor->pageSyncCount() > 0, "the page did not start within %.0f s (no fractureSync)", startBudgetMs / 1000.0);
    std::printf ("  page started: %s, after %.0f ms\n", editor->pageSyncCount() > 0 ? "yes" : "NO", now() - start);
    if (editor->pageSyncCount() == 0)
        return;

    juce::WebBrowserComponent* browser = nullptr;
    for (auto* child : editor->getChildren())
        if ((browser = dynamic_cast<juce::WebBrowserComponent*> (child)) != nullptr)
            break;
    CHECK (browser != nullptr, "the editor has no WebBrowserComponent");
    if (browser == nullptr)
        return;

    // The page's own state: main.js sets body.flat for the flat page or after a failed pedal, and
    // fracturePedal.rig.stats.revealedAt when the pedal's first frame is on screen.
    const juce::String probe = "JSON.stringify({ flat: document.body.classList.contains('flat'),"
        " revealed: !!(globalThis.fracturePedal && globalThis.fracturePedal.rig.stats.revealedAt),"
        " webgl2: !!document.createElement('canvas').getContext('webgl2'),"
        " error: document.getElementById('error').hidden ? '' : document.getElementById('error').textContent })";
    auto state = std::make_shared<juce::var>();
    auto pending = std::make_shared<bool> (false);
    const auto settled = [&] {
        return state->isObject() && (expectPedal ? (bool) (*state)["revealed"] || (bool) (*state)["flat"] : true);
    };
    const double probeStart = now();
    while (! settled() && now() - probeStart < 90000.0)
    {
        if (! *pending)
        {
            *pending = true;
            browser->evaluateJavascript (probe, [state, pending] (juce::WebBrowserComponent::EvaluationResult r) {
                if (auto* v = r.getResult(); v != nullptr && v->isString())
                    *state = juce::JSON::parse (v->toString());
                *pending = false;
            });
        }
        pumpMessages (0.1);
    }
    const bool flat = (*state)["flat"], revealed = (*state)["revealed"], webgl2 = (*state)["webgl2"];
    std::printf ("  WebGL2: %s; page: %s after %.0f ms%s%s\n", state->isObject() ? (webgl2 ? "yes" : "no") : "unknown",
                 ! state->isObject() ? "NO ANSWER" : revealed ? "3D pedal revealed" : flat ? "flat" : "neither",
                 now() - probeStart, (*state)["error"].toString().isNotEmpty() ? "; error: " : "",
                 (*state)["error"].toString().toRawUTF8());
    if (expectPedal)
        CHECK (revealed && ! flat, "production build: the 3D pedal was not revealed (%s)", (*state)["error"].toString().toRawUTF8());
    else
        CHECK (flat && ! revealed, "public build: the page is not the flat editor");
    editor = nullptr;
    pumpMessages (0.2);  // let a late evaluation callback land while its state is still alive
}
#endif

static void testEditorSnapshot (const char* path)
{
    std::printf ("native editor snapshot -> %s\n", path);
    FractureProcessor p;
    p.prepareToPlay (48000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> editor (new FractureEditor (p));
    CHECK (editor->getWidth() > 0, "editor has no size");
    auto image = editor->createComponentSnapshot (editor->getLocalBounds());
    juce::File file (juce::File::getCurrentWorkingDirectory().getChildFile (path));
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat png;
    CHECK (out.openedOk() && png.writeImageToStream (image, out), "could not write %s", path);
}

// --- P3: calibration, output trim, session state, host programs, user presets --

static void testCalibrationAndTrimState()
{
    std::printf ("P3 calibration and output trim\n");
    FractureProcessor a;
    auto s = a.readSettings();
    CHECK (s.input_gain == 1.0f && s.output_gain == 1.0f, "default gains %g %g, want exactly 1", s.input_gain, s.output_gain);
    CHECK (a.getInputCalibrationDbu() == 12.0f && getPlain (a, ids::outputTrim) == 0.0f, "defaults");
    CHECK (a.apvts.getParameter ("inputCalibration") == nullptr, "calibration must not be a parameter");

    struct Changes final : juce::AudioProcessorListener
    {
        int nonParameter = 0;
        void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
        void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails& d) override
        {
            nonParameter += d.nonParameterStateChanged ? 1 : 0;
        }
    } changes;
    a.addListener (&changes);
    a.setInputCalibrationDbu (18.3f);   // snapped to 0.5 dB
    a.setInputCalibrationDbu (18.5f);   // unchanged: no second notification
    a.setInputCalibrationDbu (std::nanf (""));
    a.removeListener (&changes);
    CHECK (juce::exactlyEqual (a.getInputCalibrationDbu(), 18.5f), "snapped to %g, want 18.5", a.getInputCalibrationDbu());
    CHECK (changes.nonParameter == 1, "host told %d times, want once", changes.nonParameter);
    a.setInputCalibrationDbu (40.0f);
    CHECK (juce::exactlyEqual (a.getInputCalibrationDbu(), 24.0f), "clamped to %g", a.getInputCalibrationDbu());
    a.setInputCalibrationDbu (-30.0f);
    CHECK (juce::exactlyEqual (a.getInputCalibrationDbu(), -10.0f), "clamped to %g", a.getInputCalibrationDbu());

    a.setInputCalibrationDbu (24.0f);
    setParam (a, ids::outputTrim, 6.0f);
    s = a.readSettings();
    const float g = std::pow (10.0f, 12.0f / 20.0f);
    CHECK (std::abs (s.input_gain - g) < 1e-6f && std::abs (s.output_gain - std::pow (10.0f, 6.0f / 20.0f) / g) < 1e-6f,
           "gains at +24 dBu, +6 dB: %g %g", s.input_gain, s.output_gain);

    // Saved with the host state, restored silently; absent in older states.
    a.setEditorSize (3);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    FractureProcessor b;
    b.setStateInformation (state.getData(), int (state.getSize()));
    CHECK (b.getInputCalibrationDbu() == 24.0f && b.getEditorSize() == 3 && std::abs (getPlain (b, ids::outputTrim) - 6.0f) < 1e-4f,
           "restored %g dBu, size %d, trim %g", b.getInputCalibrationDbu(), b.getEditorSize(), getPlain (b, ids::outputTrim));
    juce::MemoryBlock p0;
    juce::File (FRACTURE_FIXTURES_DIR "/p0-state.bin").loadFileAsData (p0);
    b.setStateInformation (p0.getData(), int (p0.getSize()));
    s = b.readSettings();
    CHECK (b.getInputCalibrationDbu() == 12.0f && b.getEditorSize() == FractureProcessor::kDefaultEditorSize
               && s.input_gain == 1.0f && s.output_gain == 1.0f,
           "P0 state: %g dBu, size %d, gains %g %g", b.getInputCalibrationDbu(), b.getEditorSize(), s.input_gain, s.output_gain);

    // Factory presets never touch calibration, trim or the editor size.
    a.applyFactoryPreset (4);
    CHECK (juce::exactlyEqual (a.getInputCalibrationDbu(), 24.0f) && a.getEditorSize() == 3 && std::abs (getPlain (a, ids::outputTrim) - 6.0f) < 1e-4f,
           "a factory preset changed session state or trim");
}

static void testHostPrograms()
{
    std::printf ("P3 host programs (the ten factory presets)\n");
    FractureProcessor p;
    CHECK (p.getNumPrograms() == 10, "%d programs", p.getNumPrograms());
    for (int i = 0; i < p.getNumPrograms(); ++i)
        CHECK (p.getProgramName (i) == fracture::kFactoryPresets[size_t (i)].name, "program %d name", i);
    CHECK (p.getProgramName (10).isEmpty() && p.getProgramName (-1).isEmpty(), "invalid program names");
    CHECK (p.getCurrentProgram() == 0, "a fresh instance reports %d, want 0 (Fracture, the defaults)", p.getCurrentProgram());
    p.setCurrentProgram (6);
    CHECK (p.matchingFactoryPreset() == 6 && p.getCurrentProgram() == 6, "program 6 not applied");
    const float mix = getPlain (p, ids::mix);
    p.setCurrentProgram (42);
    p.setCurrentProgram (-1);
    CHECK (juce::exactlyEqual (getPlain (p, ids::mix), mix), "an invalid program changed a parameter");

    // Restore of an edited project. A VST3 host may replay the Program parameter
    // it stored (6 here); JUCE 9.0.3's ProgramChangeParameter::setNormalized
    // applies it only when it differs from getCurrentProgram(). The last program
    // is saved with the state, so the replay is a no-op and the edit remains.
    setParam (p, ids::mix, 0.123f);
    const int stored = p.getCurrentProgram();
    juce::MemoryBlock state;
    p.getStateInformation (state);
    FractureProcessor r;
    r.setStateInformation (state.getData(), int (state.getSize()));
    CHECK (stored == 6 && r.getCurrentProgram() == stored, "stored program %d, restored reports %d", stored, r.getCurrentProgram());
    if (stored != r.getCurrentProgram())  // the wrapper's comparison
        r.setCurrentProgram (stored);
    CHECK (std::abs (getPlain (r, ids::mix) - 0.123f) < 1e-4f, "the replayed program replaced the restored edit");
    // Negative control: without the saved program the same replay loses the edit.
    {
        auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), int (state.getSize()));
        xml->removeAttribute ("lastProgram");
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (*xml, old);
        FractureProcessor q;
        q.setStateInformation (old.getData(), int (old.getSize()));
        if (stored != q.getCurrentProgram())
            q.setCurrentProgram (stored);
        CHECK (std::abs (getPlain (q, ids::mix) - 0.123f) > 1e-3f, "negative control: the replay did not apply");
    }
    // An unedited project reports its preset; replaying it changes nothing.
    p.setCurrentProgram (3);
    p.getStateInformation (state);
    FractureProcessor u;
    u.setStateInformation (state.getData(), int (state.getSize()));
    CHECK (u.getCurrentProgram() == 3, "unedited restore reports %d", u.getCurrentProgram());
    std::printf ("  10 programs; an edited restore survives a replay of the stored program (negative control:\n"
                 "  it does not without the saved last program); a host sending a different program applies it\n");
}

static juce::File scratchFolder (const char* name)
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                   .getChildFile (juce::String ("fracture-tests-") + name + "-" + juce::String (juce::Time::currentTimeMillis()));
    dir.createDirectory();
    return dir;
}

static void testUserPresets()
{
    std::printf ("P3 user presets\n");
    namespace up = fracture::userpresets;
    const auto dir = scratchFolder ("presets");
    const up::Library lib (dir, false);
    FractureProcessor p;
    p.setUserPresetLibrary (lib);

    // Names: refused names create nothing.
    for (auto* bad : { "", " lead", "lead ", "a/b", "a:b", ".hidden", "end.", "CON", "com1.txt", "x\ty" })
        CHECK (p.saveUserPreset (bad, false).error.isNotEmpty(), "name '%s' accepted", bad);
    CHECK (up::nameError (juce::String::repeatedString ("a", 65)).isNotEmpty(), "65 characters accepted");
    CHECK (dir.getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 0, "refused names left files");

    // Save, edit, reload: the sound comes back; session state does not move.
    p.applyFactoryPreset (2);
    setParam (p, ids::mix, 0.37f);
    setParam (p, ids::outputTrim, -3.5f);
    setParam (p, ids::autoGain, 1.0f);
    p.setInputCalibrationDbu (4.0f);
    p.setEditorSize (0);
    auto o = p.saveUserPreset ("Lush Pad", false);
    CHECK (o.ok() && o.name == "Lush Pad", "save: %s", o.error.toRawUTF8());
    CHECK (p.getPresetState().kind == FractureProcessor::PresetKind::user && ! p.getPresetState().modified, "selection after save");
    setParam (p, ids::mix, 0.9f);
    setParam (p, ids::outputTrim, 2.0f);
    CHECK (p.getPresetState().modified, "an edit is not marked modified");
    p.setInputCalibrationDbu (20.0f);
    p.setEditorSize (2);
    setParam (p, ids::bypass, 1.0f);
    o = p.loadUserPreset ("lush pad");
    CHECK (o.ok() && o.name == "Lush Pad", "load (case-insensitive): %s", o.error.toRawUTF8());
    CHECK (std::abs (getPlain (p, ids::mix) - 0.37f) < 1e-4f && std::abs (getPlain (p, ids::outputTrim) + 3.5f) < 1e-3f
               && getPlain (p, ids::autoGain) == 1.0f && getPlain (p, ids::bypass) == 0.0f,
           "loaded mix %g trim %g", getPlain (p, ids::mix), getPlain (p, ids::outputTrim));
    CHECK (p.getInputCalibrationDbu() == 20.0f && p.getEditorSize() == 2, "a user preset changed session state");
    CHECK (! p.getPresetState().modified, "modified right after a load");
    {
        FractureProcessor fresh;  // a new instance is Fracture, so an edit is "Fracture (modified)"
        setParam (fresh, ids::mix, 0.9f);
        const auto st = fresh.getPresetState();
        CHECK (st.kind == FractureProcessor::PresetKind::factory && st.factoryIndex == 0 && st.modified,
               "a new instance's edit: kind %d index %d", int (st.kind), st.factoryIndex);
    }
    // An open menu can offer a preset another instance has since deleted: refused, nothing changes.
    o = p.loadUserPreset ("Gone Meanwhile");
    CHECK (! o.ok() && std::abs (getPlain (p, ids::mix) - 0.37f) < 1e-4f && p.getPresetState().userName == "Lush Pad",
           "a missing preset was not refused cleanly");

    // Duplicates compare without case; an overwrite keeps the stored name.
    CHECK (! p.saveUserPreset ("LUSH PAD", false).ok(), "case-only duplicate accepted");
    o = p.saveUserPreset ("LUSH PAD", true);
    CHECK (o.ok() && o.name == "Lush Pad" && p.getUserPresetNames() == juce::StringArray { "Lush Pad" }, "overwrite renamed the file");

    // Damaged files are refused with every parameter unchanged.
    const auto good = dir.getChildFile ("Lush Pad.fracturepreset").loadFileAsString();
    const std::pair<const char*, juce::String> damaged[] = {
        { "not xml", "hello" },
        { "wrong root", good.replace ("FracturePreset", "OtherPreset") },
        { "no version", good.replace ("formatVersion=\"1\"", "") },
        { "newer", good.replace ("formatVersion=\"1\"", "formatVersion=\"2\"") },
        { "missing", good.replace ("id=\"reverb\"", "id=\"unknown\"") },
        { "duplicate", good.replace ("id=\"reverb\"", "id=\"mix\"") },
        { "nan", good.replace ("id=\"mix\" value=\"", "id=\"mix\" value=\"nan") },
        { "hex", good.replace ("id=\"mix\" value=\"", "id=\"mix\" value=\"0x") },
        { "range", good.replace ("id=\"mix\" value=\"", "id=\"mix\" value=\"7") },
        { "fraction", good.replace ("id=\"quality\" value=\"", "id=\"quality\" value=\"0.5") },
        { "dtd", "<!DOCTYPE x [<!ENTITY e \"1\">]>" + good },
        { "large", good + juce::String::repeatedString (" ", 70000) } };
    setParam (p, ids::mix, 0.55f);
    int refused = 0;
    for (const auto& [what, text] : damaged)
    {
        dir.getChildFile ("Bad.fracturepreset").replaceWithText (text);
        const bool newer = juce::String (what) == "newer";
        o = p.loadUserPreset ("Bad");
        refused += ! o.ok() && std::abs (getPlain (p, ids::mix) - 0.55f) < 1e-4f;
        CHECK (! o.ok(), "damaged file '%s' loaded", what);
        if (newer)
            CHECK (o.error.contains ("newer"), "newer version message: %s", o.error.toRawUTF8());
    }
    std::printf ("  %d of %d damaged files refused, parameters unchanged\n", refused, int (std::size (damaged)));
    dir.getChildFile ("Bad.fracturepreset").replaceWithText (good.replace ("value=\"0.37", "value=\"0,37"));
    o = p.loadUserPreset ("Bad");
    CHECK (o.ok() && std::abs (getPlain (p, ids::mix) - 0.37f) < 1e-4f, "decimal comma not read: %s", o.error.toRawUTF8());
    dir.getChildFile ("Bad.fracturepreset").deleteFile();

    // A failed write leaves the previous file and no temporary file.
    for (auto fault : { up::WriteFault::create, up::WriteFault::shortWrite, up::WriteFault::rename })
    {
        setParam (p, ids::mix, 0.11f);
        up::injectWriteFault (fault);
        o = p.saveUserPreset ("Lush Pad", true);
        up::injectWriteFault (up::WriteFault::none);
        CHECK (! o.ok(), "a failed write reported success");
        CHECK (dir.getChildFile ("Lush Pad.fracturepreset").loadFileAsString() == good, "a failed write changed the file");
        CHECK (dir.findChildFiles (juce::File::findFiles, false, "*.tmp").isEmpty(), "a temporary file was left");
    }

    // Rename: the selection follows; a clash is refused; case-only works in place.
    p.loadUserPreset ("Lush Pad");
    CHECK (p.saveUserPreset ("Other", false).ok(), "second save");
    CHECK (! p.renameUserPreset ("Lush Pad", "other").ok(), "rename onto another preset accepted");
    p.loadUserPreset ("Lush Pad");
    CHECK (p.renameUserPreset ("Lush Pad", "Warm Pad").ok() && p.getPresetState().userName == "Warm Pad", "rename / selection");
    CHECK (p.renameUserPreset ("Warm Pad", "WARM PAD").ok() && p.getUserPresetNames().contains ("WARM PAD"), "case-only rename");

    // Stepping runs through the factory presets, then the user presets.
    p.applyFactoryPreset (9);
    p.stepPreset (1);
    CHECK (p.getPresetState().kind == FractureProcessor::PresetKind::user && p.getPresetState().userName == "Other",
           "step after the last factory preset: %s", p.getPresetState().userName.toRawUTF8());
    p.stepPreset (1);
    p.stepPreset (1);
    CHECK (p.getPresetState().kind == FractureProcessor::PresetKind::factory && p.getPresetState().factoryIndex == 0, "step wraps");

    // Delete: gone from the list; a deleted selection leaves the sound unselected.
    const auto revision = FractureProcessor::userPresetLibraryRevision();
    p.loadUserPreset ("Other");
    CHECK (p.deleteUserPreset ("other").ok() && ! p.getUserPresetNames().contains ("Other"), "delete");
    CHECK (FractureProcessor::userPresetLibraryRevision() != revision, "library revision did not move");
    CHECK (p.getPresetState().kind != FractureProcessor::PresetKind::user, "deleted preset still selected");
    CHECK (! p.deleteUserPreset ("Other").ok(), "deleting a missing preset succeeded");

    // A project restore selects no user preset (the selection is not saved).
    p.loadUserPreset ("WARM PAD");
    juce::MemoryBlock state;
    p.getStateInformation (state);
    p.setStateInformation (state.getData(), int (state.getSize()));
    CHECK (p.getPresetState().kind != FractureProcessor::PresetKind::user, "selection survived a state restore");
    dir.deleteRecursively();
}

#if JUCE_LINUX && FRACTURE_WEB_EDITOR
namespace juce { extern "C" int juce_gtkWebkitMain (int argc, const char* const* argv); }
#endif

int main (int argc, char** argv)
{
   #if JUCE_LINUX && FRACTURE_WEB_EDITOR
    // JUCE's WebKitGTK helper runs a plug-in's browser by dlopen()ing the plug-in's .so; it cannot dlopen this
    // executable, so it would exit and JUCE's first write to it raise SIGPIPE. Run as a JUCE standalone app does:
    // JUCE re-executes this program with the argument below. The plug-in path is qualified by pluginval on the VST3.
    if (argc >= 2 && std::strcmp (argv[1], "--juce-gtkwebkitfork-child") == 0)
        return juce::juce_gtkWebkitMain (argc, argv);
    juce::JUCEApplicationBase::createInstance = [] () -> juce::JUCEApplicationBase* { return nullptr; };
   #endif
    std::setvbuf (stdout, nullptr, _IONBF, 0);  // a crash keeps the log up to it (MSVC rejects _IOLBF with size 0)
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc > 2 && juce::String (argv[1]) == "--write-p0-state")
    {
        const juce::MemoryBlock state = stateWithTestValues();
        return juce::File (argv[2]).replaceWithData (state.getData(), state.getSize()) ? 0 : 1;
    }
#if defined(__APPLE__) && ! defined(FRACTURE_SANITIZED)
    malloc_logger = CountAllocations;
#endif
    testLayoutsAndAudio();
    testStateRoundTrip();
    testP0State();
    testStateExcludesAudio();
    testRestoreSnapsBetweenSteps();
    testAuParameterOrder();
    testFirstCallbackAllocations();
    testConcurrentInstances();
    testCallbackTiming();
    testAudioThreadAllocations (EditorCase::closed);
    testAudioThreadAllocations (EditorCase::open);
    testAudioThreadAllocations (EditorCase::stockWebAttachments);
    testFactoryPresets();
    testPresetSelector();
    testEditorMapping();
#if FRACTURE_WEB_EDITOR
    testWebEditor();
#endif
#if FRACTURE_WEB_EDITOR
    testWebPageStarts();
#endif
    testCalibrationAndTrimState();
    testHostPrograms();
    testUserPresets();
    testEditorSnapshot (argc > 1 ? argv[1] : "fracture_editor.png");
#if defined(__APPLE__) && ! defined(FRACTURE_SANITIZED)
    malloc_logger = nullptr;
#endif
    std::printf (g_failures ? "%d FAILURES\n" : "all plug-in tests passed\n", g_failures);
    return g_failures ? 1 : 0;
}
