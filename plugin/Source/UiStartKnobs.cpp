// The WAVE page's Start Offset, coarse and fine (UiStartKnobs.h, v688)
#include "UiStartKnobs.h"
#include "PluginParamIds.h"
#include "PluginStartOffset.h"
#include "UiControlGrid.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

namespace {

// [FW] Playback Mode's choices are RETRIGGER, LEGATO, STEP, EVENT; from STEP on, Start Offset counts events, not samples
// (research/FIRMWARE_FACTS.md, "Start Offset", v152)
constexpr int kFirstEventMode = 2;
constexpr int kFieldH = 20;   // the typed field's height, across the knob at its dial's middle

// Start's typed text in Start Offset's own law (a time, ms if bare, or "smp"); none for text with no number or a sign,
// which the law would read as 0
std::optional<double> typedStart(const juce::String& text) {
    if (!text.containsAnyOf("0123456789") || text.containsChar('-')) return std::nullopt;
    return (double)startOffsetFromText(text);
}

// Fine's typed text: its count, with the unit it's shown with or none
std::optional<double> typedCount(const juce::String& text) {
    return TypedValue::number(text.removeCharacters("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"));
}

// The typed field's place in a knob: across it at its dial's middle, wider than the dial for a value's text
juce::Rectangle<int> fieldOver(const Knob& knob, const juce::Slider& dial) {
    return { 0, dial.getBounds().getCentreY() - kFieldH / 2, knob.getWidth(), kFieldH };
}

} // namespace

StartKnobs::StartKnobs(juce::AudioProcessorValueTreeState& state, int osc)
    : start_(*state.getParameter(Params::oscId(osc, Params::kStartOffset))),
      playback_(*state.getRawParameterValue(Params::oscId(osc, Params::kPlaybackMode))),
      coarse_("Start", ControlGrid::kDial),
      fine_("Fine", ControlGrid::kDial),
      attachment_(start_, [this](float v) { show(v); }),
      coarseTyped_(coarse_, coarse_.dial(), typedStart, [this] { return fieldOver(coarse_, coarse_.dial()); }),
      fineTyped_(fine_, fine_.dial(), typedCount, [this] { return fieldOver(fine_, fine_.dial()); }) {
    coarse_.dial().textFromValueFunction = [](double v) { return startOffsetText((int)std::lround(v)); };
    fine_.dial().textFromValueFunction = [this](double v) {
        const juce::String count((juce::int64)std::llround(v));
        return events_ ? "event " + count : count + " smp";
    };
    for (Knob* k : { &coarse_, &fine_ }) {
        MidiLearn::attach(k->dial(), start_.paramID);
        k->dial().addListener(this);
        k->showValue();   // in its own text from the first frame
        addAndMakeVisible(*k);
    }
    fit(value());
    attachment_.sendInitialUpdate();
}

int StartKnobs::height() {
    return Knob::heightFor(ControlGrid::kDial);
}

bool StartKnobs::countsEvents() const {
    return std::lround(playback_.load()) >= kFirstEventMode;
}

float StartKnobs::value() const {
    return start_.convertFrom0to1(start_.getValue());
}

void StartKnobs::setWave(long frames, long events) {
    const bool counts = countsEvents();
    const long units = counts ? events : frames;
    if (units == units_ && counts == events_) return;
    units_ = units;
    events_ = counts;
    fit(value());
    fine_.showValue();   // its unit
}

// The wave's units, or the parameter's own range with no wave, and the value past them where it is
void StartKnobs::fit(float v) {
    const double span = units_ > 0 ? (double)(units_ - 1) : (double)kStartOffsetMax;
    const double top = std::max({ span, (double)v, 1.0 });
    for (Knob* k : { &coarse_, &fine_ }) k->dial().setRange(0.0, top, 1.0);
    // Fine's whole turn as many pixels of drag as it has units: a pixel a frame (an event)
    fine_.dial().setMouseDragSensitivity((int)std::min(top, (double)std::numeric_limits<int>::max()));
}

void StartKnobs::show(float v) {
    const juce::ScopedValueSetter<bool> showing(showing_, true);
    fit(v);
    for (Knob* k : { &coarse_, &fine_ }) k->dial().setValue(v, juce::sendNotificationSync);
}

void StartKnobs::sliderValueChanged(juce::Slider* s) {
    if (showing_) return;
    const auto v = (float)s->getValue();
    if (dragging_)
        attachment_.setValueAsPartOfGesture(v);
    else
        attachment_.setValueAsCompleteGesture(v);   // a typed value, or the wheel
}

void StartKnobs::sliderDragStarted(juce::Slider*) {
    dragging_ = true;
    attachment_.beginGesture();
}

void StartKnobs::sliderDragEnded(juce::Slider*) {
    attachment_.endGesture();
    dragging_ = false;
}

void StartKnobs::resized() {
    auto r = getLocalBounds();
    coarse_.setBounds(r.removeFromLeft(ControlGrid::kCell));
    r.removeFromLeft(ControlGrid::kGap);
    fine_.setBounds(r.removeFromLeft(ControlGrid::kCell));
}
