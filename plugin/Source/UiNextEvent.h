#pragma once
// The WAVE page's NEXT NOTE (v690; the user's UI list for the next release, 2026-12-08: "return to zero or event
// forward/back when editing events in step or event mode, otherwise have to cycle through all events to get back to the
// one you're editing"; research/UI_DESIGN.md, "The pages", WAVE): in an OSC's POINTS card after Playback Mode, which of
// the wave's steps (XtSynth::waveEvents: from one of the wave's vpno events to the next) that OSC's next note plays.
// In STEP, "Plays step 4 of 12", and First, back one, forward one and Current (the step the editor's Current is in),
// each asking for the count the next note takes (PluginNextEvent, XtSynth::setStepCount); in EVENT, the key that plays
// Current's step, C4 the first and a step a key up; in RETRIGGER and LEGATO, and on a wave with no steps, the buttons
// greyed and the line saying why.  Made once for each OSC by index.
#include "PluginProcessor.h"
#include "UiWaveEdit.h"
#include <array>
#include <atomic>
#include <memory>

class NextEvent : public juce::Component {
public:
    NextEvent(VSynthEmuProcessor& p, int osc, const WaveEditView& view);
    static constexpr int kCells = 3;   // its cells in a ControlGrid
    static int height();
    enum Button : size_t { kFirst, kBack, kForward, kCurrent, kButtons };
    juce::Button& button(Button b) { return *buttons_[b]; }
    juce::String said() const { return line_.getText(); }
    void refresh();                    // the editor's timer: Playback Mode, the wave's steps and the count read again
    int steps() const;                 // the wave's steps, one fewer than their bounds; 0 for none
    int next() const;                  // the step the next note plays, 0 the first
    int stepOf(long frame) const;      // the step a frame is in, held to the steps
    void resized() override;

private:
    VSynthEmuProcessor& processor_;
    const int osc_;
    const WaveEditView& view_;
    const std::atomic<float>& playback_;
    juce::Label name_, line_;
    std::array<std::unique_ptr<juce::TextButton>, kButtons> buttons_;
};
