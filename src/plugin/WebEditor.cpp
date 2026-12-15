// FRACTURE — the production editor: a WebView page (web/) over the processor.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.

#include "WebEditor.h"

#include <cmath>
#include <cstring>
#include <map>

#include "FractureWebData.h"
#include "factory_presets.h"

namespace fracture
{
// macOS, JUCE 9.0.3: removes the __JUCE__ script message handler and user script that
// ~WKWebViewImpl leaves on the content controller (WebViewTeardown_mac.mm).
void detachWebKitIntegration (juce::Component& browser);
}

namespace
{
const juce::Colour background { 0xff0e0f11 };

using Browser = juce::WebBrowserComponent;

const char* mimeFor (const juce::String& name)
{
    static const std::pair<const char*, const char*> types[] = {
        { ".html", "text/html" }, { ".js", "text/javascript" }, { ".css", "text/css" },
        { ".json", "application/json" }, { ".glb", "model/gltf-binary" }, { ".png", "image/png" },
        { ".woff2", "font/woff2" }, { ".ttf", "font/ttf" }, { ".txt", "text/plain" } };
    for (auto [ext, mime] : types)
        if (name.endsWithIgnoreCase (ext))
            return mime;
    return "application/octet-stream";
}

// The bundled files by name (BinaryData keeps the file name, not its folder).
std::optional<Browser::Resource> resource (const juce::String& path)
{
    const auto name = path == "/" ? juce::String ("index.html") : path.fromLastOccurrenceOf ("/", false, false);
    for (int i = 0; i < FractureWebData::namedResourceListSize; ++i)
        if (name == FractureWebData::originalFilenames[i])
        {
            int size = 0;
            const char* data = FractureWebData::getNamedResource (FractureWebData::namedResourceList[i], size);
            std::vector<std::byte> bytes (static_cast<size_t> (size));
            std::memcpy (bytes.data(), data, bytes.size());
            return Browser::Resource { std::move (bytes), mimeFor (name) };
        }
    return std::nullopt;
}

juce::String kindName (FractureProcessor::PresetKind k)
{
    switch (k)
    {
        case FractureProcessor::PresetKind::factory: return "factory";
        case FractureProcessor::PresetKind::user: return "user";
        case FractureProcessor::PresetKind::none: break;
    }
    return "none";
}

juce::var outcome (const fracture::userpresets::Outcome& o)
{
    juce::DynamicObject::Ptr r { new juce::DynamicObject };
    r->setProperty ("ok", o.ok());
    r->setProperty ("error", o.error);
    r->setProperty ("name", o.name);
    return r.get();
}

juce::var failure (const juce::String& error) { return outcome ({ error, {} }); }
}  // namespace

bool FractureWebEditor::webViewAvailable()
{
#if JUCE_WINDOWS
    static const bool available = Browser::areOptionsSupported (
        Browser::Options{}.withBackend (Browser::Options::Backend::webview2));
    return available;
#else
    return true;
#endif
}

int FractureWebEditor::effectiveSizeIndex (int saved, juce::Rectangle<int> screen)
{
    int i = juce::jlimit (0, FractureProcessor::kNumEditorSizes - 1, saved);
    while (i > 0 && FractureProcessor::kEditorSizes[i] > juce::jmin (screen.getWidth(), screen.getHeight()) - 40)
        --i;
    return i;
}

