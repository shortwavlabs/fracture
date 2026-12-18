// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// FRACTURE editor harness (macOS, test only, never shipped): opens the WebView editor of one or
// more processor instances in real windows, so the page runs in a real WKWebView without a host
// and without installing anything. User presets go to a scratch folder, never the user's own.
//
//   fracture_editor_harness.app/Contents/MacOS/fracture_editor_harness
//       [--instances K] [--size 0..3] [--presets <dir>] [--churn | --doomed <s>] [--quit-after <s>]
//                                                                interactive: close every window to quit (or --quit-after)
//       [--view <name>[,<name>...] [--view-at <s>]] [--drags <js> [--drags-at <s>]]   interactive, test inputs
//       --shots <dir> [--settle <ms>] [--name <preset>] [--names] [--set id=v,...] [--tiles] [--look <json>]   one window per size; PNGs; exit
//               [--cal <dBu>] [--tone <peak>] [--eval-file <js> [--eval-wait <ms>]] [--no-webgl]
//       --cycles <n>                                                open, load and close an editor n times; then exit
//       --early <png> [--at <ms>]                                    the loading state, and that it ends; JSON; exit
//       --loss <dir>                                                 context loss and recovery, four times; JSON lines; exit
//       --bench [--size 0..3] [--ratio 1] [--attribute [--warm]]    frame cost, pacing, idle and automation frames of one editor; JSON lines; exit
//
// --shots writes editor_<px>_<r>x.png at two device pixel ratios: the screen's own (2 on a Retina display), and 1,
// which WebKit renders itself (WKWebView's test-only device scale override: the page sees devicePixelRatio 1 and lays
// out, draws its canvases and sizes its WebGL buffer for it). --name saves and selects a user preset of that name first
// (a long name shows the display's truncation); --names adds names/<px>_<n>_<r>x.png, the display with each factory
// preset; --set sets parameters first, as normalised values (0..1), e.g. autoGain=1,mix=0. The page's devicePixelRatio
// is printed for every pass. --cal sets the input calibration (0 dBFS = N dBu) first. --tone feeds the processor a
// 1 kHz sine of that peak (1 = the host's full scale) through processBlock while the page settles, so the input meter
// shows what the processor itself measured. --eval-file runs a script in the page after the settle of each pass and
// waits --eval-wait ms (default 1000: hover delays, the meter's reading); if the script defines globalThis.fractureMeasure, its result is
// printed as JSON after the snapshot.
//
// --churn: the preset list and status change every 1.5 s (see Churn). --doomed <s>: one scripted change, for a
// deterministic test of a menu that offers a preset deleted while it is open: the last instance saves "Doomed Preset"
// before the editors open, then deletes it exactly once, <s> seconds after they open; nothing else changes. Every
// instance's selection is printed when it changes, with the time.

#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#include <objc/message.h>
#include <mach/mach.h>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

#include "PluginProcessor.h"
#include "UserPresets.h"
#include "WebEditor.h"

