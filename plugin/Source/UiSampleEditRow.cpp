// The WAVE page's row of the XT's SAMPLE edits (UiSampleEditRow.h, v727)
#include "UiSampleEditRow.h"
#include "UiAsk.h"
#include "UiLook.h"
#include "UiSamplingRows.h"
#include <optional>
#include <utility>

namespace {
constexpr int kValueW = 72, kBeside = 4;   // a value beside its button
constexpr int kUndoW = 60, kRegionToW = 104, kRegionToGroup = 1301;   // Region's choice, and its radio group

// The numbers: each its range [FW 0x89379c70, IDs 0x13aa, 0x13a9 and 0x13ab], what it is at first ([MAN p. 116]'s
// examples), its unit, and the value its middle is at, so a drag reaches a length worth having
struct ValueDef {
    double least, most, first;
    const char* unit;
    double middle;
};
constexpr std::array<ValueDef, SampleEditRow::kValues> kValueDefs { {
    { 0.0, 100.0, 100.0, " %", 50.0 },
    { 1.0, 100.0, 100.0, " smp", 50.0 },
    { 0.0, 2516582.0, 44100.0, " smp", 44100.0 },
} };

struct EditDef {
    const char* name;
    XtWaveFunction function;
    int width;
    std::optional<SampleEditRow::Value> value;
};
constexpr std::array<EditDef, SampleEditRow::kEdits> kEditDefs { {
    { "Cut", XtWaveFunction::cut, 42, std::nullopt },
    { "Copy", XtWaveFunction::copy, 48, std::nullopt },
    { "Paste", XtWaveFunction::paste, 50, std::nullopt },
    { "Insert", XtWaveFunction::insert, 52, std::nullopt },
    { "Clear", XtWaveFunction::clear, 50, std::nullopt },
    { "Normalize", XtWaveFunction::normalize, 78, SampleEditRow::kPercent },
    { "Reverse", XtWaveFunction::reverse, 64, std::nullopt },
    { "Trim", XtWaveFunction::trim, 44, SampleEditRow::kFade },
    { "LR-Mix", XtWaveFunction::lrMix, 60, std::nullopt },
    { "Zero Insert", XtWaveFunction::zeroInsert, 82, SampleEditRow::kSilence },
    { "Region", XtWaveFunction::region, 58, std::nullopt },
} };

// A number typed, its unit after it or not
std::optional<double> numberWithUnit(const juce::String& text) {
    return TypedValue::number(text.trimCharactersAtEnd(" %smp"));
}

std::unique_ptr<LearnSlider> valueBar(const ValueDef& def) {
    auto made = std::make_unique<LearnSlider>(juce::Slider::LinearBar, juce::Slider::NoTextBox);
    made->getProperties().set(Look::editorsOwn, true);
    made->setRange(def.least, def.most, 1.0);
    made->setSkewFactorFromMidPoint(def.middle);
    made->setSliderSnapsToMousePosition(false);
    made->textFromValueFunction = [unit = def.unit](double v) { return juce::String(juce::roundToInt(v)) + unit; };
    made->setValue(def.first, juce::dontSendNotification);
    return made;
}
} // namespace

SampleEditRow::SampleEditRow(VSynthEmuProcessor& p, std::function<WaveEditView&()> shown)
    : processor_(p), shown_(std::move(shown)) {
    for (size_t v = 0; v < kValues; ++v) {
        values_[v] = valueBar(kValueDefs[v]);
        addAndMakeVisible(*values_[v]);
        typed_[v] = std::make_unique<TypedValue>(*this, *values_[v], numberWithUnit);
    }
    for (size_t b = 0; b < kEdits; ++b) {
        buttons_[b] = std::make_unique<juce::TextButton>(kEditDefs[b].name);
        buttons_[b]->onClick = [this, b] { press(b); };
        addAndMakeVisible(*buttons_[b]);
    }
    regionTo_ = SamplingRows::switchOf({ "File", "OSC 2" }, kRegionToGroup,
                                       [this](int to) { regionToOther_ = to == kToOther; });
    addAndMakeVisible(*regionTo_);
    undo_.onClick = [this] {
        shown_().undoEdit();
        refresh();
    };
    addAndMakeVisible(undo_);
    askFolder = [this](std::function<void(const juce::File&)> picked) {
        Ui::pickFolder(chooser_, "Keep edited waves in", processor_.sampling().firstFolder(), std::move(picked));
    };
}

void SampleEditRow::press(size_t b) {
    if (!PluginSampleEdit::keepsFile(kEditDefs[b].function) || processor_.sampling().folder().isDirectory())
        return make(b);
    askFolder([this, b](const juce::File& f) {
        if (f != juce::File() && processor_.sampling().setFolder(f)) make(b);
    });
}

void SampleEditRow::make(size_t b) {
    const EditDef& def = kEditDefs[b];
    const int value = def.value ? juce::roundToInt(values_[*def.value]->getValue()) : 0;
    shown_().editSamples(def.function, value, regionToOther_ ? std::optional(otherOsc()) : std::nullopt);
    refresh();
}

void SampleEditRow::refresh() {
    WaveEditView& view = shown_();
    PluginSampleEdit& edits = processor_.sampleEdit();
    const bool free = processor_.hasRom() && view.frames() > 0 && !edits.busy();
    for (size_t b = 0; b < kEdits; ++b)
        buttons_[b]->setEnabled(free
                                && (edits.hasClipboard() || !PluginSampleEdit::readsClipboard(kEditDefs[b].function)));
    regionTo_->setName(kToOther, "OSC " + juce::String(otherOsc() + 1));
    undo_.setEnabled(edits.canUndo(view.osc()));
}

void SampleEditRow::resized() {
    auto r = getLocalBounds();
    undo_.setBounds(r.removeFromRight(kUndoW));
    for (size_t b = 0; b < kEdits; ++b) {
        buttons_[b]->setBounds(r.removeFromLeft(kEditDefs[b].width));
        if (const auto v = kEditDefs[b].value) {
            r.removeFromLeft(kBeside);
            values_[*v]->setBounds(r.removeFromLeft(kValueW).withSizeKeepingCentre(kValueW, 18));
        }
        r.removeFromLeft(b + 1 < kEdits ? Look::gap : kBeside);
    }
    regionTo_->setBounds(r.removeFromLeft(kRegionToW));
}
