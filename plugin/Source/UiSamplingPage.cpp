// D's SAMPLING page (UiSamplingPage.h, v721)
#include "UiSamplingPage.h"
#include "UiLook.h"
#include <algorithm>
#include <cmath>

namespace {
using Phase = PluginSampling::Phase;
constexpr int kButtonW = 76, kLineH = 22, kTimeW = 160, kMeterH = 44, kRowH = 26, kDial = 40;
constexpr int kNameW = 100, kTypesW = 280, kOscsW = 150, kChooseW = 80, kGainW = 80;
constexpr int kTypesGroup = 1006, kOscsGroup = 1007;   // radio groups, after the WAVE page's 1005
constexpr int kDbW = 64, kBarGap = 6;
constexpr float kFloorDb = -60.0f;   // the bars' left end
constexpr float kFall = 0.7f;        // a level's share kept from one read to the next
constexpr float kFull = 0.999f;      // a level that has met the word's end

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
    { "Cancel", in(Phase::arming, Phase::ready, Phase::recording, Phase::done),
      [](PluginSampling& s) { s.cancel(); } },
    { "Preview", in(Phase::done), preview },
    { "Stop", in(Phase::recording), [](PluginSampling& s) { s.stop(); } },
    { "Start", in(Phase::ready), [](PluginSampling& s) { s.start(); } },
    { "Arm", in(Phase::off, Phase::done), [](PluginSampling& s) { s.arm(); } },
} };

// What the page says in each phase, in Phase's order
constexpr std::array<const char*, 6> kLines {
    "Arm, then Start: records what the plugin plays, its effects included, as the XT's RESAMPL does",
    "Arming: waiting for the host to run the audio",
    "Ready. Play something to set Pre Gain (the XT records MAIN well below full scale), then Start",
    "Recording",
    "OK keeps it as a wave and loads it, Retry records again, Cancel lets it go",
    "Writing the wave",
};

float meterDb(float level) {
    return juce::Decibels::gainToDecibels(level, kFloorDb);
}

juce::String timeText(double seconds) {   // "0:07.4"
    const int tenths = static_cast<int>(std::floor(seconds * 10.0));
    return juce::String(tenths / 600) + ":" + juce::String(tenths / 10 % 60).paddedLeft('0', 2) + "." +
           juce::String(tenths % 10);
}

juce::String gainText(double v) {
    return (v > 0.0 ? "+" : "") + juce::String(juce::roundToInt(v)) + " dB";
}
}

void SamplingMeter::show(const std::array<float, XtTake::kMeters>& now, bool live) {
    std::array<float, XtTake::kMeters> next {};
    for (size_t side = 0; live && side < now.size(); ++side) next[side] = std::max(now[side], levels_[side] * kFall);
    if (next == levels_) return;
    levels_ = next;
    repaint();
}

void SamplingMeter::paint(juce::Graphics& g) {
    auto r = getLocalBounds();
    const int h = (r.getHeight() - kBarGap) / XtTake::kMeters;
    const Ui::TextStyle style { Look::mono(11.0f), Look::label, juce::Justification::centredRight };
    for (const float level : levels_) {
        auto row = r.removeFromTop(h);
        r.removeFromTop(kBarGap);
        const float db = meterDb(level);
        const juce::String text = db <= kFloorDb ? juce::String("-") : juce::String(db, 1) + " dB";
        Ui::drawText(g, text, row.removeFromRight(kDbW), style);
        const auto bar = row.toFloat();
        Ui::fillRounded(g, bar, Look::field, 3.0f);
        const float share = std::min(1.0f, 1.0f - db / kFloorDb);
        Ui::fillRounded(g, bar.withWidth(bar.getWidth() * share), level >= kFull ? Look::warning : Look::accent, 3.0f);
    }
}

