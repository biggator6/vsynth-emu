// The WAVE page's row of the XT's SAMPLE edits (UiSampleEditRow.h, v727)
#include "UiSampleEditRow.h"
#include "UiAsk.h"
#include "UiLook.h"
#include <optional>
#include <utility>

namespace {
constexpr int kButtonW = 80, kValueW = 84, kBeside = 4;   // a value beside its button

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
    std::optional<SampleEditRow::Value> value;
};
constexpr std::array<EditDef, SampleEditRow::kEdits> kEditDefs { {
    { "Cut", XtWaveFunction::cut, std::nullopt },
    { "Normalize", XtWaveFunction::normalize, SampleEditRow::kPercent },
    { "Reverse", XtWaveFunction::reverse, std::nullopt },
    { "Trim", XtWaveFunction::trim, SampleEditRow::kFade },
    { "LR-Mix", XtWaveFunction::lrMix, std::nullopt },
    { "Clear", XtWaveFunction::clear, std::nullopt },
    { "Zero Insert", XtWaveFunction::zeroInsert, SampleEditRow::kSilence },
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
    if (processor_.sampling().folder().isDirectory()) return make(b);
    askFolder([this, b](const juce::File& f) {
        if (f != juce::File() && processor_.sampling().setFolder(f)) make(b);
    });
}

void SampleEditRow::make(size_t b) {
    const EditDef& def = kEditDefs[b];
    shown_().editSamples(def.function, def.value ? juce::roundToInt(values_[*def.value]->getValue()) : 0);
    refresh();
}

void SampleEditRow::refresh() {
    WaveEditView& view = shown_();
    const bool free = processor_.hasRom() && view.frames() > 0 && !processor_.sampleEdit().busy();
    for (auto& b : buttons_) b->setEnabled(free);
    undo_.setEnabled(processor_.sampleEdit().canUndo(view.osc()));
}

void SampleEditRow::resized() {
    auto r = getLocalBounds();
    undo_.setBounds(r.removeFromRight(kButtonW));
    for (size_t b = 0; b < kEdits; ++b) {
        buttons_[b]->setBounds(r.removeFromLeft(kButtonW));
        if (const auto v = kEditDefs[b].value) {
            r.removeFromLeft(kBeside);
            values_[*v]->setBounds(r.removeFromLeft(kValueW).withSizeKeepingCentre(kValueW, 18));
        }
        r.removeFromLeft(Look::gap);
    }
}
