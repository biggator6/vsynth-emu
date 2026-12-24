// D's SAMPLING page (UiSamplingPage.h, v721)
#include "UiSamplingPage.h"
#include "UiLook.h"
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace {
using Phase = PluginSampling::Phase;
constexpr int kButtonW = 76, kLineH = 22, kTimeW = 160, kMeterH = 44, kChooseW = 80;
constexpr int kKeepNameW = 60, kKeepW = 1040, kOscs = 2;
constexpr int kFirstGroup = 1006;   // radio groups, after the WAVE page's 1005: the cards' switches', then Load on's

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
    { "Cancel", in(Phase::arming, Phase::ready, Phase::waiting, Phase::counting, Phase::recording,
                    Phase::done),
      [](PluginSampling& s) { s.cancel(); } },
    { "Preview", in(Phase::done), preview },
    { "Stop", in(Phase::recording), [](PluginSampling& s) { s.stop(); } },
    { "Start", in(Phase::ready, Phase::waiting, Phase::counting), [](PluginSampling& s) { s.start(); } },
    { "Arm", in(Phase::off, Phase::done), [](PluginSampling& s) { s.arm(); } },
} };

// What the page says in each phase, in Phase's order; ready and waiting say more by the settings
constexpr std::array<const char*, 8> kLines {
    "Arm, then Start: records what the plugin plays or its input, as the XT's SAMPLING screen does",
    "Arming: waiting for the host to run the audio",
    "Ready. ",
    "Waiting ",
    "Counting in; Start again records now",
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

juce::String timeText(double seconds) {   // "0:07.4"
    const int tenths = static_cast<int>(std::floor(seconds * 10.0));
    return juce::String(tenths / 600) + ":" + juce::String(tenths / 10 % 60).paddedLeft('0', 2) + "." +
           juce::String(tenths % 10);
}

// Where a kept wave goes: the OSC it loads on, then the folder's button and its path
struct KeepRow : juce::Component {
    KeepRow(std::unique_ptr<Ui::Segmented> osc, juce::Label& path, juce::Button& choose)
        : osc_(std::move(osc)), path_(path), choose_(choose) {
        Look::setTextLook(name_, Look::sans(11.0f, "Semibold"), Look::label, juce::Justification::centredLeft);
        name_.setText("Keep in", juce::dontSendNotification);
        for (juce::Component* c : std::initializer_list<juce::Component*> { osc_.get(), &name_, &path_, &choose_ })
            addAndMakeVisible(*c);
    }
    void resized() override {
        auto r = getLocalBounds();
        osc_->setBounds(r.removeFromLeft(SamplingRows::widthOf(kOscs)));
        r.removeFromLeft(2 * Look::gap);
        name_.setBounds(r.removeFromLeft(kKeepNameW));
        choose_.setBounds(r.removeFromLeft(kChooseW));
        path_.setBounds(r.withTrimmedLeft(Look::gap));
    }
    std::unique_ptr<Ui::Segmented> osc_;
    juce::Label name_;
    juce::Label& path_;
    juce::Button& choose_;
};
}

SamplingPage::SamplingPage(VSynthEmuProcessor& p) : processor_(p) {
    addAndMakeVisible(take_);
    makeButtons();
    Look::setTextLook(line_, Look::sans(11.0f), Look::label, juce::Justification::centredLeft);
    Look::setTextLook(time_, Look::mono(12.0f), Look::text, juce::Justification::centredRight);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &line_, &time_, &meter_ })
        take_.addAndMakeVisible(*c);
    makeCards();
    refresh();
}

void SamplingPage::makeButtons() {
    for (size_t b = 0; b < kButtons; ++b) {
        auto made = std::make_unique<juce::TextButton>(kButtonDefs[b].name);
        made->onClick = [this, act = kButtonDefs[b].act] {
            note({}, false);
            if (act) act(processor_.sampling());
            else keep();
            refresh();
        };
        buttons_[b] = &take_.toTitle(std::move(made), kButtonW);
    }
}

