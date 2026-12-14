// FRACTURE — WKWebView teardown for JUCE 9.0.3 (macOS).
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// With native integration, JUCE 9.0.3 adds a "__JUCE__" script message handler and a
// user script to the WKWebView's content controller, and ~WKWebViewImpl removes
// neither: WebKit keeps both, and each closed editor leaves memory behind. The editor
// calls this before its browser member is destroyed. It relies on a JUCE detail (the
// browser hosts the WKWebView in a child NSViewComponent): check on every JUCE upgrade,
// and drop it once JUCE removes them itself.

#import <WebKit/WebKit.h>

#include <juce_gui_extra/juce_gui_extra.h>

namespace fracture
{
void detachWebKitIntegration (juce::Component& browser);  // declared where it is used (WebEditor.cpp)

void detachWebKitIntegration (juce::Component& browser)
{
    for (auto* child : browser.getChildren())
        if (auto* host = dynamic_cast<juce::NSViewComponent*> (child))
            if (auto* view = (NSView*) host->getView(); [view isKindOfClass:[WKWebView class]])
            {
                WKUserContentController* controller = ((WKWebView*) view).configuration.userContentController;
                [controller removeScriptMessageHandlerForName:@"__JUCE__"];
                [controller removeAllUserScripts];
            }
}
}  // namespace fracture
