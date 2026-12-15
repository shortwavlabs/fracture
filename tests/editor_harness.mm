// FRACTURE editor harness (macOS, test only, never shipped): opens the WebView editor of one or
// more processor instances in real windows, so the page runs in a real WKWebView without a host
// and without installing anything. User presets go to a scratch folder, never the user's own.
//
//   fracture_editor_harness.app/Contents/MacOS/fracture_editor_harness
//       [--instances K] [--size 0..3] [--presets <dir>] [--churn | --doomed <s>] [--quit-after <s>]
//                                                                interactive: close every window to quit (or --quit-after)
//       --shots <dir> [--settle <ms>] [--name <preset>] [--names] [--set id=v,...]   one window per size; PNGs; exit
//       --cycles <n>                                                open, load and close an editor n times; then exit
//
// --shots writes editor_<px>_<r>x.png at two device pixel ratios: the screen's own (2 on a Retina display), and 1,
// which WebKit renders itself (WKWebView's test-only device scale override: the page sees devicePixelRatio 1 and lays
// out, draws its canvases and sizes its WebGL buffer for it). --name saves and selects a user preset of that name first
// (a long name shows the display's truncation); --names adds names/<px>_<n>_<r>x.png, the display with each factory
// preset; --set sets parameters first, as normalised values (0..1), e.g. autoGain=1,mix=0. The page's devicePixelRatio
// is printed for every pass.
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
        result = value;
        done = true;
    }];
    for (int i = 0; i < 100 && ! done; ++i)
        pump (0.05);
    return result;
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

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp activateIgnoringOtherApps:YES];
    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add (argv[i]);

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

    if (const auto shots = option (args, "--shots"); shots.isNotEmpty())
    {
        const juce::File dir (shots);
        dir.createDirectory();
        const double settle = option (args, "--settle", "2000").getIntValue() / 1000.0;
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
            auto* editor = new FractureWebEditor (p);
            auto window = std::make_unique<Window> ("FRACTURE " + juce::String (size), editor, [] {});
            window->centreWithSize (window->getWidth(), window->getHeight());
            const bool visible = keepVisible (findWebView (*editor));
            const double start = juce::Time::getMillisecondCounterHiRes();
            while (editor->pageSyncCount() == 0 && juce::Time::getMillisecondCounterHiRes() - start < 15000.0)
                pump (0.05);
            const bool started = editor->pageSyncCount() > 0;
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
                const double ratio = pageRatio (web);
                const auto tag = juce::String (juce::roundToInt (ratio)) + "x";
                ok = ok && ratio > 0 && snapshot (web, px, dir.getChildFile ("editor_" + juce::String (px) + "_" + tag + ".png"));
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
