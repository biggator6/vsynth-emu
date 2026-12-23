// D's SAMPLING page (UiSamplingPage.h, v721)
#include "UiSamplingPage.h"
#include "UiLook.h"
#include <cmath>
#include <initializer_list>

namespace {
using Phase = PluginSampling::Phase;
constexpr int kButtonW = 76, kLineH = 22, kTimeW = 160, kMeterH = 44, kRowH = 26, kDial = 40;
constexpr int kNameW = 100, kChoiceW = 75, kChooseW = 80, kKnobW = 84;
constexpr int kFirstGroup = 1006;   // radio groups, after the WAVE page's 1005: the switches', then Load on's

// A set of phases, a bit each
template <class... P>
constexpr unsigned in(P... phases) {
    return ((1u << static_cast<unsigned>(phases)) | ...);
}

void preview(PluginSampling& s) {   // pressed again, a stop
    s.play(!s.playing());
}

// The buttons in SamplingPage::Button's order: each its name, the phases it can be pressed in, and what it does; OK is
// the page's own (it may ask for the folder first)
struct ButtonDef {
    const char* name;
    unsigned phases;
    void (*act)(PluginSampling&);
};
constexpr std::array<ButtonDef, SamplingPage::kButtons> kButtonDefs { {
    { "OK", in(Phase::done), nullptr },
    { "Cancel", in(Phase::arming, Phase::ready, Phase::waiting, Phase::recording, Phase::done),
      [](PluginSampling& s) { s.cancel(); } },
    { "Preview", in(Phase::done), preview },
    { "Stop", in(Phase::recording), [](PluginSampling& s) { s.stop(); } },
    { "Start", in(Phase::ready, Phase::waiting), [](PluginSampling& s) { s.start(); } },
    { "Arm", in(Phase::off, Phase::done), [](PluginSampling& s) { s.arm(); } },
} };

// What the page says in each phase, in Phase's order; ready and waiting say more by the settings
constexpr std::array<const char*, 7> kLines {
    "Arm, then Start: records what the plugin plays or its input, as the XT's SAMPLING screen does",
    "Arming: waiting for the host to run the audio",
    "Ready. ",
    "Waiting ",
    "Recording",
    "OK keeps it as a wave and loads it, Retry records again, Cancel lets it go",
    "Writing the wave",
};
constexpr std::array<const char*, 2> kReadyLines {   // by Input Source
    "Play something to set Pre Gain (the XT records MAIN well below full scale), then Start",
    "Play into the plugin's input to set Pre Gain, then Start",
};
constexpr std::array<const char*, 4> kWaitingLines {   // by Trigger Mode
    "",
    "for the host's transport, or a MIDI start; Start again records now",
    "for a level at the mark; Start again records now",
    "for a note; Start again records now",
};

// The switches' rows and the knobs, in SamplingPage's order: each its name and the setting it is
struct SwitchDef {
    const char* name;
    PluginSampling::Setting setting;
    std::initializer_list<const char*> choices;
};
const std::array<SwitchDef, SamplingPage::kSwitches> kSwitchDefs { {
    { "Input Source", PluginSampling::kSource, { "RESAMPL", "INPUT" } },
    { "Sampling Type", PluginSampling::kType, { "STEREO", "MIX", "L", "R" } },
    { "Trigger Mode", PluginSampling::kTrigger, { "MANUAL", "MIDI", "LEVEL", "NOTE" } },
} };

juce::String gainText(const PluginSampling&, int v) {
    return (v > 0 ? "+" : "") + juce::String(v) + " dB";
}
juce::String levelText(const PluginSampling& s, int v) {   // [MAN] p. 110: minus infinity to 0 dB
    if (v == 0) return "-inf dB";
    return s.knowsLevels() ? juce::String(s.decibels(v), 1) + " dB" : juce::String(v);
}
juce::String preTriggerText(const PluginSampling&, int v) {
    return juce::String(v * PluginSampling::kPreTriggerMs) + " ms";
}
struct DialDef {
    const char* name;
    PluginSampling::Setting setting;
    juce::String (*text)(const PluginSampling&, int);
};
constexpr std::array<DialDef, SamplingPage::kDials> kDialDefs { {
    { "Pre Gain", PluginSampling::kPreGain, gainText },
    { "Trigger Level", PluginSampling::kLevel, levelText },
    { "Pre Trigger", PluginSampling::kPreTrigger, preTriggerText },
} };

juce::String timeText(double seconds) {   // "0:07.4"
    const int tenths = static_cast<int>(std::floor(seconds * 10.0));
    return juce::String(tenths / 600) + ":" + juce::String(tenths / 10 % 60).paddedLeft('0', 2) + "." +
           juce::String(tenths % 10);
}

}