FractureWebEditor::FractureWebEditor (FractureProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      params ([&p]
      {
          std::vector<juce::RangedAudioParameter*> r;
          for (auto* param : p.getParameters())
              if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
                  r.push_back (ranged);
          return r;
      }()),
      relays ([this]
      {
          std::vector<std::unique_ptr<juce::WebSliderRelay>> r;
          for (auto* param : params)
              r.push_back (std::make_unique<juce::WebSliderRelay> (param->paramID));
          return r;
      }()),
      options (makeOptions()),
      browser (options)
{
    for (size_t i = 0; i < params.size(); ++i)
        links.push_back (std::make_unique<fracture::PolledWebLink> (*params[i], *relays[i]));
    textValues.assign (params.size(), -1.0f);
    userNames = proc.getUserPresetNames();
    userNamesRevision = FractureProcessor::userPresetLibraryRevision();
    userNamesValid = true;
    status = makeStatus();
    statusJson = juce::JSON::toString (status, true);
    addAndMakeVisible (browser);
    setResizable (false, false);
    applySize (proc.getEditorSize());
    browser.goToURL (Browser::getResourceProviderRoot());
    startTimerHz (30);
}

FractureWebEditor::~FractureWebEditor()
{
    stopTimer();
    if (seedHeld)
        pressSeed (false);  // the page's release may never arrive
    links.clear();          // ends an open drag gesture
#if JUCE_MAC
    fracture::detachWebKitIntegration (browser);
#endif
}

Browser::Options FractureWebEditor::makeOptions()
{
    auto o = Browser::Options{}
                 .withNativeIntegrationEnabled()
                 .withKeepPageLoadedWhenBrowserIsHidden()
                 .withResourceProvider ([] (const juce::String& path) { return resource (path); })
                 .withInitialisationData ("version", JucePlugin_VersionString);
    for (auto& r : relays)
        o = o.withOptionsFrom (*r);
    o = o.withNativeFunction ("fractureSync", [this] (const juce::Array<juce::var>&, auto complete)
            {
                ++pageSyncs;
                resendAll();
                complete (status);
            })
          .withNativeFunction ("fractureCalibration", [this] (const juce::Array<juce::var>& a, auto complete)
            {
                if (a.size() == 1 && (a[0].isDouble() || a[0].isInt()))
                    proc.setInputCalibrationDbu (float (double (a[0])));
                sendStatus (false);
                complete (status);
            })
          .withNativeFunction ("fractureSize", [this] (const juce::Array<juce::var>& a, auto complete)
            {
                if (a.size() == 1 && a[0].isInt() && int (a[0]) >= 0 && int (a[0]) < FractureProcessor::kNumEditorSizes)
                    applySize (int (a[0]));
                sendStatus (false);
                complete (status);
            })
          .withNativeFunction ("fractureSeed", [this] (const juce::Array<juce::var>& a, auto complete)
            {
                if (a.size() == 1 && a[0].isBool())
                    pressSeed (bool (a[0]));
                complete (juce::var (seedHeld));
            })
          .withNativeFunction ("fracturePreset", [this] (const juce::Array<juce::var>& a, auto complete)
            {
                auto r = presetOperation (a);
                sendStatus (false);
                r.getDynamicObject()->setProperty ("state", status);  // the page renders it either way
                complete (r);
            });
#if JUCE_WINDOWS
    o = o.withBackend (Browser::Options::Backend::webview2)
            .withWinWebView2Options (Browser::Options::WinWebView2{}
                .withUserDataFolder (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                         .getChildFile ("Shortwav Labs/FRACTURE/WebView2"))
                .withBackgroundColour (background)
                .withStatusBarDisabled());
#endif
    return o;
}

juce::var FractureWebEditor::presetOperation (const juce::Array<juce::var>& a)
{
    if (a.isEmpty() || ! a[0].isString())
        return failure ("no operation");
    const auto op = a[0].toString();
    const auto text = [&a] (int i) { return a.size() > i && a[i].isString() ? a[i].toString() : juce::String(); };
    if (op == "factory" && a.size() == 2 && a[1].isInt() && int (a[1]) >= 0
        && int (a[1]) < int (fracture::kFactoryPresets.size()))
    {
        proc.applyFactoryPreset (int (a[1]));
        return outcome ({ {}, fracture::kFactoryPresets[size_t (int (a[1]))].name });
    }
    if (op == "step" && a.size() == 2 && a[1].isInt())
    {
        proc.stepPreset (int (a[1]) < 0 ? -1 : 1);
        return outcome ({});
    }
    if (op == "user")
        return outcome (proc.loadUserPreset (text (1)));
    if (op == "save")
        return outcome (proc.saveUserPreset (text (1), a.size() > 2 && a[2].isBool() && bool (a[2])));
    if (op == "rename")
        return outcome (proc.renameUserPreset (text (1), text (2)));
    if (op == "delete")
        return outcome (proc.deleteUserPreset (text (1)));
    return failure ("unknown operation " + op);
}

void FractureWebEditor::pressSeed (bool down)
{
    auto set = [this] (const char* id, float plain)
    {
        auto* param = proc.apvts.getParameter (id);
        param->beginChangeGesture();
        param->setValueNotifyingHost (param->convertTo0to1 (plain));
        param->endChangeGesture();
    };
    // As the native editor and the hardware (beads/ui.cc): a press in continuous mode
    // switches to gated; a hold of 4 s or more re-locks continuous.
    if (down && ! seedHeld)
    {
        seedHeld = true;
        seedPressedAt = juce::Time::getMillisecondCounter();
        if (proc.apvts.getParameter (ids::seedMode)->getValue() < 0.5f)
            set (ids::seedMode, 1.0f);
        set (ids::seed, 1.0f);
    }
    else if (! down && seedHeld)
    {
        seedHeld = false;
        set (ids::seed, 0.0f);
        if (juce::Time::getMillisecondCounter() - seedPressedAt >= kSeedLockHoldMs)
            set (ids::seedMode, 0.0f);
    }
}

// The chosen size is stored; the window takes the largest size up to it that fits the screen.
void FractureWebEditor::applySize (int index)
{
    proc.setEditorSize (index);
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* display = isShowing() ? displays.getDisplayForRect (getScreenBounds()) : displays.getPrimaryDisplay();
    const auto screen = display != nullptr ? display->userBounds.toNearestInt() : juce::Rectangle<int> (4096, 4096);
    const int size = FractureProcessor::kEditorSizes[effectiveSizeIndex (proc.getEditorSize(), screen)];
    setSize (size, size);
}

juce::var FractureWebEditor::makeStatus() const
{
    const auto preset = proc.getPresetState();
    juce::DynamicObject::Ptr p { new juce::DynamicObject };
    p->setProperty ("kind", kindName (preset.kind));
    p->setProperty ("index", preset.factoryIndex);
    p->setProperty ("name", preset.kind == FractureProcessor::PresetKind::factory
                                ? juce::String (fracture::kFactoryPresets[size_t (preset.factoryIndex)].name)
                                : preset.userName);
    p->setProperty ("modified", preset.modified);

    juce::Array<juce::var> factory, user;
    for (const auto& f : fracture::kFactoryPresets)
        factory.add (juce::String (f.name));
    for (const auto& n : userNames)
        user.add (n);

    juce::DynamicObject::Ptr s { new juce::DynamicObject };
    s->setProperty ("preset", p.get());
    s->setProperty ("factory", factory);
    s->setProperty ("user", user);
    s->setProperty ("calibration", proc.getInputCalibrationDbu());
    s->setProperty ("sizeIndex", proc.getEditorSize());
    s->setProperty ("seedHeld", seedHeld);
    return s.get();
}

void FractureWebEditor::sendStatus (bool force)
{
    // Listing reads the preset folder: only when some instance changed the library, or on a resend.
    if (const auto revision = FractureProcessor::userPresetLibraryRevision();
        force || ! userNamesValid || revision != userNamesRevision)
    {
        userNames = proc.getUserPresetNames();
        userNamesRevision = revision;
        userNamesValid = true;
    }
    auto next = makeStatus();
    auto json = juce::JSON::toString (next, true);
    if (! force && json == statusJson)
        return;
    status = std::move (next);
    statusJson = std::move (json);
    browser.emitEventIfBrowserIsVisible ("fractureState", status);
}

void FractureWebEditor::sendMeter()
{
    // Input peak since the last tick, at the calibrated measurement point (docs/P3-INTEGRATION.md §3).
    const float peak = proc.takeInputPeak();
    const float db = peak > 0.0f ? juce::jmax (kMeterFloorDb, 20.0f * std::log10 (peak)) : kMeterFloorDb;
    if (juce::exactlyEqual (db, meterDb))
        return;
    meterDb = db;
    browser.emitEventIfBrowserIsVisible ("fractureMeter", meterDb);
}

// The host's own text for each parameter whose value changed ("35 %", "delay", "+1.5 dB"),
// for the page's tooltips and accessible values.
void FractureWebEditor::sendTexts()
{
    juce::DynamicObject::Ptr changed { new juce::DynamicObject };
    for (size_t i = 0; i < params.size(); ++i)
        if (const float v = params[i]->getValue(); ! juce::exactlyEqual (v, textValues[i]))
        {
            textValues[i] = v;
            changed->setProperty (params[i]->paramID, params[i]->getCurrentValueAsText());
        }
    if (changed->getProperties().isEmpty())
        return;
    texts = changed.get();
    browser.emitEventIfBrowserIsVisible ("fractureText", texts);
}

void FractureWebEditor::resendAll()
{
    for (auto& l : links)
        l->sendInitialUpdate();
    std::fill (textValues.begin(), textValues.end(), -1.0f);
    sendTexts();
    sendStatus (true);
    browser.emitEventIfBrowserIsVisible ("fractureMeter", meterDb);
}

void FractureWebEditor::timerCallback()
{
    for (auto& l : links)
        l->poll();
    sendTexts();
    sendStatus (false);
    sendMeter();
}

void FractureWebEditor::visibilityChanged()
{
    if (isShowing())
        resendAll();  // events sent while hidden were dropped
}

float FractureWebEditor::relayValue (const juce::String& id) const
{
    for (size_t i = 0; i < params.size(); ++i)
        if (params[i]->paramID == id)
            return relays[i]->getValue();
    return std::nanf ("");
}

void FractureWebEditor::paint (juce::Graphics& g) { g.fillAll (background); }

void FractureWebEditor::resized() { browser.setBounds (getLocalBounds()); }
