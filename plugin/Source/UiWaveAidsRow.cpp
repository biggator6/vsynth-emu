// The WAVE page's row of the XT's SAMPLE screens' aids (UiWaveAidsRow.h, v729)
#include "UiWaveAidsRow.h"
#include "PluginParamIds.h"
#include "PluginWaveEdit.h"
#include "UiLook.h"
#include "UiValueBar.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr int kPointW = 104, kTempoW = 170;
constexpr float kTempoScale = 10000.0f;   // [FW] Original Tempo's units, 1/10,000 BPM

// Each button's name, width and what it does to the shown view; none for the two the row does itself
struct ButtonDef {
    const char* name;
    int width;
    void (*act)(WaveEditView&) = nullptr;
};
template <WaveEditView::Aid kAid, bool kEarlier>
void press(WaveEditView& v) {
    v.aid(kAid, kEarlier);
}
constexpr std::array<ButtonDef, WaveAidsRow::kButtons> kButtonDefs { {
    { "< Adjust", 70, press<WaveEditView::Aid::adjust, true> },
    { "Adjust >", 70, press<WaveEditView::Aid::adjust, false> },
    { "< Zero Cross", 92, press<WaveEditView::Aid::zeroCross, true> },
    { "Zero Cross >", 92, press<WaveEditView::Aid::zeroCross, false> },
    { "Length Lock", 88 },
    { "Set", 112 },
} };

// The count's numbers [FW 0x89379c70, IDs 0x13af, 0x13b0, 0x13b5 and 0x13b6], each its place in the meter
struct ValueDef {
    ValueBar::Def bar;
    const char* before;   // said before the number
    int XtWaveMeter::* field;
    int width;
};
constexpr std::array<ValueDef, WaveAidsRow::kValues> kValueDefs { {
    { { 1.0, 16.0, 4.0, "", 8.0 }, "Sign ", &XtWaveMeter::beats, 58 },
    { { 0.0, 3.0, 1.0, "", 1.5 }, "/", &XtWaveMeter::unit, 34 },
    { { 0.0, 99.0, 1.0, "", 8.0 }, "Meas ", &XtWaveMeter::measures, 64 },
    { { -15.0, 30.0, 0.0, "", 7.5 }, "Beat ", &XtWaveMeter::beat, 64 },
} };

// Sign's unit, by its index: 2, 4, 8 or 16
int unitNamed(double index) {
    return 2 << juce::jlimit(0, 3, juce::roundToInt(index));
}
std::optional<double> unitTyped(const juce::String& text) {
    const auto n = ValueBar::number(text);
    for (int index = 0; n && index <= 3; ++index)
        if (juce::exactlyEqual(*n, static_cast<double>(unitNamed(index)))) return index;
    return std::nullopt;
}

juce::String bpm(long tempo) {
    return juce::String(static_cast<float>(tempo) / kTempoScale, 2) + " BPM";
}
} // namespace

WaveAidsRow::WaveAidsRow(VSynthEmuProcessor& p, std::function<WaveEditView&()> shown)
    : processor_(p), shown_(std::move(shown)) {
    for (juce::Label* l : { &point_, &tempo_ }) {
        l->setFont(Look::sans(11.0f));
        l->setColour(juce::Label::textColourId, Look::label);
        addAndMakeVisible(*l);
    }
    for (size_t b = 0; b < kButtons; ++b) {
        buttons_[b] = std::make_unique<juce::TextButton>(kButtonDefs[b].name);
        addAndMakeVisible(*buttons_[b]);
        if (!kButtonDefs[b].act) continue;
        buttons_[b]->onClick = [this, act = kButtonDefs[b].act] {
            act(shown_());
            refresh();
        };
    }
    buttons_[kLock]->onClick = [this] {
        shown_().setLocked(!shown_().locked());
        refresh();
    };
    buttons_[kSetTempo]->onClick = [this] { setTempo(); };
    for (size_t v = 0; v < kValues; ++v) {
        values_[v] = ValueBar::make(kValueDefs[v].bar);
        values_[v]->textFromValueFunction = [before = kValueDefs[v].before, unit = v == kUnit](double n) {
            return before + juce::String(unit ? unitNamed(n) : juce::roundToInt(n));
        };
        values_[v]->onValueChange = [this] { setByHand(); };
        addAndMakeVisible(*values_[v]);
        typed_[v] = std::make_unique<TypedValue>(*this, *values_[v], v == kUnit ? unitTyped : ValueBar::number);
    }
}

LoopMeter::Loop WaveAidsRow::loopNow() {
    const WaveEditView& view = shown_();
    const auto* tempo = processor_.apvts.getRawParameterValue(Params::oscId(view.osc(), Params::kOrigTempo));
    const long length = view.at(WaveEditView::Point::fwdEnd) - view.at(WaveEditView::Point::fwdStart);
    return { PluginWaveEdits::fileOf(processor_, view.osc()).getFullPathName(), view.frames(), length,
             std::lround(tempo->load() * kTempoScale) };
}

void WaveAidsRow::setByHand() {
    XtWaveMeter set;
    for (size_t v = 0; v < kValues; ++v) set.*kValueDefs[v].field = juce::roundToInt(values_[v]->getValue());
    meter().setByHand(set);
    refresh();
}

void WaveAidsRow::setTempo() {
    const auto tempo = meter().tempo();
    auto* param = processor_.apvts.getParameter(Params::oscId(shown_().osc(), Params::kOrigTempo));
    if (!tempo || !param) return;
    meter().keep();   // the count this tempo is of
    juce::ParameterAttachment(*param, [](float) {}).setValueAsCompleteGesture(static_cast<float>(*tempo) / kTempoScale);
    refresh();
}

void WaveAidsRow::refresh() {
    const WaveEditView& view = shown_();
    const bool free = processor_.hasRom() && view.frames() > 0 && !processor_.sampleEdit().busy();
    LoopMeter& m = meter();
    if (free && !view.held()) m.follow(loopNow());   // not under a drag
    for (size_t b = 0; b < kButtons; ++b) buttons_[b]->setEnabled(free);
    for (const Button b : { kZeroLeft, kZeroRight }) buttons_[b]->setEnabled(free && view.crossable());
    for (size_t v = 0; v < kValues; ++v) {
        values_[v]->setEnabled(free);
        values_[v]->setValue(m.meter().*kValueDefs[v].field, juce::dontSendNotification);
    }
    buttons_[kLock]->setToggleState(view.locked(), juce::dontSendNotification);
    buttons_[kSetTempo]->setButtonText(free && m.tempo() ? "Set " + bpm(*m.tempo()) : juce::String("Set"));
    point_.setText(view.chosenName(), juce::dontSendNotification);
    tempo_.setText(free ? "Original Tempo " + bpm(loopNow().tempo) : juce::String(), juce::dontSendNotification);
}

void WaveAidsRow::resized() {
    auto r = getLocalBounds();
    const auto put = [&r](juce::Component& c, int width) {
        c.setBounds(r.removeFromLeft(width));
        r.removeFromLeft(Look::gap);
    };
    put(point_, kPointW);
    for (size_t b = 0; b < kSetTempo; ++b) put(*buttons_[b], kButtonDefs[b].width);
    r.removeFromLeft(Look::gap);
    for (size_t v = 0; v < kValues; ++v) put(*values_[v], kValueDefs[v].width);
    put(*buttons_[kSetTempo], kButtonDefs[kSetTempo].width);
    tempo_.setBounds(r.removeFromLeft(kTempoW));
}
