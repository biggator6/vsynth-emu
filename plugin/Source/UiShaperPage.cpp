// D's SHAPER page: see UiShaperPage.h (v743).
#include "UiShaperPage.h"
#include "PluginParamIds.h"
#include "PluginShaperIds.h"
#include "UiLook.h"
#include "UiShaperControls.h"
#include <initializer_list>

namespace {
constexpr int kGroupW = 180, kTemplateW = 200, kStepW = 28, kChooseW = 190, kLeftW = 664, kPadSwitchW = 48;
constexpr int kHeadW = 1020;   // the title line's choosers, after its name
constexpr const char* kHint = "Choose a group, then a template: it loads as a patch, with the controls the XT gives it";
constexpr const char* kPlaying = "Playing this template. SAVE keeps it as a patch of your own";
using Rows = std::vector<XtShaperControl>;

// What the OSCs' analog waves make of their PW and Fat, by which the XT names those knobs
std::array<int, 2> waveKindsOf(VSynthEmuProcessor& p) {
    std::array<int, 2> kinds {};
    for (size_t osc = 0; osc < kinds.size(); ++osc) {
        const auto now = [&](const juce::String& id) {
            return Controls::paramValue(p.apvts, Params::oscId(static_cast<int>(osc), id));
        };
        kinds[osc] = xtShaperWaveKind(now(Params::kAnaWave), now("anaSubOct"));
    }
    return kinds;
}

Rows pickedRows(const Rows& list, const std::array<int, kXtShaperControls>& picks) {
    Rows out;
    for (const int row : picks) out.push_back(list[static_cast<size_t>(row)]);
    return out;
}
} // namespace

ShaperPage::ShaperPage(VSynthEmuProcessor& p) : processor_(p) {
    for (Card* card : { &template_, &switchCard_, &knobCard_, &effectCard_, &padCard_ }) addAndMakeVisible(*card);
    head_ = &template_.toTitle(std::make_unique<juce::Component>(), kHeadW);
    Look::setTextLook(line_, Look::sans(11.0f), Look::label, juce::Justification::centredLeft);
    const std::initializer_list<juce::Component*> head { &groups_, &templates_, &previous_, &next_, &line_, &choose_ };
    for (juce::Component* c : head) {
        c->getProperties().set(Look::editorsOwn, true);
        head_->addAndMakeVisible(*c);
    }
    groups_.setTextWhenNothingSelected("Group");
    templates_.setTextWhenNothingSelected("Template");
    groups_.onChange = [this] { fillTemplates(groups_.getSelectedItemIndex()); };
    templates_.onChange = [this] { load({ groups_.getSelectedItemIndex(), templates_.getSelectedItemIndex() }); };
    previous_.onClick = [this] { step(-1); };
    next_.onClick = [this] { step(1); };
    choose_.onClick = [this] { chooseUpdate(); };
    pad_ = &padCard_.setBody(std::make_unique<ShaperPadView>(p));
    for (int pad = kXtShaperPads; pad-- > 0;) {
        auto made = std::make_unique<juce::TextButton>("XY" + juce::String(pad + 1));
        made->setClickingTogglesState(true);
        made->getProperties().set(Look::editorsOwn, true);
        made->onClick = [this, pad] { pad_->setOn(pad, padSwitch(pad).getToggleState()); };
        padSwitches_[static_cast<size_t>(pad)] = &padCard_.toTitle(std::move(made), kPadSwitchW);
    }
    refresh();
}

ShaperPage::~ShaperPage() = default;

// The update sought, while there is none; found, its groups listed and the effects' rows made
void ShaperPage::find() {
    std::string why;
    library_ = PluginShaper::library(&why);
    if (!library_) {
        if (why_.empty()) why_ = why;
        return;
    }
    why_.clear();
    groups_.clear(juce::dontSendNotification);
    int item = 1;
    for (const ShaperGroup& group : library_->groups) groups_.addItem(group.name, item++);
    effects_ = &effectCard_.setBody(std::make_unique<ShaperEffects>(processor_, library_));
    effectCard_.resized();
}

void ShaperPage::fillTemplates(int group) {
    templates_.clear(juce::dontSendNotification);
    if (!library_ || group < 0) return;
    int item = 1;
    for (const ShaperTemplate& t : library_->groups[static_cast<size_t>(group)].templates)
        templates_.addItem(t.name, item++);
}

void ShaperPage::load(ShaperPlace at) {
    if (at.index < 0) return;
    std::string why;
    why_ = PluginShaper::load(processor_, at, &why) ? std::string() : why;
    if (!why_.empty()) templates_.setSelectedItemIndex(-1, juce::dontSendNotification);
    refresh();
}

// The template before or after the one playing, through the groups; the first with none
void ShaperPage::step(int by) {
    if (!library_) return;
    const auto from = PluginShaper::playing(processor_);
    const int groups = static_cast<int>(library_->groups.size());
    const auto count = [this](int group) {
        return static_cast<int>(library_->groups[static_cast<size_t>(group)].templates.size());
    };
    ShaperPlace to = from.value_or(ShaperPlace {});
    if (from) to.index += by;
    if (to.index < 0 && to.group > 0) to.index = count(--to.group) - 1;
    else if (to.index >= count(to.group) && to.group + 1 < groups) to = { to.group + 1, 0 };
    if (to.index >= 0 && to.index < count(to.group)) load(to);
}

