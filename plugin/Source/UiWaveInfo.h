#pragma once
// The WAVE page's two settings of a wave that no parameter holds (v730; the XT's SAMPLE Information screen, [MAN]
// p. 112; research/UI_DESIGN.md {#sample-edit-row}): Original Fine Tune in cents and the backward loop's Loop Mode, each
// the session's own edit of the shown wave (PluginWaveEdits::setFine, setBackward), which a save writes into its file.
// The screen's others are the OSC's parameters: Original Key and Loop Mode in the same card, Original Tempo on the aids'
// row.  Made once for each OSC by index, after its POINTS card's parameters.
#include "PluginWaveEdit.h"
#include "UiKnob.h"
#include "UiTypedValue.h"
#include "UiWaveEdit.h"

class VSynthEmuProcessor;

class WaveInfo : public juce::Component {
public:
    WaveInfo(VSynthEmuProcessor& p, const WaveEditView& view);
    static constexpr int kCells = 3;   // the knob's cell and the box's two in a ControlGrid
    static int height();
    void refresh();   // the editor's timer's (WavePage::refresh): the wave's as it plays, unless one is being turned
    Knob& fineTune() { return fine_; }
    TypedValue& typedFineTune() { return typed_; }
    juce::ComboBox& backwardMode() { return backward_; }
    void resized() override;

private:
    VSynthEmuProcessor& processor_;
    const WaveEditView& view_;
    Knob fine_;
    TypedValue typed_;
    juce::ComboBox backward_;
    juce::Label backwardName_;
    void keepFine();
    void keepBackward();
};
