#pragma once
// The SHAPER page's Virtual Pad (v743; research/UI_DESIGN.md {#shaper-page}; Owner's Manual p. 41): the XT's window of
// two squares, XY1 and XY2, drawn at the size it's given, its touches XtShaperPad's own.  Each pad moves two of the
// template's knobs, by their parameters; while no finger is on it, it shows them as they stand.
#include "PluginProcessor.h"
#include "XtShaperPad.h"
#include <array>
#include <optional>
#include <vector>

// One of a template's controls as the page has it: the plugin's parameter, none for one that has none, and its name
struct ShaperKnob {
    std::optional<juce::String> parameter;
    juce::String label;
};
using ShaperKnobs = std::array<ShaperKnob, kXtShaperControls>;

class ShaperPadView : public juce::Component {
public:
    explicit ShaperPadView(VSynthEmuProcessor& p) : processor_(p) {}
    // A template's pads over its knobs; none, an empty window
    void show(const std::optional<XtShaperSetup>& setup, const ShaperKnobs& knobs);
    void setOn(int pad, bool on);
    bool on(int pad) const { return pads_.on[static_cast<size_t>(pad)]; }
    // The knobs' values read again, a repaint only where one moved
    void refresh();
    // A finger, in the XT's window's own points
    void press(XtShaperPoint at);
    void drag(XtShaperPoint at);
    void lift();
    const XtShaperPads& pads() const { return pads_; }

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent& e) override { press(pointAt(e.position)); }
    void mouseDrag(const juce::MouseEvent& e) override { drag(pointAt(e.position)); }
    void mouseUp(const juce::MouseEvent&) override { lift(); }

private:
    using Axes = std::array<juce::RangedAudioParameter*, 2>;   // X, Y; none for an axis that moves nothing
    VSynthEmuProcessor& processor_;
    std::optional<XtShaperSetup> setup_;
    std::array<Axes, kXtShaperPads> moves_ {};
    std::array<std::array<juce::String, 2>, kXtShaperPads> names_;
    std::array<std::array<int, 2>, kXtShaperPads> values_ {};
    XtShaperPads pads_;
    std::vector<juce::RangedAudioParameter*> open_;   // each one's gesture, from its first move to the finger's lift
    bool pressed_ = false;
    void readValues();
    void send(const XtShaperPads::Sent& sent);
    float scale() const;
    XtShaperPoint pointAt(juce::Point<float> at) const;
    juce::Rectangle<float> placeOf(float x, float y, float w, float h) const;
    void paintPad(juce::Graphics& g, size_t pad) const;
    void paintRim(juce::Graphics& g, size_t pad, size_t axis) const;
    void paintPoint(juce::Graphics& g, size_t pad) const;
};
