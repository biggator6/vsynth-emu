// Compare: see PluginCompare.h (v739).
#include "PluginCompare.h"
#include "PluginKit.h"
#include "PluginProcessor.h"
#include "PluginProject.h"

using xtfile::fail;

namespace {
constexpr int kTickMs = 30;

// Every parameter and effect value of `from` onto `to`, so what a patch leaves as it is (the system's) is the same there
void setAs(const VSynthEmuProcessor& from, VSynthEmuProcessor& to) {
    const auto& its = from.getParameters();
    const auto& own = to.getParameters();
    for (int i = 0; i < its.size(); ++i) own[i]->setValueNotifyingHost(its[i]->getValue());
    for (const auto& [id, value] : from.fxValues())   // but a parameter's, which would stand over the saved patch's
        if (VSynthEmuProcessor::fxKnobOf(id) == nullptr) to.setFxParam(id, value);
}
} // namespace

PluginCompare::PluginCompare(VSynthEmuProcessor& p) : p_(p) { p_.addListener(this); }

PluginCompare::~PluginCompare() {
    stopTimer();
    p_.removeListener(this);
}

juce::File PluginCompare::saved() const {
    if (p_.mode() != PluginMode::vsynth) return {};
    const juce::String path = p_.apvts.state[modePatches(p_.mode()).browsedKey].toString();
    const juce::File file = path.isEmpty() ? juce::File() : juce::File(path);
    return file.existsAsFile() ? file : juce::File();
}

bool PluginCompare::start(std::string* why) {
    if (state_ != State::off) return true;
    const juce::File file = saved();
    if (!p_.hasRom()) return fail(why, "Compare needs the firmware image");
    if (file == juce::File()) return fail(why, "no saved patch to compare with");
    auto other = std::make_unique<VSynthEmuProcessor>(p_.mode());
    other->fxManualTicks();   // it plays nothing: no effects of its own
    setAs(p_, *other);
    if (const int kit = PluginKits::playing(p_); kit != 0) {
        const ProjectPatches from = projectOf(file, modePatches(p_.mode()).extension);
        if (!PluginKits::load(*other, from, kit, why)) return false;
    } else if (!other->loadPatch(file)) {
        return fail(why, other->getStatusText().toRawUTF8());
    }
    other_ = std::move(other);
    state_ = State::loading;
    touched_.store(false);
    startTimer(kTickMs);
    tick();
    return true;
}

void PluginCompare::stop() {
    if (state_ == State::off) return;
    stopTimer();
    state_ = State::off;
    other_.reset();
    p_.hearing().clear();
}

void PluginCompare::tick() {
    if (state_ == State::off) return;
    if (touched_.exchange(false)) return stop();
    if (state_ != State::loading || !PluginZonePanel::settled(*other_)) return;
    p_.hearing().put(heardOf(*other_));
    other_.reset();
    state_ = State::on;
}

PluginHeard PluginCompare::heardOf(VSynthEmuProcessor& other) const {
    PluginHeard h { other.currentControls(), PluginZonePanel::sent(other), {}, other.fxValues() };
    for (int k = 0; k < 2; ++k) h.waves[(size_t)k] = PluginZonePanel::taken(other, other.panelNumber(), k).encoded;
    return h;
}