void ShaperPage::chooseUpdate() {
    constexpr int kFlags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    const juce::String title = "Choose the V-Synth XT's update, V-SynthXT.rom";
    chooser_ = std::make_unique<juce::FileChooser>(title, juce::File(), "*.rom");
    chooser_->launchAsync(kFlags, [this](const juce::FileChooser& c) { updateChosen(c.getResult()); });
}

void ShaperPage::updateChosen(const juce::File& update) {
    if (update == juce::File()) return;
    std::string why;
    why_ = PluginShaper::choose(update, &why) ? std::string() : update.getFileName().toStdString() + ": " + why;
    refresh();
}

// The eight switches, the eight knobs and the pads, made again for another template, or where an OSC's wave changes
// what a knob is called
void ShaperPage::showControls() {
    const auto setup = PluginShaper::setup(processor_);
    const std::array<int, 2> kinds = waveKindsOf(processor_);
    juce::String now = processor_.apvts.state.getProperty("shaperSetup").toString();
    for (const int kind : kinds) now << " " << kind;
    if (now == shownFor_) return;
    shownFor_ = now;
    knobs_ = switches_ = nullptr;
    ShaperKnobs knobs, switches;
    if (setup) {
        const XtShaperLists& lists = library_->lists;
        const Rows knobRows = pickedRows(lists.knobs, setup->knobs);
        const Rows switchRows = pickedRows(lists.switches, setup->switches);
        for (size_t i = 0; i < knobs.size(); ++i) {
            knobs[i] = shaperKnob(knobRows[i], xtShaperLabel(lists, setup->knobs[i], kinds));
            switches[i] = shaperKnob(switchRows[i], switchRows[i].label);
        }
        knobs_ = &knobCard_.setBody(shaperGrid(processor_, knobRows, knobs));
        switches_ = &switchCard_.setBody(shaperGrid(processor_, switchRows, switches));
    } else {
        for (Card* card : { &switchCard_, &knobCard_ }) card->setBody(std::make_unique<juce::Component>());
    }
    pad_->show(setup, knobs);
    for (int pad = 0; pad < kXtShaperPads; ++pad)
        padSwitch(pad).setToggleState(pad_->on(pad), juce::dontSendNotification);
    knobCard_.resized();
    switchCard_.resized();
}

void ShaperPage::showPlace() {
    const auto at = PluginShaper::playing(processor_);
    if (at == shown_) return;
    shown_ = at;
    if (at) {
        groups_.setSelectedItemIndex(at->group, juce::dontSendNotification);
        fillTemplates(at->group);
    }
    templates_.setSelectedItemIndex(at ? at->index : -1, juce::dontSendNotification);
}

void ShaperPage::refresh() {
    if (!library_) find();
    choose_.setVisible(library_ == nullptr && processor_.hasRom());
    for (juce::Component* c : std::initializer_list<juce::Component*> { &groups_, &templates_, &previous_, &next_ })
        c->setEnabled(library_ != nullptr);
    if (library_) {
        showPlace();
        showControls();
        effects_->refresh();
        for (int osc = 0; switches_ != nullptr && osc < static_cast<int>(std::size(kShaperWaveIds)); ++osc)
            if (auto* waves = dynamic_cast<ShaperWaves*>(switches_->control(shaperWaveKey(osc)))) waves->refresh();
        pad_->refresh();
    }
    const bool well = why_.empty();
    const juce::String words = shown_ ? kPlaying : kHint;
    Look::showText(line_, well ? words : juce::String(why_), well ? Look::label : Look::warning);
}

void ShaperPage::resized() {
    auto r = getLocalBounds().reduced(Look::inset);
    template_.setBounds(r.removeFromTop(2 * Card::kPad + Card::kTitleH));   // its title line alone
    auto head = head_->getLocalBounds();
    const auto place = [&head](juce::Component& c, int width) {
        c.setBounds(head.removeFromLeft(width));
        head.removeFromLeft(Look::gap);
    };
    place(groups_, kGroupW);
    place(templates_, kTemplateW);
    place(previous_, kStepW);
    place(next_, kStepW);
    if (library_ == nullptr) choose_.setBounds(head.removeFromRight(kChooseW));
    line_.setBounds(head.withTrimmedRight(Look::gap));
    r.removeFromTop(Look::gap);
    auto left = r.removeFromLeft(kLeftW);
    padCard_.setBounds(r.withTrimmedLeft(Look::gap));
    effectCard_.setBounds(left.removeFromBottom(effectCard_.heightFor(ShaperEffects::kHeight)));
    left.removeFromBottom(Look::gap);
    knobCard_.setBounds(left.removeFromBottom(knobCard_.heightFor(Knob::heightFor(ControlGrid::kDial))));
    left.removeFromBottom(Look::gap);
    switchCard_.setBounds(left);
}