SamplingPage::SamplingPage(VSynthEmuProcessor& p) : processor_(p), gain_("Pre Gain", kDial) {
    addAndMakeVisible(take_);
    addAndMakeVisible(settings_);
    makeButtons();
    Look::setTextLook(line_, Look::sans(11.0f), Look::label, juce::Justification::centredLeft);
    Look::setTextLook(time_, Look::mono(12.0f), Look::text, juce::Justification::centredRight);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &line_, &time_, &meter_ })
        take_.addAndMakeVisible(*c);
    makeSwitches();
    makeGain();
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

void SamplingPage::makeSwitches() {
    const auto made = [this](const juce::StringArray& names, int group, std::function<void(int)> chosen) {
        auto set = std::make_unique<Ui::Segmented>(names, group, Look::cards());
        for (juce::Component* b : set->getChildren()) b->getProperties().set(Look::editorsOwn, true);
        set->onChange = std::move(chosen);
        settings_.addAndMakeVisible(*set);
        return set;
    };
    const auto setType = [this](int type) { processor_.sampling().setType(type); };
    types_ = made({ "STEREO", "MIX", "L", "R" }, kTypesGroup, setType);
    oscs_ = made({ "OSC 1", "OSC 2" }, kOscsGroup, [this](int osc) { osc_ = osc; });
}

void SamplingPage::makeGain() {
    juce::Slider& dial = gain_.dial();
    dial.getProperties().set(Look::editorsOwn, true);
    dial.setRange(PluginSampling::kLowestGain, PluginSampling::kHighestGain, 1.0);
    dial.setDoubleClickReturnValue(true, 0.0);
    dial.textFromValueFunction = gainText;
    dial.setValue(processor_.sampling().preGain(), juce::dontSendNotification);
    dial.onValueChange = [this] {
        processor_.sampling().setPreGain(juce::roundToInt(gain_.dial().getValue()));
        gain_.showValue();
    };
    gain_.showValue();
    settings_.addAndMakeVisible(gain_);
}

void SamplingPage::makeNames() {
    const std::array<std::pair<juce::Label*, const char*>, 3> names {
        { { &typeName_, "Sampling Type" }, { &oscName_, "Load on" }, { &folderName_, "Keep in" } }
    };
    for (const auto& [label, name] : names) {
        Look::setTextLook(*label, Look::sans(11.0f, "Semibold"), Look::label, juce::Justification::centredLeft);
        label->setText(name, juce::dontSendNotification);
        settings_.addAndMakeVisible(*label);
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
    return kLines[static_cast<size_t>(now)];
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
    const bool listens = (in(Phase::arming, Phase::ready, Phase::recording) & in(now)) != 0;
    meter_.show({ s.meter(0), s.meter(1) }, listens);
    const bool rests = now == Phase::recording || now == Phase::keeping;
    types_->setEnabled(!rests);
    gain_.setEnabled(!rests);
    types_->setIndex(s.type());
    const juce::File folder = s.folder();
    const juce::String none = "Asked the first time a wave is kept";
    folder_.setText(folder == juce::File() ? none : folder.getFullPathName(), juce::dontSendNotification);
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
    settings_.setBounds(r.removeFromTop(settings_.heightFor(3 * (kRowH + Look::gap))));
    body = bodyOf(settings_);
    gain_.setBounds(body.removeFromRight(kGainW).withHeight(Knob::heightFor(kDial)));
    const auto row = [&body](juce::Label& name) {
        auto at = body.removeFromTop(kRowH);
        body.removeFromTop(Look::gap);
        name.setBounds(at.removeFromLeft(kNameW));
        return at;
    };
    types_->setBounds(row(typeName_).removeFromLeft(kTypesW));
    oscs_->setBounds(row(oscName_).removeFromLeft(kOscsW));
    auto where = row(folderName_);
    choose_.setBounds(where.removeFromLeft(kChooseW));
    where.removeFromLeft(Look::gap);
    folder_.setBounds(where.withTrimmedRight(Look::gap));
}
