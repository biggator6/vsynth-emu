// The WAVE page's Fine Tune and backward Loop Mode (UiWaveInfo.h, v730)
#include "UiWaveInfo.h"
#include "PluginParamIds.h"
#include "PluginProcessor.h"
#include "UiControlGrid.h"
#include "UiLook.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr int kFieldH = 20, kNameH = 13, kBoxH = 22;   // a typed field's, and a Field's name and box (UiFields.cpp)
constexpr int kFirstMode = 1;                          // One Shot's item, as an item's ID can't be 0

// A typed fine tune: a count of cents, with its unit or without
std::optional<double> typedCents(const juce::String& text) {
    return TypedValue::number(text.removeCharacters("cent "));
}

// The backward loop as it plays, or as the session has it at once, its encode still to come
PluginWaveEdit backwardNow(const VSynthEmuProcessor& p, int osc) {
    const PluginWaveEdit kept = PluginWaveEdits::edit(p, osc);
    return kept.backward ? kept : PluginWaveEdits::backward(p, osc);
}
} // namespace

WaveInfo::WaveInfo(VSynthEmuProcessor& p, const WaveEditView& view)
    : processor_(p),
      view_(view),
      fine_("Fine Tune", ControlGrid::kDial),
      typed_(fine_, fine_.dial(), typedCents, [this] {
          const int middle = fine_.dial().getBounds().getCentreY();
          return juce::Rectangle<int> { 0, middle - kFieldH / 2, fine_.getWidth(), kFieldH };
      }) {
    LearnSlider& dial = fine_.dial();
    dial.textFromValueFunction = [](double v) {
        const auto cents = static_cast<int>(std::lround(v));
        return (cents > 0 ? "+" : "") + juce::String(cents) + " cent";
    };
    dial.setRange(-kWaveFineMost, kWaveFineMost, 1.0);
    // The wave is encoded again for each value kept, so a drag's is kept as it ends
    dial.onDragEnd = [this] { keepFine(); };
    dial.onValueChange = [this] {
        fine_.showValue();
        if (!fine_.dial().isMouseButtonDown()) keepFine();   // typed, or the wheel
    };
    dial.getProperties().set(Look::editorsOwn, true);   // the wave's, no parameter
    fine_.showValue();
    addAndMakeVisible(fine_);
    Look::fieldName(backwardName_, "Backward Loop Mode");
    addAndMakeVisible(backwardName_);
    backward_.addItemList({ "One Shot", "One Way", "Alternate" }, kFirstMode);
    backward_.setTitle("Backward Loop Mode");
    backward_.getProperties().set(Look::editorsOwn, true);
    backward_.onChange = [this] { keepBackward(); };
    addAndMakeVisible(backward_);
}

int WaveInfo::height() {
    return Knob::heightFor(ControlGrid::kDial);
}

void WaveInfo::keepFine() {
    const int osc = view_.osc();
    const auto cents = static_cast<int>(std::lround(fine_.dial().getValue()));
    if (cents != PluginWaveEdits::fine(processor_, osc)) PluginWaveEdits::setFine(processor_, osc, cents);
}

// The backward loop with the mode chosen: the wave's, or, where it goes by the forward loop, one of its own there
void WaveInfo::keepBackward() {
    using Point = WaveEditView::Point;
    if (view_.frames() <= 0) return;
    PluginWaveEdit loop = backwardNow(processor_, view_.osc());
    const int from = loop.backward ? loop.bwdStart : static_cast<int>(view_.at(Point::fwdStart));
    const int to = loop.backward ? loop.bwdEnd : static_cast<int>(view_.at(Point::fwdEnd));
    waveEditBackward(loop, backward_.getSelectedId() - kFirstMode, from, to);
    PluginWaveEdits::setBackward(processor_, view_.osc(), loop);
}

void WaveInfo::refresh() {
    const int osc = view_.osc();
    const bool usable = view_.frames() > 0 && !processor_.sampleEdit().busy();   // nothing changes the wave meanwhile
    fine_.setEnabled(usable);
    backward_.setEnabled(usable);
    LearnSlider& dial = fine_.dial();
    if (!dial.isMouseButtonDown()) {
        const double cents = PluginWaveEdits::fine(processor_, osc);
        // A file's own past the screen's range is shown as it is, never clamped
        dial.setRange(std::min<double>(-kWaveFineMost, cents), std::max<double>(kWaveFineMost, cents), 1.0);
        dial.setValue(cents, juce::dontSendNotification);
        fine_.showValue();
    }
    const PluginWaveEdit loop = backwardNow(processor_, osc);
    const auto* forward = processor_.apvts.getRawParameterValue(Params::oscId(osc, Params::kLoopMode));
    backward_.setSelectedId((loop.backward ? loop.bwdMode : juce::roundToInt(forward->load())) + kFirstMode,
                            juce::dontSendNotification);
}

void WaveInfo::resized() {
    auto r = getLocalBounds();
    fine_.setBounds(r.removeFromLeft(ControlGrid::kCell));
    r.removeFromLeft(ControlGrid::kGap);
    backwardName_.setBounds(r.removeFromTop(kNameH));
    r.removeFromTop(1);
    backward_.setBounds(r.removeFromTop(kBoxH));
}
