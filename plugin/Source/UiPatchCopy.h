#pragma once
// The XT's PATCH Copy and RHYTHM Copy windows (v736; research/UI_DESIGN.md {#patch-copy}), one window for whichever
// plays: the nine parts; where the copy comes from (what plays, the XT's TEMP, or a patch or kit of the project browsed),
// its zone or key and, of an OSC or a COSM, which of the two; the same of where it goes; and Execute, which says what
// came of it and leaves the window open, as the XT's.  A box the part chosen doesn't use rests.  Opened from the patch
// box's menu, in a call-out at the patch's name.
#include "PluginPatchCopy.h"
#include "UiParts.h"
#include "UiPatchList.h"
#include <array>
#include <functional>
#include <memory>

class VSynthEmuProcessor;

class PatchCopyView : public juce::Component {
public:
    // `project`: the one the patch box browses; `done`: after each copy made
    PatchCopyView(VSynthEmuProcessor& p, ListedProject project, std::function<void()> done);
    static void open(VSynthEmuProcessor& p, const ListedProject& project, juce::Component& at,
                     std::function<void()> done);
    static constexpr int kWidth = 420, kHeight = 206;
    void resized() override;
    void paint(juce::Graphics&) override;

    // The boxes and buttons, for the checks
    enum Box : size_t { kFrom, kFromAt, kFromUnit, kToAt, kToUnit, kBoxes };
    juce::ComboBox& box(Box b) { return boxes_[b]; }
    juce::Button& partButton(XtCopyPart part);
    juce::TextButton& execute() { return execute_; }
    juce::String said() const { return said_.getText(); }

private:
    VSynthEmuProcessor& processor_;
    const ListedProject project_;
    const bool kit_;
    std::function<void()> done_;
    juce::Label title_, from_, to_, said_;
    std::array<std::unique_ptr<Ui::Segmented>, 2> parts_;   // a zone's own, then the patch's
    std::array<juce::ComboBox, kBoxes> boxes_;
    juce::TextButton execute_ { "Execute" };
    XtCopyPart part_ = XtCopyPart::zone;
    void choosePart(XtCopyPart part);
    PluginCopyAsk asked() const;
    void fill();        // the boxes' choices
    void show();        // whether there is such a copy, and what to know of it
    void copy();
};