SamplingPage::SamplingPage(VSynthEmuProcessor& p) : processor_(p) {
    addAndMakeVisible(take_);
    addAndMakeVisible(settings_);
    makeButtons();
    Look::setTextLook(line_, Look::sans(11.0f), Look::label, juce::Justification::centredLeft);
    Look::setTextLook(time_, Look::mono(12.0f), Look::text, juce::Justification::centredRight);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &line_, &time_, &meter_ })
        take_.addAndMakeVisible(*c);
    makeSwitches();
    makeKnobs();
    makeNames();
    refresh();
}

void SamplingPage::makeButtons() {
    for (size_t b = 0; b < kButtons; ++b) {
        auto made = std::make_unique<juce::TextButton>(kButtonDefs[b].name);
        made->onClick = [this, act = kButtonDefs[b].act] {
            refusal_.clear();
            if (act) act(processor_.sampling());
            else keep();
            refresh();
        };
        buttons_[b] = &take_.toTitle(std::move(made), kButtonW);
    }
}

std::unique_ptr<Ui::Segmented> SamplingPage::made(const juce::StringArray& names, int group,
                                                  std::function<void(int)> chosen) {
    auto set = std::make_unique<Ui::Segmented>(names, group, Look::cards());
    for (juce::Component* b : set->getChildren()) b->getProperties().set(Look::editorsOwn, true);
    set->onChange = std::move(chosen);
    settings_.addAndMakeVisible(*set);
    return set;
}

void SamplingPage::makeSwitches() {
    int group = kFirstGroup;
    for (size_t i = 0; i < kSwitches; ++i) {
        juce::StringArray names;
        for (const char* choice : kSwitchDefs[i].choices) names.add(choice);
        const auto chosen = [this, setting = kSwitchDefs[i].setting](int to) {
            processor_.sampling().set(setting, to);
            refresh();
        };
        switches_[i] = made(names, group++, chosen);
    }
    oscs_ = made({ "OSC 1", "OSC 2" }, group, [this](int osc) { osc_ = osc; });
}

void SamplingPage::makeKnobs() {
    for (size_t i = 0; i < kDials; ++i) {
        const DialDef& def = kDialDefs[i];
        auto knob = std::make_unique<Knob>(def.name, kDial);
        juce::Slider& dial = knob->dial();
        const PluginSampling::Range& range = PluginSampling::range(def.setting);
        dial.getProperties().set(Look::editorsOwn, true);
        dial.setRange(range.least, range.most, 1.0);
        dial.setDoubleClickReturnValue(true, range.first);
        dial.textFromValueFunction = [this, text = def.text](double v) {
            return text(processor_.sampling(), juce::roundToInt(v));
        };
        dial.setValue(processor_.sampling().get(def.setting), juce::dontSendNotification);
        dial.onValueChange = [this, shown = knob.get(), setting = def.setting] {
            processor_.sampling().set(setting, juce::roundToInt(shown->dial().getValue()));
            shown->showValue();
        };
        knob->showValue();
        settings_.addAndMakeVisible(*knob);
        knobs_[i] = std::move(knob);
    }
}

void SamplingPage::makeNames() {
    for (size_t i = 0; i < names_.size(); ++i) {
        const char* const last = i == kSwitches ? "Load on" : "Keep in";
        const char* const name = i < kSwitches ? kSwitchDefs[i].name : last;
        Look::setTextLook(names_[i], Look::sans(11.0f, "Semibold"), Look::label, juce::Justification::centredLeft);
        names_[i].setText(name, juce::dontSendNotification);
        settings_.addAndMakeVisible(names_[i]);
    }
    Look::setTextLook(folder_, Look::sans(11.0f), Look::text, juce::Justification::centredLeft);
    settings_.addAndMakeVisible(folder_);
    choose_.onClick = [this] { chooseFolder(false); };
    settings_.addAndMakeVisible(choose_);
}

void SamplingPage::keep() {
    PluginSampling& s = processor_.sampling();
    if (s.folder().isDirectory()) s.keep(osc_);
    else chooseFolder(true);   // [d-32] asked the first time, or when the one chosen has gone
}

void SamplingPage::chooseFolder(bool thenKeep) {
    const juce::File first = processor_.sampling().firstFolder();
    chooser_ = std::make_unique<juce::FileChooser>("Keep recorded waves in", first);
    const auto answered = [this, thenKeep](const juce::FileChooser& c) { folderChosen(c.getResult(), thenKeep); };
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          answered);
}

void SamplingPage::folderChosen(const juce::File& f, bool thenKeep) {
    if (f == juce::File()) return;   // the picker closed with none
    PluginSampling& s = processor_.sampling();
    const bool taken = s.setFolder(f);
    refusal_ = taken ? juce::String() : f.getFileName() + " can't be written in";
    if (taken && thenKeep) s.keep(osc_);
    refresh();
}

