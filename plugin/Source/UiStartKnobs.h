#pragma once
// The WAVE page's Start Offset as two knobs on its one parameter (v688; the user's UI list for the next release:
// "start point - needs coarse/fine control, currently too coarse for sample editing", and their choice of a coarse and
// a fine control, 2026-12-08; research/UI_DESIGN.md, "The pages", WAVE).  Start: its whole turn the shown wave, its
// frames, or its events where Playback Mode is STEP or EVENT, which count Start Offset in events; the parameter's own
// text.  Fine: a pixel of drag a frame (an event), its text the count.  Both on one ParameterAttachment, a drag one
// gesture; their range always holds the parameter's value, so a value past the wave (a patch's, a host's) is shown as it
// is, never clamped.  Each typed on a double-click (TypedValue): Start in Start Offset's own law (a time, or "smp"),
// Fine a count; past the range, refused.  Made once for each OSC by index, at the front of its POINTS card.
#include "UiKnob.h"
#include "UiTypedValue.h"
#include <atomic>

class StartKnobs : public juce::Component, private juce::Slider::Listener {
public:
    StartKnobs(juce::AudioProcessorValueTreeState& state, int osc);
    static constexpr int kCells = 2;   // its two knobs' cells in a ControlGrid
    static int height();
    // The shown wave, the editor's timer's (WavePage::refresh): its frames and its events; 0 frames for none
    void setWave(long frames, long events);
    long units() const { return units_; }   // what Start's whole turn spans, in frames or events; 0 for no wave
    bool countsEvents() const;               // Playback Mode STEP or EVENT
    Knob& coarse() { return coarse_; }
    Knob& fine() { return fine_; }
    TypedValue& typedCoarse() { return coarseTyped_; }
    TypedValue& typedFine() { return fineTyped_; }
    void resized() override;

private:
    juce::RangedAudioParameter& start_;
    const std::atomic<float>& playback_;
    Knob coarse_, fine_;
    juce::ParameterAttachment attachment_;
    TypedValue coarseTyped_, fineTyped_;
    long units_ = 0;
    bool events_ = false;     // the units are events (STEP, EVENT)
    bool showing_ = false;    // the parameter's value going onto the dials, which mustn't send it back
    bool dragging_ = false;   // a drag's gesture is open
    float value() const;      // the parameter's, in frames or events
    void show(float value);
    void fit(float value);    // both dials' range: the wave's units and the value wherever it is
    void sliderValueChanged(juce::Slider* s) override;
    void sliderDragStarted(juce::Slider*) override;
    void sliderDragEnded(juce::Slider*) override;
};
