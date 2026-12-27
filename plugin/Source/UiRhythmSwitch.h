#pragma once
// The patch box's PATCH / RHYTHM switch (v732, the user's d-37; research/UI_DESIGN.md {#patch-box}): the XT's Patch and
// Rhythm modes [MAN p. 102], one over the other where the box said PATCH, the one played filled.  RHYTHM rests, its
// tooltip saying why, where the project browsed holds no kit.
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

class RhythmSwitch : public juce::Component {
public:
    RhythmSwitch();
    std::function<void(bool rhythm)> onChoose;   // a click on the one not played; show() then says what plays
    // Which plays, and why RHYTHM can't be chosen (empty: it can)
    void show(bool rhythm, const juce::String& noKit);
    void resized() override;

private:
    juce::TextButton patch_ { "PATCH" }, rhythm_ { "RHYTHM" };
    bool shown_ = false;
    juce::String noKit_;
    void chosen(bool rhythm);
};