void SamplingPage::makeCards() {
    const auto changed = [this] { refresh(); };
    PluginSampling& s = processor_.sampling();
    int group = kFirstGroup;
    for (size_t i = 0; i < cards_.size(); ++i) {
        const SamplingCard& def = samplingCards()[i];
        cards_[i] = std::make_unique<Card>(def.title);
        addAndMakeVisible(*cards_[i]);
        rows_[i] = &cards_[i]->setBody(std::make_unique<SamplingRows>(s, def.switches, def.dials, group, changed));
        group += static_cast<int>(def.switches.size());
    }
    auto osc = SamplingRows::switchOf({ "OSC 1", "OSC 2" }, group, [this](int to) { osc_ = to; });
    auto keeps = std::make_unique<KeepRow>(std::move(osc), folder_, choose_);
    rowsOf(PluginSampling::kSource).addRow("Load on", std::move(keeps), kKeepW);
    const auto said = [this](const juce::String& line, bool refused) {
        note(line, refused);
        refresh();
    };
    templates_ = &cards_.front()->toTitle(std::make_unique<SamplingTemplateBar>(processor_, group + 1, said),
                                          SamplingTemplateBar::width());
    Look::setTextLook(folder_, Look::sans(11.0f), Look::text, juce::Justification::centredLeft);
    choose_.onClick = [this] { chooseFolder(false); };
}

// The last card whose first setting isn't past it
SamplingRows& SamplingPage::rowsOf(PluginSampling::Setting s) {
    const auto after = std::ranges::upper_bound(samplingCards(), s, {}, &SamplingCard::first);
    return *rows_[static_cast<size_t>(after - samplingCards().begin()) - 1];
}

void SamplingPage::note(const juce::String& line, bool refused) {
    note_ = line;
    refused_ = refused;
    notedIn_ = processor_.sampling().phase();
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
    note(taken ? juce::String() : f.getFileName() + " can't be written in", !taken);
    if (taken && thenKeep) s.keep(osc_);
    refresh();
}

juce::String SamplingPage::says(Phase now) const {
    if (note_.isNotEmpty()) return note_;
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
    if (now != notedIn_) note({}, false);
    for (size_t b = 0; b < kButtons; ++b) buttons_[b]->setEnabled(rom && (kButtonDefs[b].phases & in(now)) != 0);
    buttons_[kArm]->setButtonText(now == Phase::done ? "Retry" : "Arm");
    buttons_[kPreview]->setToggleState(s.playing(), juce::dontSendNotification);
    Look::showText(line_, says(now), refused_ || !rom ? Look::warning : Look::label);
    const juce::String most = timeText(PluginSampling::mostSeconds()).upToLastOccurrenceOf(".", false, false);
    time_.setText(timeText(s.seconds()) + " of " + most, juce::dontSendNotification);
    const bool listens = (in(Phase::arming, Phase::ready, Phase::waiting, Phase::counting, Phase::recording) & in(now)) != 0;
    meter_.show({ s.meter(0), s.meter(1) }, listens);
    showSettings((in(Phase::waiting, Phase::counting, Phase::recording, Phase::keeping) & in(now)) != 0);
    const juce::File folder = s.folder();
    const juce::String none = "Asked the first time a wave is kept";
    folder_.setText(folder == juce::File() ? none : folder.getFullPathName(), juce::dontSendNotification);
}

// The settings as they are, at rest while a take is under way; LEVEL's marked on the bars
void SamplingPage::showSettings(bool rests) {
    PluginSampling& s = processor_.sampling();
    const bool known = s.readLevels();
    templates_->show(rests);
    for (SamplingRows* rows : rows_) rows->show(rests);
    const bool byLevel = s.get(PluginSampling::kTrigger) == static_cast<int>(XtSampler::Trigger::level);
    meter_.mark(byLevel && known ? std::optional(s.decibels(s.get(PluginSampling::kLevel))) : std::nullopt);
}

void SamplingPage::resized() {
    auto r = getLocalBounds().reduced(Look::inset);
    take_.setBounds(r.removeFromTop(take_.heightFor(kLineH + Look::gap + kMeterH)));
    auto body = take_.getLocalBounds().reduced(Card::kPad).withTrimmedTop(Card::kTitleH + Card::kGap);
    auto line = body.removeFromTop(kLineH);
    time_.setBounds(line.removeFromRight(kTimeW));
    line_.setBounds(line);
    body.removeFromTop(Look::gap);
    meter_.setBounds(body);
    for (size_t i = 0; i < cards_.size(); ++i) {
        r.removeFromTop(Look::gap);
        cards_[i]->setBounds(r.removeFromTop(cards_[i]->heightFor(rows_[i]->height())));
    }
}
