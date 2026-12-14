// FRACTURE editor harness (macOS, test only, never shipped): opens the WebView editor of one or
// more processor instances in real windows, so the page runs in a real WKWebView without a host
// and without installing anything. User presets go to a scratch folder, never the user's own.
//
//   fracture_editor_harness.app/Contents/MacOS/fracture_editor_harness
//       [--instances K] [--size 0..3] [--presets <dir>] [--churn] interactive: quit by closing every window
//       --shots <dir> [--settle <ms>]                            one window per size; PNG snapshots; then exit
//
// --shots writes editor_<px>_2x.png (the WKWebView's own snapshot at the screen's scale) and
// editor_<px>_1x.png (the same snapshot taken at half the point width: WebKit's downscale of the page,
// not a page rendered at device pixel ratio 1).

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

bool snapshot (WKWebView* web, double pointWidth, const juce::File& out)
{
    WKSnapshotConfiguration* config = [[WKSnapshotConfiguration alloc] init];
    config.snapshotWidth = @(pointWidth);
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
            std::printf ("size %d: %d px, page started %s, snapshots %s, screen scale %.1f\n", size, px, started ? "yes" : "NO",
                         a && b ? "written" : "FAILED", window->getPeer() != nullptr ? window->getPeer()->getPlatformScaleFactor() : 0.0);
            failures += (started && a && b) ? 0 : 1;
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
