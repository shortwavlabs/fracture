// FRACTURE editor harness (macOS, test only, never shipped): opens the WebView editor of one or
// more processor instances in real windows, so the page runs in a real WKWebView without a host
// and without installing anything. User presets go to a scratch folder, never the user's own.
//
//   fracture_editor_harness.app/Contents/MacOS/fracture_editor_harness
//       [--instances K] [--size 0..3] [--presets <dir>] [--churn] interactive: quit by closing every window
//       --shots <dir> [--settle <ms>] [--name <preset>] [--names] one window per size; PNG snapshots; then exit
//
// --shots writes editor_<px>_2x.png (the WKWebView's own snapshot at the screen's scale) and
// editor_<px>_1x.png (the same snapshot taken at half the point width: WebKit's downscale of the page,
// not a page rendered at device pixel ratio 1). --name saves and selects a user preset of that name first (a long
// name shows the display's truncation); --names adds names/<px>_<n>_{1x,2x}.png, the display with each factory preset.

#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>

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
    explicit Churn (std::vector<std::unique_ptr<FractureProcessor>>& ps) : processors (ps) { startTimer (100); }
    void timerCallback() override
    {
        if (++ticks % 15 == 0)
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
                std::printf ("instance %d preset: %s\n", int (i + 1), (seen[i] = line).toRawUTF8());
        }
        std::fflush (stdout);
    }
    std::vector<std::unique_ptr<FractureProcessor>>& processors;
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

    if (const auto shots = option (args, "--shots"); shots.isNotEmpty())
    {
        const juce::File dir (shots);
        dir.createDirectory();
        const int settle = option (args, "--settle", "2000").getIntValue();
        int failures = 0;
        for (int size = 0; size < FractureProcessor::kNumEditorSizes; ++size)
        {
            FractureProcessor p;
            p.setUserPresetLibrary (library);
            p.setEditorSize (size);
            if (const auto name = option (args, "--name"); name.isNotEmpty())
                if (const auto o = p.saveUserPreset (name, true); ! o.ok())
                    return std::printf ("--name: %s\n", o.error.toRawUTF8()), 1;
            auto* editor = new FractureWebEditor (p);
            auto window = std::make_unique<Window> ("FRACTURE " + juce::String (size), editor, [] {});
            window->centreWithSize (window->getWidth(), window->getHeight());
            const double start = juce::Time::getMillisecondCounterHiRes();
            while (editor->pageSyncCount() == 0 && juce::Time::getMillisecondCounterHiRes() - start < 15000.0)
                pump (0.05);
            pump (settle / 1000.0);
            const int px = editor->getWidth();
            WKWebView* web = findWebView (*editor);
            const bool started = editor->pageSyncCount() > 0;
            const bool a = web != nil && snapshot (web, px, dir.getChildFile ("editor_" + juce::String (px) + "_2x.png"));
            const bool b = web != nil && snapshot (web, px / 2.0, dir.getChildFile ("editor_" + juce::String (px) + "_1x.png"));
            bool c = true;
            if (args.contains ("--names") && web != nil)
            {
                // The display's bezel, mm on the panel -> points (the page's own mapping: p3-layout.json's camera).
                const auto layout = juce::JSON::parse (juce::File (FRACTURE_DESIGN_DIR).getChildFile ("p3-layout.json"));
                const auto* bezel = layout["display"]["bezel"].getArray();
                const double span = layout["camera"]["ortho_scale_mm"], k = px / span;
                const double x0 = (*bezel)[0], y0 = (*bezel)[1], x1 = (*bezel)[2], y1 = (*bezel)[3];
                const CGRect rect = CGRectMake ((x0 + span / 2) * k, (span / 2 - y1) * k, (x1 - x0) * k, (y1 - y0) * k);
                const auto names = dir.getChildFile ("names");
                names.createDirectory();
                for (int n = 0; n < p.getNumPrograms(); ++n)
                {
                    p.setCurrentProgram (n);
                    pump (0.3);  // the 30 Hz link, then a page frame
                    const auto stem = juce::String (px) + "_" + juce::String (n) + "_";
                    c = snapshot (web, rect.size.width, names.getChildFile (stem + "2x.png"), rect)
                        && snapshot (web, rect.size.width / 2, names.getChildFile (stem + "1x.png"), rect) && c;
                }
            }
            std::printf ("size %d: %d px, page started %s, snapshots %s, screen scale %.1f\n", size, px, started ? "yes" : "NO",
                         a && b && c ? "written" : "FAILED", window->getPeer() != nullptr ? window->getPeer()->getPlatformScaleFactor() : 0.0);
            failures += (started && a && b && c) ? 0 : 1;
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
        auto& w = *windows.emplace_back (std::make_unique<Window> ("FRACTURE " + juce::String (i + 1), p.createEditor(), [&open] {
            if (--open == 0)
                juce::MessageManager::getInstance()->stopDispatchLoop();
        }));
        w.setTopLeftPosition (40 + i * (w.getWidth() + 20), 60);
    }
    std::unique_ptr<Churn> churn;
    if (args.contains ("--churn"))
        churn = std::make_unique<Churn> (processors);
    juce::MessageManager::getInstance()->runDispatchLoop();
    churn.reset();
    windows.clear();  // editors before their processors
    return 0;
}