juce::String SamplingPage::says(Phase now) const {
    if (refusal_.isNotEmpty()) return refusal_;
    if (!processor_.hasRom()) return "Sampling needs the V-Synth XT's firmware (ROM...)";
    const PluginSampling& s = processor_.sampling();
    const int source = s.get(PluginSampling::kSource);
    if (now == Phase::ready && source == PluginSampling::kInput && !processor_.hasInput())
        return "The host gives the plugin no input: route a sound into it, or choose RESAMPL";
    juce::String line = kLines[static_cast<size_t>(now)];
    if (now == Phase::ready) line += kReadyLines[static_cast<size_t>(source)];
    if (now == Phase::waiting) line += kWaitingLines[static_cast<size_t>(s.get(PluginSampling::kTrigger))];
    return line;
}

void SamplingPage::refresh() {
    PluginSampling& s = processor_.sampling();
    const Phase now = s.phase();
    const bool rom = processor_.hasRom();
    for (size_t b = 0; b < kButtons; ++b) buttons_[b]->setEnabled(rom && (kButtonDefs[b].phases & in(now)) != 0);
    buttons_[kArm]->setButtonText(now == Phase::done ? "Retry" : "Arm");
    buttons_[kPreview]->setToggleState(s.playing(), juce::dontSendNotification);
    Look::showText(line_, says(now), refusal_.isNotEmpty() || !rom ? Look::warning : Look::label);
    const juce::String most = timeText(PluginSampling::mostSeconds()).upToLastOccurrenceOf(".", false, false);
    time_.setText(timeText(s.seconds()) + " of " + most, juce::dontSendNotification);
    const bool listens = (in(Phase::arming, Phase::ready, Phase::waiting, Phase::recording) & in(now)) != 0;
    meter_.show({ s.meter(0), s.meter(1) }, listens);
    showSettings((in(Phase::waiting, Phase::recording, Phase::keeping) & in(now)) != 0);
    const juce::File folder = s.folder();
    const juce::String none = "Asked the first time a wave is kept";
    folder_.setText(folder == juce::File() ? none : folder.getFullPathName(), juce::dontSendNotification);
}

// The settings as they are, at rest while a take is under way; Trigger Level is LEVEL's alone, and marked on the bars
void SamplingPage::showSettings(bool rests) {
    PluginSampling& s = processor_.sampling();
    for (size_t i = 0; i < kSwitches; ++i) {
        switches_[i]->setEnabled(!rests);
        switches_[i]->setIndex(s.get(kSwitchDefs[i].setting));
    }
    const bool byLevel = s.get(PluginSampling::kTrigger) == static_cast<int>(XtSampler::Trigger::level);
    for (size_t i = 0; i < kDials; ++i) knobs_[i]->setEnabled(!rests && (i != kLevelDial || byLevel));
    const bool known = s.readLevels();
    if (known) knobs_[kLevelDial]->showValue();   // in decibels, once there is a ROM to read them from
    meter_.mark(byLevel && known ? std::optional(s.decibels(s.get(PluginSampling::kLevel))) : std::nullopt);
}

void SamplingPage::resized() {
    const auto bodyOf = [](Card& c) {
        return c.getLocalBounds().reduced(Card::kPad).withTrimmedTop(Card::kTitleH + Card::kGap);
    };
    auto r = getLocalBounds().reduced(Look::inset);
    take_.setBounds(r.removeFromTop(take_.heightFor(kLineH + Look::gap + kMeterH)));
    auto body = bodyOf(take_);
    auto line = body.removeFromTop(kLineH);
    time_.setBounds(line.removeFromRight(kTimeW));
    line_.setBounds(line);
    body.removeFromTop(Look::gap);
    meter_.setBounds(body);
    r.removeFromTop(Look::gap);
    settings_.setBounds(r.removeFromTop(settings_.heightFor(static_cast<int>(names_.size()) * (kRowH + Look::gap))));
    body = bodyOf(settings_);
    for (size_t i = kDials; i-- > 0;)
        knobs_[i]->setBounds(body.removeFromRight(kKnobW).withHeight(Knob::heightFor(kDial)));
    const auto row = [&body](juce::Label& name) {
        auto at = body.removeFromTop(kRowH);
        body.removeFromTop(Look::gap);
        name.setBounds(at.removeFromLeft(kNameW));
        return at;
    };
    for (size_t i = 0; i < kSwitches; ++i) {
        const int choices = static_cast<int>(kSwitchDefs[i].choices.size());
        switches_[i]->setBounds(row(names_[i]).removeFromLeft(choices * kChoiceW));
    }
    oscs_->setBounds(row(names_[kSwitches]).removeFromLeft(2 * kChoiceW));
    auto where = row(names_[kSwitches + 1]);
    choose_.setBounds(where.removeFromLeft(kChooseW));
    where.removeFromLeft(Look::gap);
    folder_.setBounds(where.withTrimmedRight(Look::gap));
}
