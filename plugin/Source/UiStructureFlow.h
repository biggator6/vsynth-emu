#pragma once
// The Structure's flow (research/UI_DESIGN.md, "The window"; v695, the user's "yes, build it", 2026-12-09): a small
// drawing left of the path strip's Structure label of how the tone's blocks are joined in the Structure Type chosen, as
// the XT's own PATCH Edit Com General screen draws it (the XT Owner's Manual, p. 44): OSC 1's line above OSC 2's, the
// two joined into MOD, and what follows MOD on one line to AMP.  Its layout is made from xtToneOrder (XtToneMod.h), the
// order the tone renders in, so it can't say other than the sound: a COSM before MOD is on its own OSC's line, one
// after MOD on the joined line.  The V-Synth's alone: rom.4's tone runs Type 1's path whatever its Structure
// (HARDWARE_FIRMWARE.md, {#structure-flow}).
#include "UiBlocks.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

class StructureFlow : public juce::Component {
public:
    using State = juce::AudioProcessorValueTreeState;
    static constexpr int kTypes = 3;   // Structure Type's values, TYPE 1…TYPE 3 (ID 0x293)

    // The line a box is on: the upper (OSC 1's buffer), the lower (OSC 2's), or the joined one, from MOD on
    enum class Line { upper, lower, joined };
    struct Box {
        Blocks::Block block;
        int column = 0;
        Line line = Line::joined;
    };
    // A Structure Type's boxes, 0…2, in the order the tone renders them, AMP last
    static std::vector<Box> boxesOf(int structure);

    StructureFlow(State& state, const juce::String& structureId);

    int structure() const;                              // the Structure Type it draws, the parameter's now
    static int widest();                                // its width at the Type of the most columns, kept for all three
    juce::Rectangle<int> boxArea(const Box& b) const;   // where a box is drawn
    void refresh();                                     // repaints if the Structure has moved since it last did
    int shown() const { return shown_; }                // the Structure it last repainted for, -1 before the first

    void paint(juce::Graphics&) override;

private:
    State& state_;
    juce::String structureId_;
    int shown_ = -1;
};
