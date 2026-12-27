#pragma once
// The WAVE page's row of the XT's SAMPLE edits (v727; research/UI_DESIGN.md {#sample-edit-row}): Cut, Normalize,
// Reverse, Trim, LR-Mix, Clear and Zero Insert, on the shown OSC's Edit region and Current, those that take a number
// with it beside them (dragged, or typed on a double-click), as the XT's edit window asks for it; and Undo.  Each is
// PluginSampleEdit's to make.  With no samples folder chosen yet (d-32) it is asked for first, then the edit made.  All
// at rest while an edit is under way.  v728, the clipboard's: Copy, Paste and Insert, the last two at rest while it is
// empty; and Region, with where it goes beside it: a file, or the end of the other OSC's wave.
#include "PluginProcessor.h"
#include "UiCard.h"
#include "UiParts.h"
#include "UiTypedValue.h"
#include "UiWaveEdit.h"
#include <array>
#include <functional>
#include <memory>

class SampleEditRow : public juce::Component {
public:
    // `shown`: the shown OSC's view
    SampleEditRow(VSynthEmuProcessor& p, std::function<WaveEditView&()> shown);
    static constexpr int kHeight = 24;
    enum Button : size_t {
        kCut, kCopy, kPaste, kInsert, kClear, kNormalize, kReverse, kTrim, kLrMix, kZeroInsert, kRegion, kEdits
    };
    enum Value : size_t { kPercent, kFade, kSilence, kValues };
    enum RegionTo : int { kToFile, kToOther };
    juce::Button& button(Button b) { return *buttons_[b]; }
    juce::Button& undo() { return undo_; }
    juce::Slider& value(Value v) { return *values_[v]; }
    TypedValue& typed(Value v) { return *typed_[v]; }
    Ui::Segmented& regionTo() { return *regionTo_; }
    // The folder's picker, the page's checks' own in its place; and its answer, none where it was closed, the edit
    // that waited made in it
    std::function<void(std::function<void(const juce::File&)>)> askFolder;
    void refresh();
    void resized() override;

private:
    VSynthEmuProcessor& processor_;
    std::function<WaveEditView&()> shown_;
    std::array<std::unique_ptr<juce::TextButton>, kEdits> buttons_;
    std::array<std::unique_ptr<LearnSlider>, kValues> values_;
    std::array<std::unique_ptr<TypedValue>, kValues> typed_;
    std::unique_ptr<Ui::Segmented> regionTo_;
    bool regionToOther_ = false;
    juce::TextButton undo_ { "Undo" };
    std::unique_ptr<juce::FileChooser> chooser_;
    void press(size_t b);
    void make(size_t b);
    int otherOsc() const { return 1 - shown_().osc(); }
};
