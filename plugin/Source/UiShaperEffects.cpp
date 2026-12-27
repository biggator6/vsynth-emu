// The SHAPER page's EFFECTS card: see UiShaperEffects.h (v743).
#include "UiShaperEffects.h"
#include "PluginShaper.h"
#include "UiControls.h"
#include "UiLook.h"
#include <algorithm>

namespace {
constexpr int kOnW = 100, kOnH = 24, kTypeW = 200, kDial = 30, kKnobW = 80;
constexpr int kReverbSend = 0x2a2;   // [FW] the OSC mix's own send, which the FX page's switches don't hold

constexpr std::array<ShaperEffectRow::Block, ShaperEffects::kRows> kBlocks { {
    { "MFX", "fxMfxOn", "fxMfxType", &XtShaperLists::mfx, &XtFxCatalog::mfxTypes, &XtFxCatalog::mfx },
    { "Chorus", "fxChoOn", "fxChoType", &XtShaperLists::chorus, &XtFxCatalog::chorusTypes, &XtFxCatalog::chorus },
    { "Reverb", "fxRevOn", "fxRevType", &XtShaperLists::reverb, &XtFxCatalog::reverbTypes, &XtFxCatalog::reverb },
} };
} // namespace

ShaperEffectRow::ShaperEffectRow(VSynthEmuProcessor& p, const XtShaperLists& lists, const Block& block)
    : processor_(p), lists_(lists), block_(block), on_(block.name) {
    using State = juce::AudioProcessorValueTreeState;
    onAttached_ = Controls::attached<State::ButtonAttachment>(on_, p.apvts, block.onParameter);
    int item = 1;
    for (const std::string& name : p.fxCatalog().*block.types) type_.addItem(name, item++);
    type_.setTitle(juce::String(block.name) + " Type");
    typeAttached_ = Controls::attached<State::ComboBoxAttachment>(type_, p.apvts, block.typeParameter);
    addAndMakeVisible(on_);
    addAndMakeVisible(type_);
    refresh();
}

ShaperEffectRow::ShaperDial ShaperEffectRow::knobFor(int id, const juce::String& name) const {
    if (id == kXtShaperNoAssign) return {};
    const char* plugins = id == kReverbSend ? "tvaRevSend" : VSynthEmuProcessor::fxKnobOf(id);
    if (plugins != nullptr) return { Controls::knob(processor_.apvts, plugins, name, kDial), std::nullopt };
    const XtFxCatalog& catalog = processor_.fxCatalog();
    const auto& params = (catalog.*block_.params)[static_cast<size_t>(*shownType_)];
    const auto of = std::ranges::find(params, id, &XtFxParam::id);
    if (of == params.end()) return {};
    auto made = std::make_unique<Knob>(name, kDial);
    juce::Slider& dial = made->dial();
    dial.getProperties().set(Look::editorsOwn, true);
    dial.textFromValueFunction = [values = catalog.values, id](double v) {
        return juce::String(values->text(id, juce::roundToInt(v)));
    };
    dial.setRange(of->low, of->high, 1.0);
    dial.setDoubleClickReturnValue(true, of->def);
    dial.setValue(processor_.fxParam(id, of->def), juce::dontSendNotification);
    dial.onValueChange = [this, id, shown = made.get()] {
        processor_.setFxParam(id, juce::roundToInt(shown->dial().getValue()));
        shown->showValue();
    };
    made->showValue();
    return { std::move(made), *of };
}

void ShaperEffectRow::refresh() {
    const int type = Controls::paramValue(processor_.apvts, block_.typeParameter);
    if (shownType_ != type) {
        shownType_ = type;
        const XtShaperEffect& main = (lists_.*block_.main)[static_cast<size_t>(type)];
        for (size_t i = 0; i < knobs_.size(); ++i) {
            knobs_[i] = knobFor(main.ids[i], juce::String(main.names[i]));   // kXtShaperNoAssign: none
            if (knobs_[i].made) addAndMakeVisible(*knobs_[i].made);
        }
        resized();
    }
    for (ShaperDial& knob : knobs_) {
        if (!knob.own || knob.made->dial().isMouseButtonDown()) continue;
        const int now = processor_.fxParam(knob.own->id, knob.own->def);
        if (now == juce::roundToInt(knob.made->dial().getValue())) continue;
        knob.made->dial().setValue(now, juce::dontSendNotification);
        knob.made->showValue();
    }
}

void ShaperEffectRow::resized() {
    auto r = getLocalBounds();
    on_.setBounds(r.removeFromLeft(kOnW).withSizeKeepingCentre(kOnW, kOnH));
    type_.setBounds(r.removeFromLeft(kTypeW).withSizeKeepingCentre(kTypeW, kOnH));
    r.removeFromLeft(Look::gap);
    for (ShaperDial& knob : knobs_) {
        const auto at = r.removeFromLeft(kKnobW).withHeight(Knob::heightFor(kDial));
        if (knob.made) knob.made->setBounds(at);
    }
}

ShaperEffects::ShaperEffects(VSynthEmuProcessor& p, std::shared_ptr<const ShaperLibrary> library)
    : library_(std::move(library)) {
    for (size_t i = 0; i < rows_.size(); ++i) {
        rows_[i] = std::make_unique<ShaperEffectRow>(p, library_->lists, kBlocks[i]);
        addAndMakeVisible(*rows_[i]);
    }
}

void ShaperEffects::refresh() {
    for (auto& row : rows_) row->refresh();
}

void ShaperEffects::resized() {
    auto r = getLocalBounds();
    for (auto& row : rows_) row->setBounds(r.removeFromTop(ShaperEffectRow::kHeight));
}
