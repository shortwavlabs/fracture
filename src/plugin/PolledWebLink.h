// FRACTURE — a WebSliderRelay linked to a parameter without a parameter listener.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// JUCE 9.0.3's WebSliderParameterAttachment is a parameter listener: when a host
// automates on its audio thread it takes a lock and posts to the message queue
// there. This link registers nothing on the parameter. The editor's message-thread
// timer calls poll(), which sends the value when it changed; the page's edits go to
// the host with the same gestures as the stock attachment. The page protocol is the
// stock attachment's: a propertiesChanged event, then denormalised values.

#pragma once

#include <cmath>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>

namespace fracture
{
class PolledWebLink final : private juce::WebSliderRelay::Listener
{
public:
    PolledWebLink (juce::RangedAudioParameter& p, juce::WebSliderRelay& r) : param (p), relay (r)
    {
        relay.addListener (this);
        sendInitialUpdate();
    }

    ~PolledWebLink() override
    {
        relay.removeListener (this);
        if (dragging)
            param.endChangeGesture();  // the page's pointerup may never arrive
    }

    juce::RangedAudioParameter& parameter() const noexcept { return param; }
    bool isDragging() const noexcept { return dragging; }

    // Message thread: sends the parameter's value if it changed since the last send.
    void poll()
    {
        const float v = param.getValue();
        if (! juce::exactlyEqual (v, lastSent))
            push (v);
    }

    void sendInitialUpdate()
    {
        const auto range = param.getNormalisableRange();
        juce::DynamicObject::Ptr o { new juce::DynamicObject };
        o->setProperty ("eventType", "propertiesChanged");
        o->setProperty ("start", range.start);
        o->setProperty ("end", range.end);
        o->setProperty ("skew", range.skew);
        o->setProperty ("name", param.getName (100));
        o->setProperty ("label", param.getLabel());
        o->setProperty ("numSteps", range.interval > 0 ? int ((range.end - range.start) / range.interval) + 1
                                                        : juce::AudioProcessor::getDefaultNumParameterSteps());
        o->setProperty ("interval", range.interval);
        o->setProperty ("parameterIndex", param.getParameterIndex());
        relay.emitEvent (o.get());
        push (param.getValue());
    }

private:
    void push (float normalised)
    {
        lastSent = normalised;
        const juce::ScopedValueSetter<bool> svs (pushing, true);
        relay.setValue (param.convertFrom0to1 (normalised));
    }

    void sliderValueChanged (juce::WebSliderRelay*) override
    {
        if (pushing)
            return;
        const float plain = relay.getValue();
        if (! std::isfinite (plain))
        {
            push (param.getValue());  // put the page back on the parameter
            return;
        }
        const auto& range = param.getNormalisableRange();
        const float normalised = param.convertTo0to1 (juce::jlimit (range.start, range.end, plain));
        if (dragging)
            param.setValueNotifyingHost (normalised);
        else
        {
            param.beginChangeGesture();
            param.setValueNotifyingHost (normalised);
            param.endChangeGesture();
        }
        // The page shows what the parameter took (a switch snaps); its own value is not echoed back.
        const float taken = param.getValue();
        if (! juce::approximatelyEqual (param.convertFrom0to1 (taken), plain))
            push (taken);
        lastSent = taken;
    }

    void sliderDragStarted (juce::WebSliderRelay*) override
    {
        if (! std::exchange (dragging, true))
            param.beginChangeGesture();
    }

    void sliderDragEnded (juce::WebSliderRelay*) override
    {
        if (std::exchange (dragging, false))
            param.endChangeGesture();
    }

    void initialUpdateRequested (juce::WebSliderRelay*) override { sendInitialUpdate(); }

    juce::RangedAudioParameter& param;
    juce::WebSliderRelay& relay;
    float lastSent = -1.0f;
    bool dragging = false, pushing = false;
};
}  // namespace fracture