namespace
{
WKWebView* findWebView (juce::Component& c)
{
    if (auto* host = dynamic_cast<juce::NSViewComponent*> (&c))
        if (auto* view = (NSView*) host->getView(); [view isKindOfClass:[WKWebView class]])
            return (WKWebView*) view;
    for (auto* child : c.getChildren())
        if (auto* w = findWebView (*child))
            return w;
    return nil;
}

void pump (double seconds) { CFRunLoopRunInMode (kCFRunLoopDefaultMode, seconds, false); }

// pointWidth: the image's width in points (the screen's scale applies); rect: a part of the view, in points.
bool snapshot (WKWebView* web, double pointWidth, const juce::File& out, CGRect rect = CGRectNull)
{
    WKSnapshotConfiguration* config = [[WKSnapshotConfiguration alloc] init];
    config.snapshotWidth = @(pointWidth);
    if (! CGRectIsNull (rect))
        config.rect = rect;
    __block bool done = false, ok = false;
    NSString* path = [NSString stringWithUTF8String:out.getFullPathName().toRawUTF8()];
    [web takeSnapshotWithConfiguration:config completionHandler:^(NSImage* image, NSError*) {
        if (image != nil)
            if (CGImageRef cg = [image CGImageForProposedRect:nullptr context:nil hints:nil])
            {
                NSBitmapImageRep* rep = [[NSBitmapImageRep alloc] initWithCGImage:cg];
                ok = [[rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:path atomically:YES];
                [rep release];
            }
        done = true;
    }];
    [config release];
    for (int i = 0; i < 200 && ! done; ++i)
        pump (0.05);
    return ok;
}

// WebKit's test-only device scale override (WKWebView SPI, macOS): 0 restores the screen's own.
bool overrideScale (WKWebView* web, double scale)
{
    const SEL sel = NSSelectorFromString (@"_setOverrideDeviceScaleFactor:");
    if (! [web respondsToSelector:sel])
        return false;
    reinterpret_cast<void (*) (id, SEL, CGFloat)> (objc_msgSend) (web, sel, (CGFloat) scale);
    return true;
}

// WebKit's test-only switch for window occlusion detection (WKWebView SPI, macOS). With it on (the default), a window
// that is covered, or any window while the screen is locked, makes the page "hidden": WebKit then stops animation
// frames, and the page's on-demand drawing (requestAnimationFrame) never runs. Off, the page stays visible.
bool keepVisible (WKWebView* web)
{
    const SEL sel = NSSelectorFromString (@"_setWindowOcclusionDetectionEnabled:");
    if (web == nil || ! [web respondsToSelector:sel])
        return false;
    reinterpret_cast<void (*) (id, SEL, BOOL)> (objc_msgSend) (web, sel, NO);
    return true;
}

id evaluate (WKWebView* web, NSString* script)
{
    __block id result = nil;
    __block bool done = false;
    [web evaluateJavaScript:script completionHandler:^(id value, NSError*) {
        result = [value retain];  // the handler's pool is drained by pump() before the caller reads it
        done = true;
    }];
    for (int i = 0; i < 100 && ! done; ++i)
        pump (0.05);
    return [result autorelease];
}

// A real AppKit mouse event at (x, y) CSS px of the page (outside it too), sent through the window as a mouse would:
// WebKit sees a trusted event, and a pointer it can capture. Moves (button up) go to the view, as its tracking area does.
void sendMouse (WKWebView* web, NSEventType type, double x, double y, int clicks = 1)
{
    NSWindow* window = [web window];
    const NSPoint p = [web convertPoint:NSMakePoint (x, [web isFlipped] ? y : [web bounds].size.height - y) toView:nil];
    NSEvent* e = [NSEvent mouseEventWithType:type location:p modifierFlags:0 timestamp:[[NSProcessInfo processInfo] systemUptime]
                                windowNumber:[window windowNumber] context:nil eventNumber:0 clickCount:clicks
                                    pressure:(type == NSEventTypeLeftMouseDown || type == NSEventTypeLeftMouseDragged) ? 1.0f : 0.0f];
    if (type == NSEventTypeMouseMoved)
        [web mouseMoved:e];
    else
        [window sendEvent:e];
}

// A real key press (down and up) through the window, to the web view: keyCode and the character it types.
void sendKey (WKWebView* web, int keyCode, int character)
{
    NSWindow* window = [web window];
    NSString* chars = [NSString stringWithFormat:@"%C", (unichar) character];
    for (const auto type : { NSEventTypeKeyDown, NSEventTypeKeyUp })
        if (NSEvent* e = [NSEvent keyEventWithType:type location:NSZeroPoint modifierFlags:0 timestamp:[[NSProcessInfo processInfo] systemUptime]
                                      windowNumber:[window windowNumber] context:nil characters:chars charactersIgnoringModifiers:chars
                                         isARepeat:NO keyCode:(unsigned short) keyCode])
            [window sendEvent:e];
}

// The host's view of parameter gestures (begin/end), printed as they happen.
struct GesturePrinter : juce::AudioProcessorParameter::Listener
{
    juce::AudioProcessor* processor = nullptr;
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int index, bool starting) override
    {
        const auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*> (processor->getParameters()[index]);
        std::printf ("gesture %s %s\n", p != nullptr ? p->paramID.toRawUTF8() : "?", starting ? "begin" : "end");
        std::fflush (stdout);
    }
};

// A test look (rig.js's `look` overrides, JSON) for this page only: stored in the page's session and the page reloaded,
// as it reloads itself after a lost context. False if the reloaded page did not start.
// --no-webgl (--shots): WebGL switched off in this web view (WebKit's _webGLEnabled preference, test only) and the page
// reloaded, so the product's own fallback runs: the 3D pedal cannot start and the page shows the flat editor.
bool withoutWebGL (FractureWebEditor& editor, WKWebView* web)
{
    WKPreferences* prefs = web.configuration.preferences;
    const SEL set = NSSelectorFromString (@"_setWebGLEnabled:");
    if (! [prefs respondsToSelector:set])
        return false;
    reinterpret_cast<void (*) (id, SEL, BOOL)> ([prefs methodForSelector:set]) (prefs, set, NO);
    const int before = editor.pageSyncCount();
    evaluate (web, @"location.reload(); 0");
    const double start = juce::Time::getMillisecondCounterHiRes();
    while (editor.pageSyncCount() == before && juce::Time::getMillisecondCounterHiRes() - start < 20000.0)
        pump (0.02);
    return editor.pageSyncCount() > before;
}

bool applyTestLook (FractureWebEditor& editor, WKWebView* web, const juce::String& json)
{
    if (json.isEmpty())
        return true;
    const int before = editor.pageSyncCount();
    const auto script = "sessionStorage.setItem('fractureTest', " + juce::JSON::toString (juce::var (json), true) + "); location.reload(); 0";
    evaluate (web, [NSString stringWithUTF8String:script.toRawUTF8()]);
    const double start = juce::Time::getMillisecondCounterHiRes();
    while (editor.pageSyncCount() == before && juce::Time::getMillisecondCounterHiRes() - start < 20000.0)
        pump (0.02);
    return editor.pageSyncCount() > before;
}

// The pedal's canvas as the page drew it, PNG: the whole view (n = 1) or tile (i, j) of n x n at n times the scale.
bool canvasTile (WKWebView* web, int n, int i, int j, const juce::File& out)
{
    NSString* js = [NSString stringWithFormat:@"(() => { const p = fracturePedal, r = p.rig.renderer, c = p.camera, s = { left: c.left, right: c.right, top: c.top, bottom: c.bottom }, "
        "w = (s.right - s.left) / %d, h = (s.top - s.bottom) / %d; c.left = s.left + %d * w; c.right = c.left + w; c.top = s.top - %d * h; c.bottom = c.top - h; c.updateProjectionMatrix(); "
        "r.shadowMap.needsUpdate = true; r.render(p.rig.scene, c); const u = r.domElement.toDataURL('image/png'); Object.assign(c, s); c.updateProjectionMatrix(); "
        "r.shadowMap.needsUpdate = true; r.render(p.rig.scene, c); return u; })()", n, n, i, j];
    const id url = evaluate (web, js);
    if (! [url isKindOfClass:[NSString class]] || ! [(NSString*) url hasPrefix:@"data:image/png;base64,"])
        return false;
    NSData* png = [[[NSData alloc] initWithBase64EncodedString:[(NSString*) url substringFromIndex:22] options:0] autorelease];
    return png != nil && [png writeToFile:[NSString stringWithUTF8String:out.getFullPathName().toRawUTF8()] atomically:YES];
}

double pageRatio (WKWebView* web)
{
    const id v = evaluate (web, @"window.devicePixelRatio");
    return [v isKindOfClass:[NSNumber class]] ? [v doubleValue] : 0.0;
}

// "3d" or "flat", then the page's error banner if it shows one.
juce::String pageMode (WKWebView* web)
{
    const id v = evaluate (web, @"(document.body.classList.contains('flat') ? 'flat' : '3d')"
                                 " + (document.getElementById('error').hidden ? '' : ' (error: ' + document.getElementById('error').textContent + ')')");
    return [v isKindOfClass:[NSString class]] ? juce::String ([v UTF8String]) : juce::String ("unknown");
}

// This process's physical footprint (what the OS charges it), MB. WebKit's helpers are separate processes.
double footprintMB()
{
    task_vm_info_data_t info {};
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    if (task_info (mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t> (&info), &count) != KERN_SUCCESS)
        return -1.0;
    return double (info.phys_footprint) / (1024.0 * 1024.0);
}

struct Window final : juce::DocumentWindow
{
    Window (const juce::String& name, juce::AudioProcessorEditor* editor, std::function<void()> onClose)
        : DocumentWindow (name, juce::Colours::black, closeButton), closed (std::move (onClose))
    {
        setUsingNativeTitleBar (true);
        setContentOwned (editor, true);
        setVisible (true);
    }
    void closeButtonPressed() override { setVisible (false); closed(); }
    std::function<void()> closed;
};

// --churn: changes the preset list and status every 1.5 s while you use the editor, as other instances and host
// automation do: the last instance saves and deletes a user preset "Churn"; the first instance's MIX is automated
// (which marks its preset modified). Every instance's preset selection is printed when it changes.
struct Churn final : juce::Timer
{
    Churn (std::vector<std::unique_ptr<FractureProcessor>>& ps, bool changeThings) : processors (ps), mutate (changeThings)
    {
        startTimer (100);
    }
    void timerCallback() override
    {
        if (++ticks % 15 == 0 && mutate)
        {
            auto& last = *processors.back();
            auto* mix = processors.front()->apvts.getParameter ("mix");
            switch (step++ % 4)
            {
                case 0: last.saveUserPreset ("Churn", true); break;
                case 1: mix->setValueNotifyingHost (juce::Random::getSystemRandom().nextFloat()); break;
                case 2: last.deleteUserPreset ("Churn"); break;
                default: mix->setValueNotifyingHost (juce::Random::getSystemRandom().nextFloat()); break;
            }
            std::printf ("churn step %d\n", step);
        }
        for (size_t i = 0; i < processors.size(); ++i)
        {
            const auto s = processors[i]->getPresetState();
            const auto line = juce::String (int (s.kind)) + " " + juce::String (s.factoryIndex) + " " + s.userName + (s.modified ? " (modified)" : "");
            if (seen.size() <= i) seen.resize (i + 1);
            if (line != seen[i])
                std::printf ("t=%.1f s instance %d preset: %s\n", ticks / 10.0, int (i + 1), (seen[i] = line).toRawUTF8());
        }
        std::fflush (stdout);
    }
    std::vector<std::unique_ptr<FractureProcessor>>& processors;
    const bool mutate;
    std::vector<juce::String> seen;
    int ticks = 0, step = 0;
};

juce::String option (const juce::StringArray& args, const char* name, const juce::String& fallback = {})
{
    const int i = args.indexOf (name);
    return i >= 0 && i + 1 < args.size() ? args[i + 1] : fallback;
}
} // namespace

