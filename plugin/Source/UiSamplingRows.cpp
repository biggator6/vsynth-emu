// A SAMPLING page card's body (UiSamplingRows.h, v723)
#include "UiSamplingRows.h"
#include "UiLook.h"
#include <algorithm>

namespace {
constexpr int kRowH = 26, kNameW = 100, kDial = 40, kKnobW = 84;

// Where setting `s` is in its card's table
template <class Def>
size_t settingsRow(std::span<const Def> defs, PluginSampling::Setting s) {
    const auto at = std::ranges::find(defs, s, &Def::setting);
    jassert(at != defs.end());
    return static_cast<size_t>(at - defs.begin());
}

template <class Def>
bool hasEffect(const Def& def, const PluginSampling& s) {
    return def.live == nullptr || def.live(s);
}
}

SamplingRows::SamplingRows(PluginSampling& s, std::span<const SwitchDef> switches, std::span<const DialDef> dials,
                           int group, const std::function<void()>& changed)
    : sampling_(s), switchDefs_(switches), dialDefs_(dials) {
    for (const SwitchDef& def : switches) {
        juce::StringArray names;
        for (const char* choice : def.choices) names.add(choice);
        auto made = switchOf(names, group++, [this, setting = def.setting, changed](int to) {
            sampling_.set(setting, to);
            changed();
        });
        switches_.push_back(made.get());
        addRow(def.name, std::move(made), widthOf(names.size()));
    }
    for (const DialDef& def : dials) {
        knobs_.push_back(knobOf(def));
        addAndMakeVisible(*knobs_.back());
    }
}

std::unique_ptr<Ui::Segmented> SamplingRows::switchOf(const juce::StringArray& names, int group,
                                                      std::function<void(int)> chosen) {
    auto set = std::make_unique<Ui::Segmented>(names, group, Look::cards());
    for (juce::Component* b : set->getChildren()) b->getProperties().set(Look::editorsOwn, true);
    set->onChange = std::move(chosen);
    return set;
}

std::unique_ptr<Knob> SamplingRows::knobOf(const DialDef& def) {
    auto knob = std::make_unique<Knob>(def.name, kDial);
    juce::Slider& dial = knob->dial();
    const PluginSampling::Range& range = PluginSampling::range(def.setting);
    dial.getProperties().set(Look::editorsOwn, true);
    dial.setRange(range.least, range.most, 1.0);
    dial.setDoubleClickReturnValue(true, range.first);
    dial.textFromValueFunction = [this, text = def.text](double v) { return text(sampling_, juce::roundToInt(v)); };
    dial.setValue(sampling_.get(def.setting), juce::dontSendNotification);
    dial.onValueChange = [this, shown = knob.get(), setting = def.setting] {
        sampling_.set(setting, juce::roundToInt(shown->dial().getValue()));
        shown->showValue();
    };
    knob->showValue();
    return knob;
}

void SamplingRows::addRow(const char* name, std::unique_ptr<juce::Component> c, int width) {
    auto label = std::make_unique<juce::Label>();
    Look::setTextLook(*label, Look::sans(11.0f, "Semibold"), Look::label, juce::Justification::centredLeft);
    label->setText(name, juce::dontSendNotification);
    addAndMakeVisible(*label);
    addAndMakeVisible(*c);
    rows_.push_back({ std::move(label), std::move(c), width });
}

int SamplingRows::height() const {
    return static_cast<int>(rows_.size()) * (kRowH + Look::gap);
}

Ui::Segmented& SamplingRows::choice(Setting s) {
    return *switches_[settingsRow(switchDefs_, s)];
}

juce::Slider& SamplingRows::dial(Setting s) {
    return knobs_[settingsRow(dialDefs_, s)]->dial();
}

void SamplingRows::show(bool rests) {
    for (size_t i = 0; i < switches_.size(); ++i) {
        switches_[i]->setEnabled(!rests && hasEffect(switchDefs_[i], sampling_));
        switches_[i]->setIndex(sampling_.get(switchDefs_[i].setting));
    }
    bool moved = false;
    for (size_t i = 0; i < knobs_.size(); ++i) {
        Knob& knob = *knobs_[i];
        const bool live = hasEffect(dialDefs_[i], sampling_), shown = live || !dialDefs_[i].hides;
        moved = moved || shown != knob.isVisible();
        knob.setVisible(shown);
        knob.setEnabled(!rests && live);
        knob.dial().setValue(sampling_.get(dialDefs_[i].setting), juce::dontSendNotification);   // another template's
        knob.showValue();   // Trigger Level's in decibels, once there is a ROM to read them from
    }
    if (moved) resized();
}

void SamplingRows::resized() {
    auto r = getLocalBounds();
    for (size_t i = knobs_.size(); i-- > 0;)
        if (knobs_[i]->isVisible()) knobs_[i]->setBounds(r.removeFromRight(kKnobW).withHeight(Knob::heightFor(kDial)));
    for (Row& row : rows_) {
        auto at = r.removeFromTop(kRowH);
        r.removeFromTop(Look::gap);
        row.name->setBounds(at.removeFromLeft(kNameW));
        row.body->setBounds(at.removeFromLeft(row.width));
    }
}
