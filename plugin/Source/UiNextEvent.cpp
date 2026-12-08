// The WAVE page's NEXT NOTE (UiNextEvent.h, v690)
#include "UiNextEvent.h"
#include "PluginParamIds.h"
#include "UiControlGrid.h"
#include "UiKnob.h"
#include "UiLook.h"
#include <algorithm>
#include <cmath>

namespace {

// [FW] Playback Mode's choices are RETRIGGER, LEGATO, STEP, EVENT; STEP's step is the zone's count of notes modulo the
// wave's steps, EVENT's the key from C4 up (XtSynth::waveEvents, 0x894e42e0 and 0x894e4070)
constexpr int kStepMode = 2, kEventMode = 3;
constexpr int kFirstKey = 60;
constexpr int kMiddleCOctave = 4;   // C4 is 60, as the XT names it
constexpr int kButtonH = 22, kButtonGap = 4, kNarrowW = 34;
constexpr float kTextSize = 10.0f;

// Each button in NextEvent::Button's order: its name, what it does, and the count it asks for from the step the next
// note plays, the wave's steps and the step Current is in
struct ButtonDef {
    const char* name;
    const char* tip;
    int (*to)(int next, int steps, int atCurrent);
};
constexpr std::array<ButtonDef, NextEvent::kButtons> kButtonDefs { {
    { "|<", "The next note plays the first step", [](int, int, int) { return 0; } },
    { "<", "The next note plays the step before", [](int next, int steps, int) { return (next + steps - 1) % steps; } },
    { ">", "The next note plays the step after", [](int next, int steps, int) { return (next + 1) % steps; } },
    { "Current", "The next note plays the step Current is in", [](int, int, int atCurrent) { return atCurrent; } },
} };

} // namespace

NextEvent::NextEvent(VSynthEmuProcessor& p, int osc, const WaveEditView& view)
    : processor_(p), osc_(osc), view_(view),
      playback_(*p.apvts.getRawParameterValue(Params::oscId(osc, Params::kPlaybackMode))) {
    Look::setTextLook(name_, Look::sans(kTextSize, "Semibold"), Look::label);
    Look::setTextLook(line_, Look::mono(kTextSize), Look::text);
    name_.setText("Next note", juce::dontSendNotification);
    for (size_t b = 0; b < kButtons; ++b) {
        const ButtonDef& d = kButtonDefs[b];
        buttons_[b] = std::make_unique<juce::TextButton>(d.name);
        buttons_[b]->setTooltip(d.tip);
        buttons_[b]->onClick = [this, to = d.to] {
            const int n = steps();
            if (n > 0) processor_.nextEvent().ask(osc_, to(next(), n, stepOf(view_.current())));
        };
        addAndMakeVisible(*buttons_[b]);
    }
    addAndMakeVisible(name_);
    addAndMakeVisible(line_);
    refresh();
}

int NextEvent::height() {
    return Knob::heightFor(ControlGrid::kDial);
}

int NextEvent::steps() const {
    return std::max(0, (int)view_.steps().size() - 1);
}

int NextEvent::next() const {
    const int n = steps();
    return n > 0 ? processor_.modulation().steps(osc_) % n : 0;
}

int NextEvent::stepOf(long frame) const {
    const std::vector<long>& bounds = view_.steps();
    const int n = steps();
    if (n == 0) return 0;
    const int i = (int)(std::upper_bound(bounds.begin(), bounds.end(), frame) - bounds.begin()) - 1;
    return std::clamp(i, 0, n - 1);
}

// What the next note plays, or why the buttons are grey
void NextEvent::refresh() {
    const int mode = (int)std::lround(playback_.load());
    const int n = steps();
    for (auto& b : buttons_) b->setEnabled(mode == kStepMode && n > 0);
    juce::String now = "STEP and EVENT play its steps";
    if (n == 0)
        now = "No steps: plays as RETRIGGER";
    else if (mode == kStepMode)
        now = "Plays step " + juce::String(next() + 1) + " of " + juce::String(n);
    else if (mode == kEventMode)
        now = "Current's step on " + juce::MidiMessage::getMidiNoteName(kFirstKey + stepOf(view_.current()), true, true,
                                                                        kMiddleCOctave);
    if (now != line_.getText()) line_.setText(now, juce::dontSendNotification);
}

void NextEvent::resized() {
    auto r = getLocalBounds();
    auto row = r.removeFromTop(ControlGrid::kDial).withSizeKeepingCentre(getWidth(), kButtonH);
    for (size_t b = 0; b < kButtons; ++b) {
        const bool last = b + 1 == kButtons;
        buttons_[b]->setBounds(last ? row : row.removeFromLeft(kNarrowW));
        row.removeFromLeft(kButtonGap);
    }
    r.removeFromTop(1);
    name_.setBounds(r.removeFromTop(r.getHeight() / 2));
    line_.setBounds(r);
}