// --tone: a 1 kHz sine of peak `amplitude` into the processor, a 10 ms block per timer tick, whenever the run loop
// turns (snapshots included).
struct Tone final : juce::Timer
{
    Tone (FractureProcessor& proc, float a) : p (proc), amplitude (a) { p.prepareToPlay (48000.0, 480); startTimer (10); }
    ~Tone() override { stopTimer(); p.releaseResources(); }
    void timerCallback() override
    {
        buffer.clear();
        for (int i = 0; i < buffer.getNumSamples(); ++i, ++n)
            buffer.setSample (0, i, amplitude * (float) std::sin (2.0 * juce::MathConstants<double>::pi * (double) (n % 48) / 48.0));
        p.processBlock (buffer, midi);
    }
    FractureProcessor& p;
    const float amplitude;
    juce::AudioBuffer<float> buffer { 2, 480 };
    juce::MidiBuffer midi;
    long long n = 0;
};

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp activateIgnoringOtherApps:YES];
    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add (juce::String::fromUTF8 (argv[i]));  // not String (const char*), which reads bytes as ASCII: "Right ¾"

    auto presets = juce::File (option (args, "--presets"));
    if (presets == juce::File())
        presets = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("fracture-harness-presets");
    presets.createDirectory();
    const fracture::userpresets::Library library (presets, false);
    std::printf ("user presets: %s\n", presets.getFullPathName().toRawUTF8());

    if (const auto cycles = option (args, "--cycles"); cycles.isNotEmpty())
    {
        // Open an editor, wait for its page (and pedal), close it; n times. Prints this process's footprint.
        int failures = 0;
        for (int i = 1; i <= cycles.getIntValue(); ++i)
        @autoreleasepool  // as a host's run loop drains one per event: without it the closed WKWebView is never released
        {
            FractureProcessor p;
            p.setUserPresetLibrary (library);
            auto* editor = new FractureWebEditor (p);
            auto window = std::make_unique<Window> ("FRACTURE cycle", editor, [] {});
            const double start = juce::Time::getMillisecondCounterHiRes();
            while (editor->pageSyncCount() == 0 && juce::Time::getMillisecondCounterHiRes() - start < 15000.0)
                pump (0.02);
            const double ms = juce::Time::getMillisecondCounterHiRes() - start;
            const bool started = editor->pageSyncCount() > 0;
            const auto mode = pageMode (findWebView (*editor));
            pump (0.5);
            window.reset();
            pump (0.5);
            failures += started ? 0 : 1;
            std::printf ("cycle %d: page %s in %.0f ms, %s; after close: footprint %.1f MB\n", i, started ? "started" : "NOT started",
                         ms, mode.toRawUTF8(), footprintMB());
        }
        return failures == 0 ? 0 : 1;
    }

    if (const auto early = option (args, "--early"); early.isNotEmpty())
    {
        // What the editor shows while the pedal loads: a snapshot --at ms after the window opens (default 700), and
        // whether the loading state was there then and is gone once the pedal is up; and that the probe bake released its
        // transmission targets (rig.js: 520 MB otherwise). Exit 0 if all hold.
        FractureProcessor p;
        p.setUserPresetLibrary (library);
        p.setEditorSize (FractureProcessor::kNumEditorSizes - 1);
        auto* editor = new FractureWebEditor (p);
        auto window = std::make_unique<Window> ("FRACTURE early", editor, [] {});
        WKWebView* web = findWebView (*editor);
        keepVisible (web);
        pump (option (args, "--at", "700").getIntValue() / 1000.0);
        const auto state = @"JSON.stringify({ loading: !!document.querySelector('.loading'), header: document.getElementById('header').childElementCount, footer: document.getElementById('footer').childElementCount, pedal: !!globalThis.fracturePedal, probePassesReleased: globalThis.fracturePedal?.rig.stats.probePassesReleased ?? 0 })";
        const id during = evaluate (web, state);
        const bool shot = snapshot (web, editor->getWidth(), juce::File (early));
        const double t = juce::Time::getMillisecondCounterHiRes();
        while (editor->pageSyncCount() == 0 && juce::Time::getMillisecondCounterHiRes() - t < 20000.0)
            pump (0.02);
        pump (1.0);
        const id after = evaluate (web, state);
        const juce::String d = [during isKindOfClass:[NSString class]] ? juce::String::fromUTF8 ([(NSString*) during UTF8String]) : juce::String ("null");
        const juce::String a = [after isKindOfClass:[NSString class]] ? juce::String::fromUTF8 ([(NSString*) after UTF8String]) : juce::String ("null");
        std::printf ("{\"during\": %s, \"after\": %s, \"snapshot\": %s}\n", d.toRawUTF8(), a.toRawUTF8(), shot ? "true" : "false");
        window.reset();
        pump (0.5);
        return shot && d.contains ("\"loading\":true") && d.contains ("\"pedal\":false") && a.contains ("\"loading\":false") && a.contains ("\"pedal\":true") && ! a.contains ("\"probePassesReleased\":0") ? 0 : 1;
    }

    if (const auto lossDir = option (args, "--loss"); lossDir.isNotEmpty())
    {
        // WebGL context loss in the largest editor, with controls off their defaults (the page frees what three.js would
        // re-upload from, so it recovers by reloading itself): a loss that is restored, one that is not (the page waits
        // 10 s), a third, then a fourth inside the minute, which the page must refuse with its message. After each
        // recovery the canvas must be the one before the loss, byte for byte. JSON lines; exit 0 if all of it holds.
        const juce::File dir (lossDir);
        dir.createDirectory();
        FractureProcessor p;
        p.setUserPresetLibrary (library);
        p.setEditorSize (FractureProcessor::kNumEditorSizes - 1);
        for (const auto& [id, v] : { std::pair { "pitch", 0.9f }, std::pair { "freeze", 1.0f }, std::pair { "quality", 0.667f }, std::pair { "mix", 0.1f } })
            p.apvts.getParameter (id)->setValueNotifyingHost (v);
        auto* editor = new FractureWebEditor (p);
        auto window = std::make_unique<Window> ("FRACTURE loss", editor, [] {});
        WKWebView* web = findWebView (*editor);
        keepVisible (web);
        const auto waitSync = [&] (int before, double seconds)
        {
            const double t = juce::Time::getMillisecondCounterHiRes();
            while (editor->pageSyncCount() == before && juce::Time::getMillisecondCounterHiRes() - t < seconds * 1000.0)
                pump (0.02);
            return juce::Time::getMillisecondCounterHiRes() - t;
        };
        waitSync (0, 15.0);
        pump (4.0);
        const auto before = dir.getChildFile ("before.png");
        bool ok = editor->pageSyncCount() > 0 && canvasTile (web, 1, 0, 0, before);
        int n = 0;
        for (const bool restore : { true, false, true })
        {
            const int count = editor->pageSyncCount();
            evaluate (web, restore ? @"(() => { const x = fracturePedal.rig.renderer.getContext().getExtension('WEBGL_lose_context'); x.loseContext(); setTimeout(() => x.restoreContext(), 200); return 1; })()"
                                   : @"(() => { fracturePedal.rig.renderer.getContext().getExtension('WEBGL_lose_context').loseContext(); return 1; })()");
            const double ms = waitSync (count, 25.0);
            const bool restarted = editor->pageSyncCount() > count;
            pump (4.0);
            const auto after = dir.getChildFile ("after_" + juce::String (++n) + ".png");
            const bool same = restarted && canvasTile (web, 1, 0, 0, after) && after.hasIdenticalContentTo (before);
            std::printf ("{\"loss\": %d, \"restored\": %s, \"pageRestarted\": %s, \"ms\": %.0f, \"canvasIdentical\": %s, \"pitch\": %.3f}\n", n, restore ? "true" : "false",
                         restarted ? "true" : "false", ms, same ? "true" : "false", (double) p.apvts.getParameter ("pitch")->getValue());
            std::fflush (stdout);
            ok = ok && same;
        }
        const int count = editor->pageSyncCount();
        evaluate (web, @"(() => { const x = fracturePedal.rig.renderer.getContext().getExtension('WEBGL_lose_context'); x.loseContext(); setTimeout(() => x.restoreContext(), 200); return 1; })()");
        waitSync (count, 13.0);
        const id message = evaluate (web, @"(() => { const e = document.getElementById('error'); return e.hidden ? '' : e.textContent; })()");
        const juce::String text = [message isKindOfClass:[NSString class]] ? juce::String::fromUTF8 ([(NSString*) message UTF8String]) : juce::String();
        const bool refused = editor->pageSyncCount() == count && text.isNotEmpty();
        std::printf ("{\"loss\": 4, \"refusedWithinTheMinute\": %s, \"message\": \"%s\", \"footprintMB\": %.1f}\n", refused ? "true" : "false", text.toRawUTF8(), footprintMB());
        window.reset();
        pump (0.5);
        return ok && refused ? 0 : 1;
    }

    if (args.contains ("--bench"))
    {
        // One editor (--size, default 1 = 720 px) in a real WKWebView, measured from inside the page and from the
        // processor: frame cost with the GPU finished (a one-pixel read-back), frames while the page turns a knob at the
        // display's pace, frames while the processor's parameter moves (the host-automation path: 30 Hz link), frames
        // while nothing changes, and the renderer's object counts before and after. Prints JSON lines.
        FractureProcessor p;
        p.setUserPresetLibrary (library);
        p.setEditorSize (option (args, "--size", "1").getIntValue());
        auto* editor = new FractureWebEditor (p);
        auto window = std::make_unique<Window> ("FRACTURE bench", editor, [] {});
        WKWebView* web = findWebView (*editor);
        const bool visible = keepVisible (web);
        const double start = juce::Time::getMillisecondCounterHiRes();
        while (editor->pageSyncCount() == 0 && juce::Time::getMillisecondCounterHiRes() - start < 15000.0)
            pump (0.02);
        std::printf ("{\"pageStartedMs\": %.0f, \"mode\": \"%s\", \"occlusionOff\": %s}\n", juce::Time::getMillisecondCounterHiRes() - start,
                     pageMode (web).toRawUTF8(), visible ? "true" : "false");
        if (const auto forced = option (args, "--ratio"); forced.isNotEmpty())
            overrideScale (web, forced.getDoubleValue());
        if (const auto look = option (args, "--look"); look.isNotEmpty())
        {
            const double t = juce::Time::getMillisecondCounterHiRes();
            const bool again = applyTestLook (*editor, web, look);
            std::printf ("{\"look\": %s, \"restartedMs\": %.0f}\n", again ? "true" : "false", juce::Time::getMillisecondCounterHiRes() - t);
        }
        pump (3.0);
        evaluate (web, @R"JS((async () => {
  const p = globalThis.fracturePedal, r = p.rig.renderer, gl = r.getContext(), one = new Uint8Array(4);
  const c = { kind: 'knob', node: 'CTRL_PITCH_ROTATE', range_deg: [-150, 150] };
  const draw0 = r.render.bind(r); window.__frames = 0;
  r.render = (s, cam) => { if (cam === p.camera) window.__frames++; draw0(s, cam); };
  const q = (t, f) => +t[Math.min(t.length - 1, Math.floor(t.length * f))].toFixed(2);
  const dist = (t) => { t.sort((a, b) => a - b); return { median: q(t, 0.5), p90: q(t, 0.9), max: q(t, 1), n: t.length }; };
  const timed = (each) => { const t = []; for (let i = -10; i < 60; i++) { each(i); const t0 = performance.now(); p.draw(); gl.readPixels(0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, one); if (i >= 0) t.push(performance.now() - t0); } return dist(t); };
  const dbg = gl.getExtension('WEBGL_debug_renderer_info');
  const out = { dpr: devicePixelRatio, buffer: p.canvas.width, visibility: document.visibilityState, gpu: gl.getParameter(dbg ? dbg.UNMASKED_RENDERER_WEBGL : gl.RENDERER),
    load: p.rig.stats, before: { ...r.info.memory, programs: r.info.programs.length } };
  for (const k of ['drag0', 'drag1']) out[k] = await new Promise((res) => { const t0 = performance.now(), f0 = window.__frames, st = [];
    const step = (now) => { st.push(now); p.visual(c, 0.5 + 0.4 * Math.sin(now / 300)); now - t0 < 3000 ? requestAnimationFrame(step)
      : res({ ticks: st.length, frames: window.__frames - f0, fps: +((window.__frames - f0) / 3).toFixed(1), tickMs: dist(st.slice(1).map((t, i) => t - st[i])) }); };
    requestAnimationFrame(step); });
  out.still = timed(() => {});
  out.turning = timed((i) => p.visual(c, 0.5 + 0.4 * Math.sin(i * 0.2)));
  for (let i = 0; i < 300; i++) { p.visual(c, (i % 50) / 50); if (i % 10 === 0) p.draw(); }
  p.visual(c, 0.5); p.draw();
  out.after = { ...r.info.memory, programs: r.info.programs.length };
  window.__bench = JSON.stringify(out);
})().catch((e) => { window.__bench = JSON.stringify({ error: String(e) }); }))JS");
        id result = nil;
        for (int i = 0; i < 600 && ! [result isKindOfClass:[NSString class]]; ++i)
        {
            pump (0.1);
            result = evaluate (web, @"window.__bench || null");
        }
        const bool ok = [result isKindOfClass:[NSString class]];
        std::printf ("%s\n", ok ? [result UTF8String] : "{\"error\": \"the page's benchmark did not finish\"}");
        const auto frames = [web] { const id v = evaluate (web, @"window.__frames"); return [v isKindOfClass:[NSNumber class]] ? [v intValue] : -1; };
        pump (1.0);
        const int idle0 = frames();
        pump (3.0);
        const int idle1 = frames();
        // The processor's parameter moves as a host's automation moves it; the page follows over the 30 Hz link.
        auto* pitch = p.apvts.getParameter ("pitch");
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        int sets = 0;
        for (double t = 0; t < 3000.0; t = juce::Time::getMillisecondCounterHiRes() - t0, ++sets)
        {
            pitch->setValueNotifyingHost ((float) (0.5 + 0.4 * std::sin (t / 300.0)));
            pump (0.004);
        }
        pump (0.5);
        const int auto1 = frames();
        std::printf ("{\"idleFramesIn3s\": %d, \"automation\": {\"seconds\": 3, \"parameterSets\": %d, \"framesDrawn\": %d}, \"footprintMB\": %.1f}\n",
                     idle1 - idle0, sets, auto1 - idle1, footprintMB());
        if (args.contains ("--attribute"))
        {
            // Where the time and the memory go: load stages, a second (warm) probe bake and a redraw, then one class of
            // GPU object freed at a time with a hold, for tests/webkit_footprint_series.sh to read each step.
            struct Step { const char* name; NSString* js; };
            const Step steps[] = {
                { "stats", @"JSON.stringify(fracturePedal.rig.stats)" },
                { "warmProbeBakeMs", @"(() => { const t = performance.now(); fracturePedal.rig.bakeProbes(); const g = fracturePedal.rig.renderer.getContext(); g.finish(); return Math.round(performance.now() - t); })()" },
                { "warmDrawMs", @"(() => { const r = fracturePedal.rig, t = performance.now(); r.renderer.shadowMap.needsUpdate = true; r.renderer.render(r.scene, fracturePedal.camera); r.renderer.getContext().finish(); return Math.round(performance.now() - t); })()" },
                { "info", @"JSON.stringify({ memory: fracturePedal.rig.renderer.info.memory, programs: fracturePedal.rig.renderer.info.programs.length, size: fracturePedal.rig.renderer.getDrawingBufferSize(new fracturePedal.rig.THREE.Vector2()).toArray() })" },
                { "compressedFormats", @"(() => { const g = fracturePedal.rig.renderer.getContext(); return ['WEBGL_compressed_texture_astc', 'EXT_texture_compression_bptc', 'WEBGL_compressed_texture_s3tc', 'WEBGL_compressed_texture_etc'].filter((e) => g.getExtension(e)).join(' ') + ' | max ' + g.getParameter(g.MAX_TEXTURE_SIZE); })()" },
                { "hold", @"0" },
                { "drop:maps", @"(() => { const seen = new Set(); fracturePedal.rig.scene.traverse((o) => { for (const [k, v] of Object.entries(o.material || {})) if (v && v.isTexture && k !== 'envMap' && !seen.has(v)) { seen.add(v); v.dispose(); } }); return seen.size; })()" },
                { "drop:probes", @"(() => { const r = fracturePedal.rig, n = r.stats.probes; r.look.probes = 0; r.bakeProbes(); return n; })()" },
                { "drop:shadowMaps", @"(() => { let n = 0; fracturePedal.rig.scene.traverse((o) => { if (o.isLight && o.shadow && o.shadow.map) { o.shadow.map.dispose(); o.shadow.map = null; ++n; } }); return n; })()" },
                { "drop:geometry", @"(() => { const seen = new Set(); fracturePedal.rig.scene.traverse((o) => { if (o.geometry && !seen.has(o.geometry)) { seen.add(o.geometry); o.geometry.dispose(); } }); return seen.size; })()" },
                { "drop:environments", @"(() => { const h = fracturePedal.rig.held(); h.environment?.dispose(); let n = 1; for (const e of h.keyless) if (e.target) { e.target.dispose(); ++n; } return n; })()" },
                { "drop:hdriAndLightMaps", @"(() => { const h = fracturePedal.rig.held(); h.world.dispose(); h.plateLight?.dispose(); h.groundAO?.dispose(); return 3; })()" },
                { "drop:materials", @"(() => { const r = fracturePedal.rig, seen = new Set(); r.scene.traverse((o) => { for (const m of [o.material, r.held().probeMaterials.get(o)]) if (m && !seen.has(m)) { seen.add(m); m.dispose(); } }); return seen.size + ' materials, programs left ' + r.renderer.info.programs.length; })()" },
                { "drop:drawingBuffer", @"(() => { fracturePedal.rig.renderer.setSize(1, 1, false); return 1; })()" },
                { "drop:programs", @"(() => { const ps = [...fracturePedal.rig.renderer.info.programs]; for (const p of ps) p.destroy(); return ps.length; })()" },
                { "drop:rendererState", @"(() => { fracturePedal.rig.renderer.dispose(); return 1; })()" },
                { "drop:context", @"(() => { fracturePedal.rig.renderer.forceContextLoss(); return 1; })()" },
            };
            for (const auto& step : steps)
            {
                if (juce::String (step.name).startsWith ("warm") && ! args.contains ("--warm"))
                    continue;  // a second bake leaves more behind than the first (measured), so the plain run skips it
                const id v = evaluate (web, step.js);
                std::printf ("{\"step\": \"%s\", \"epochMs\": %lld, \"result\": %s}\n", step.name, (long long) juce::Time::currentTimeMillis(),
                             v == nil ? "null" : [[NSString stringWithFormat:@"%@", v] UTF8String]);
                std::fflush (stdout);
                if (juce::String (step.name).startsWith ("drop") || juce::String (step.name) == "hold")
                    pump (7.0);
            }
        }
        window.reset();
        pump (0.5);
        return ok ? 0 : 1;
    }

    if (const auto shots = option (args, "--shots"); shots.isNotEmpty())
    {
        const juce::File dir (shots);
        dir.createDirectory();
        const double settle = option (args, "--settle", "2000").getIntValue() / 1000.0;
        const auto script = juce::File::getCurrentWorkingDirectory().getChildFile (option (args, "--eval-file"));
        NSString* const setup = option (args, "--eval-file").isEmpty() ? nil
                              : [NSString stringWithUTF8String:script.loadFileAsString().toRawUTF8()];
        // The display's bezel, mm on the panel -> points (the page's own mapping: p3-layout.json's camera).
        const auto layout = juce::JSON::parse (juce::File (FRACTURE_DESIGN_DIR).getChildFile ("p3-layout.json"));
        const auto* bezel = layout["display"]["bezel"].getArray();
        const double span = layout["camera"]["ortho_scale_mm"];
        int failures = 0;
        for (int size = 0; size < FractureProcessor::kNumEditorSizes; ++size)
        {
            FractureProcessor p;
            p.setUserPresetLibrary (library);
            p.setEditorSize (size);
            if (const auto name = option (args, "--name"); name.isNotEmpty())
                if (const auto o = p.saveUserPreset (name, true); ! o.ok())
                    return std::printf ("--name: %s\n", o.error.toRawUTF8()), 1;
            for (const auto& pair : juce::StringArray::fromTokens (option (args, "--set"), ",", ""))
            {
                auto* prm = p.apvts.getParameter (pair.upToFirstOccurrenceOf ("=", false, false));
                if (prm == nullptr)
                    return std::printf ("--set: no parameter in %s\n", pair.toRawUTF8()), 1;
                prm->setValueNotifyingHost (pair.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
            }
            if (const auto cal = option (args, "--cal"); cal.isNotEmpty())
                p.setInputCalibrationDbu (cal.getFloatValue());
            std::unique_ptr<Tone> tone;
            if (const auto a = option (args, "--tone"); a.isNotEmpty())
                tone = std::make_unique<Tone> (p, a.getFloatValue());
            auto* editor = new FractureWebEditor (p);
            auto window = std::make_unique<Window> ("FRACTURE " + juce::String (size), editor, [] {});
            window->centreWithSize (window->getWidth(), window->getHeight());
            const bool visible = keepVisible (findWebView (*editor));
            const double start = juce::Time::getMillisecondCounterHiRes();
            while (editor->pageSyncCount() == 0 && juce::Time::getMillisecondCounterHiRes() - start < 15000.0)
                pump (0.05);
            const bool started = editor->pageSyncCount() > 0 && applyTestLook (*editor, findWebView (*editor), option (args, "--look"))
                              && (! args.contains ("--no-webgl") || withoutWebGL (*editor, findWebView (*editor)));
            pump (settle);
            const int px = editor->getWidth();
            const double k = px / span;
            const double x0 = (*bezel)[0], y0 = (*bezel)[1], x1 = (*bezel)[2], y1 = (*bezel)[3];
            const CGRect rect = CGRectMake ((x0 + span / 2) * k, (span / 2 - y1) * k, (x1 - x0) * k, (y1 - y0) * k);
            WKWebView* web = findWebView (*editor);
            bool ok = started && web != nil;
            // Pass 1: the screen's own ratio; pass 2: ratio 1, rendered by WebKit (not a downscale).
            for (const double forced : { 0.0, 1.0 })
            {
                if (! ok)
                    break;
                if (forced > 0)
                {
                    ok = overrideScale (web, forced);
                    pump (settle);
                }
                if (setup != nil)
                {
                    evaluate (web, setup);
                    pump (option (args, "--eval-wait", "1000").getIntValue() / 1000.0);
                }
                const double ratio = pageRatio (web);
                const auto tag = juce::String (juce::roundToInt (ratio)) + "x";
                if (setup != nil)  // the page as the snapshot shows it
                    if (const id m = evaluate (web, @"globalThis.fractureMeasure ? JSON.stringify(globalThis.fractureMeasure()) : ''");
                        [m isKindOfClass:[NSString class]] && [m length] > 0)
                        std::printf ("measure %d px %s: %s\n", px, tag.toRawUTF8(), [m UTF8String]);
                ok = ok && ratio > 0 && snapshot (web, px, dir.getChildFile ("editor_" + juce::String (px) + "_" + tag + ".png"));
                if (args.contains ("--tiles") && forced == 0.0 && size == FractureProcessor::kNumEditorSizes - 1)
                {
                    // The largest window's canvas itself, and the same view in 3 x 3 tiles at three times the scale.
                    ok = ok && canvasTile (web, 1, 0, 0, dir.getChildFile ("canvas_" + juce::String (px) + "_" + tag + ".png"));
                    for (int t = 0; t < 9; ++t)
                        ok = ok && canvasTile (web, 3, t % 3, t / 3, dir.getChildFile ("tile_" + juce::String (t / 3) + juce::String (t % 3) + ".png"));
                }
                if (args.contains ("--names"))
                {
                    const auto names = dir.getChildFile ("names");
                    names.createDirectory();
                    for (int n = 0; n < p.getNumPrograms() && ok; ++n)
                    {
                        p.setCurrentProgram (n);
                        pump (0.3);  // the 30 Hz link, then a page frame
                        const auto stem = juce::String (px) + "_" + juce::String (n) + "_" + tag;
                        ok = snapshot (web, rect.size.width, names.getChildFile (stem + ".png"), rect);
                    }
                }
                const id state = evaluate (web, @"document.visibilityState");
                std::printf ("size %d: %d px, page started %s, %s, devicePixelRatio %.2f, page %s%s, snapshots %s\n", size,
                             px, started ? "yes" : "NO", pageMode (web).toRawUTF8(), ratio,
                             [state isKindOfClass:[NSString class]] ? [state UTF8String] : "unknown",
                             visible ? "" : " (occlusion detection not switched off)", ok ? "written" : "FAILED");
            }
            overrideScale (web, 0);
            failures += ok ? 0 : 1;
            window.reset();
        }
        return failures == 0 ? 0 : 1;
    }

    const int instances = juce::jlimit (1, 4, option (args, "--instances", "1").getIntValue());
    std::vector<std::unique_ptr<FractureProcessor>> processors;
    std::vector<std::unique_ptr<Window>> windows;
    int open = instances;
    for (int i = 0; i < instances; ++i)
    {
        auto& p = *processors.emplace_back (std::make_unique<FractureProcessor>());
        p.setUserPresetLibrary (library);
        if (const auto s = option (args, "--size"); s.isNotEmpty())
            p.setEditorSize (s.getIntValue());
        if (i == instances - 1 && args.contains ("--doomed"))
            std::printf ("saved \"Doomed Preset\": %s\n", p.saveUserPreset ("Doomed Preset", true).ok() ? "yes" : "NO");
        auto& w = *windows.emplace_back (std::make_unique<Window> ("FRACTURE " + juce::String (i + 1), p.createEditor(), [&open] {
            if (--open == 0)
                juce::MessageManager::getInstance()->stopDispatchLoop();
        }));
        w.setTopLeftPosition (40 + i * (w.getWidth() + 20), 60);
        if (! keepVisible (findWebView (*w.getContentComponent())))
            std::printf ("editor %d: occlusion detection not switched off\n", i + 1);
    }
    std::unique_ptr<Churn> churn;
    if (args.contains ("--churn"))
        churn = std::make_unique<Churn> (processors, true);
    if (const auto doomed = option (args, "--doomed"); doomed.isNotEmpty())
    {
        churn = std::make_unique<Churn> (processors, false);  // prints selections only
        juce::Timer::callAfterDelay (juce::jmax (1, doomed.getIntValue()) * 1000, [&processors] {
            const auto o = processors.back()->deleteUserPreset ("Doomed Preset");
            std::printf ("DELETED \"Doomed Preset\": %s\n", o.ok() ? "yes" : o.error.toRawUTF8());
            std::fflush (stdout);
        });
    }
    // Camera views for every editor (P4.2's memory check), --view-at seconds after opening (the 3D pedal must be up):
    // "Right ¾" or a sequence "Right ¾,Front", each view drawn before the next.
    if (const auto view = option (args, "--view"); view.isNotEmpty())
        juce::Timer::callAfterDelay (option (args, "--view-at", "6").getIntValue() * 1000, [&windows, view] {
            juce::Array<juce::var> names;
            for (const auto& n : juce::StringArray::fromTokens (view, ",", ""))
                names.add (n.trim());
            const auto script = "(() => { if (!globalThis.fractureCamera) return 'no 3D pedal'; const names = " + juce::JSON::toString (juce::var (names), true)
                              + "; const step = (i) => { fractureCamera.view(names[i]); if (i + 1 < names.length)"
                                " requestAnimationFrame(() => requestAnimationFrame(() => step(i + 1))); }; step(0); return names.join(' > '); })()";
            for (auto& w : windows)
            {
                const id r = evaluate (findWebView (*w->getContentComponent()), [NSString stringWithUTF8String:script.toRawUTF8()]);
                std::printf ("view: %s\n", [[r description] UTF8String]);
            }
            std::fflush (stdout);
            juce::Timer::callAfterDelay (2000, [&windows] {  // the view each editor shows once the sequence has run
                for (auto& w : windows)
                {
                    const id r = evaluate (findWebView (*w->getContentComponent()), @"globalThis.fracturePedal ? fracturePedal.viewName : 'none'");
                    std::printf ("view shown: %s\n", [[r description] UTF8String]);
                }
                std::fflush (stdout);
            });
        });
    // Real mouse gestures in the first editor (P4.2), --drags-at seconds after opening. The script defines dragStep(i):
    // {kind, path: [[x, y], ...]} in CSS px of the page, or null to end; kind "full" (press, drag, release), "down"
    // (press, drag, held), "up" (drag, release: continues a held one), "move" (button up), "dblclick", "key" (path:
    // [[keyCode, character], ...]) or "snap" (a PNG of the page to step.file); and dragProbe(i), whose JSON is printed
    // 400 ms after each step. Events are step.ms (default 16) apart. The host's parameter gestures are printed as they happen.
    static GesturePrinter gestures;
    if (const auto drags = option (args, "--drags"); drags.isNotEmpty())
    {
        gestures.processor = processors.front().get();
        for (auto* p : gestures.processor->getParameters())
            p->addListener (&gestures);
        juce::Timer::callAfterDelay (option (args, "--drags-at", "8").getIntValue() * 1000, [&windows, drags] {
            WKWebView* web = findWebView (*windows.front()->getContentComponent());
            [[web window] makeKeyAndOrderFront:nil];
            [[web window] makeFirstResponder:web];
            evaluate (web, [NSString stringWithUTF8String:juce::File (drags).loadFileAsString().toRawUTF8()]);
            auto run = std::make_shared<std::function<void (int)>>();  // ponytail: keeps itself alive; a test that quits
            *run = [web, run] (int i) {
                const auto step = juce::JSON::parse (juce::String::fromUTF8 ([[evaluate (web, [NSString stringWithFormat:@"JSON.stringify(dragStep(%d))", i]) description] UTF8String]));
                const auto* path = step["path"].getArray();
                if (path == nullptr || path->isEmpty())
                {
                    std::printf ("drags: done\n");
                    std::fflush (stdout);
                    return;
                }
                const auto kind = step["kind"].toString();
                if (kind == "snap")
                    std::printf ("snap: %s\n", snapshot (web, [web bounds].size.width, juce::File (step["file"].toString())) ? "written" : "FAILED");
                std::vector<std::tuple<NSEventType, double, double, int>> events;
                const auto n = path->size();
                for (int k = 0; k < n; ++k)
                {
                    const double x = (*path)[k][0], y = (*path)[k][1];
                    if (kind == "snap")
                        break;
                    if (kind == "key")
                        events.emplace_back (NSEventTypeKeyDown, x, y, 0);  // keyCode, character
                    else if (kind == "move")
                        events.emplace_back (NSEventTypeMouseMoved, x, y, 0);
                    else if (kind == "dblclick")
                        for (int c = 1; c <= 2; ++c)
                        {
                            events.emplace_back (NSEventTypeLeftMouseDown, x, y, c);
                            events.emplace_back (NSEventTypeLeftMouseUp, x, y, c);
                        }
                    else
                        events.emplace_back (k == 0 && kind != "up" ? NSEventTypeLeftMouseDown
                                             : k == n - 1 && kind != "down" ? NSEventTypeLeftMouseUp
                                                                            : NSEventTypeLeftMouseDragged, x, y, 1);
                }
                const int ms = step.getProperty ("ms", 16);
                for (size_t k = 0; k < events.size(); ++k)
                    juce::Timer::callAfterDelay ((int) k * ms, [web, e = events[k]] {
                        if (std::get<0> (e) == NSEventTypeKeyDown)
                            sendKey (web, (int) std::get<1> (e), (int) std::get<2> (e));
                        else
                            sendMouse (web, std::get<0> (e), std::get<1> (e), std::get<2> (e), std::get<3> (e));
                    });
                juce::Timer::callAfterDelay ((int) events.size() * ms + 400, [web, run, i] {
                    const id r = evaluate (web, [NSString stringWithFormat:@"JSON.stringify(dragProbe(%d))", i]);
                    std::printf ("drag %d: %s\n", i, [[r description] UTF8String]);
                    std::fflush (stdout);
                    (*run) (i + 1);
                });
            };
            (*run) (0);
        });
    }
    if (const auto quit = option (args, "--quit-after"); quit.isNotEmpty())
        juce::Timer::callAfterDelay (juce::jmax (1, quit.getIntValue()) * 1000, [&windows] {
            std::printf ("quit: footprint %.1f MB\n", footprintMB());
            std::fflush (stdout);
            for (auto& w : windows)
                if (w->isVisible())
                    w->closeButtonPressed();
        });
    juce::MessageManager::getInstance()->runDispatchLoop();
    churn.reset();
    windows.clear();  // editors before their processors
    return 0;
}
