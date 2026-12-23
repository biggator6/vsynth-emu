// The SAMPLING page's recorder (PluginSampling.h, v721)
#include "PluginSampling.h"
#include "PluginAppFolder.h"
#include "PluginPlayedWave.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "XtFwWaveFile.h"
#include "XtFxControl.h"
#include <cmath>
#include <optional>

namespace {
const char* const kFolderKey = "samplingFolder";
const char* const kTypeKey = "samplingType";
const char* const kGainKey = "samplingPreGain";
const char* const kWaveName = "Resample";   // a kept wave's, after its number
// Ticks of the control thread (10 ms) from the chip having the routing's words to its fades having played: 0.2 s of them
// (xt_fx control's lead), and a tick over
constexpr int kFadeTicks = 21;

float timesOf(int dB) {
    return std::pow(10.0f, static_cast<float>(dB) / 20.0f);
}
}

PluginSampling::PluginSampling(VSynthEmuProcessor& p, XtSampling& sampler) : processor_(p), sampler_(sampler) {
    const auto settings = appSettings();
    type_ = juce::jlimit(0, kTypes - 1, settings->getIntValue(kTypeKey, 0));
    preGain_ = juce::jlimit(kLowestGain, kHighestGain, settings->getIntValue(kGainKey, 0));
    sampler_.setGain(timesOf(preGain_));
    const juce::String path = settings->getValue(kFolderKey);
    if (path.isNotEmpty()) folder_ = juce::File(path);
}

PluginSampling::~PluginSampling() {
    cancelPendingUpdate();
}

// ── The message thread ───────────────────────────────────────────────────────

PluginSampling::Phase PluginSampling::phase() {
    handleUpdateNowIfNeeded();   // a wave written since: loaded now, not a message later
    if (keeping_.load()) return Phase::keeping;
    const XtTake* take = sampler_.take();
    if (!take) return Phase::off;
    if (take->stopped()) {
        want(false);   // the chip's routing let go: nothing more is taken
        return Phase::done;
    }
    if (take->state.load(std::memory_order_acquire) != XtSampler::State::ready) return Phase::recording;
    return routed_.load() == wanted_.load().ask ? Phase::ready : Phase::arming;
}

void PluginSampling::want(bool routed) {
    Wanted w = wanted_.load();
    const Wanted asked { w.ask, static_cast<int8_t>(type_), static_cast<int8_t>(preGain_), routed };
    if (asked == w || (!routed && !w.on)) return;
    w = asked;
    ++w.ask;
    wanted_.store(w);
}

void PluginSampling::arm() {
    if (keeping_.load()) return;
    XtSampler::Setup setup;   // MANUAL, no Pre Trigger and no Count In: the triggers are a version of their own
    setup.type = type_;
    if (sampler_.arm(setup, static_cast<long>(kRate) * kMostSeconds + XtSampler::kSpare + XtSampler::kFrames))
        want(true);
}

void PluginSampling::start() {
    if (phase() == Phase::ready) sampler_.start();
}

void PluginSampling::cancel() {
    if (keeping_.load()) return;
    sampler_.letGo();
    want(false);
}

bool PluginSampling::started() {
    return phase() == Phase::recording;
}

void PluginSampling::setType(int type) {
    if (type == type_ || started()) return;
    type_ = juce::jlimit(0, kTypes - 1, type);
    keepSetting(kTypeKey, juce::String(type_));
    const Phase now = phase();
    if (now == Phase::arming || now == Phase::ready) arm();   // the take's channels are its Type's
}

void PluginSampling::setPreGain(int dB) {
    if (dB == preGain_ || started()) return;
    preGain_ = juce::jlimit(kLowestGain, kHighestGain, dB);
    keepSetting(kGainKey, juce::String(preGain_));
    sampler_.setGain(timesOf(preGain_));
    if (wanted_.load().on) want(true);
}

double PluginSampling::seconds() {
    const XtTake* take = sampler_.take();
    if (!take) return 0.0;
    const long frames = take->whole ? take->recorder.frames() : take->recorded.load(std::memory_order_relaxed);
    return static_cast<double>(frames) / kRate;
}

bool PluginSampling::playing() {
    const XtTake* take = sampler_.take();
    return take && take->playing.load(std::memory_order_relaxed);
}

// ── Kept ─────────────────────────────────────────────────────────────────────

juce::File PluginSampling::firstFolder() const {
    return folder_.isDirectory() ? folder_ : appDir();
}

bool PluginSampling::setFolder(const juce::File& f) {
    if (!f.isDirectory() || !f.hasWriteAccess()) return false;
    folder_ = f;
    keepSetting(kFolderKey, f.getFullPathName());
    return true;
}

// The take's samples copied for the encode pool, so nothing there hangs on the take; the wave as rom.2's writer writes
// it, as Save Wave…'s
bool PluginSampling::keep(int osc) {
    const juce::File into = folder();
    if (phase() != Phase::done || into == juce::File()) return false;
    const XtTake& take = *sampler_.take();
    const int channels = take.recorder.channels();
    const auto count = static_cast<std::ptrdiff_t>(take.recorder.frames() * channels);
    if (count == 0) return false;
    std::vector<int16_t> samples(take.samples.begin(), take.samples.begin() + count);
    sampler_.play(false);
    keeping_ = true;
    PluginWaveEdits::onPool(
        processor_, "Sampling: writing the wave",
        [this, samples = std::move(samples), channels, into, osc](const std::atomic<bool>&) -> juce::String {
            const auto refused = [this](const juce::String& why) {
                keeping_ = false;   // the take stays: OK again, in another folder, or Cancel
                return "Sampling: " + why;
            };
            const auto wav = pcm16Wav(samples, channels);
            std::vector<uint8_t> file;
            std::string why = "the take won't make a wave";
            if (!wav || !xtFwWaveFile(*wav, file, &why)) return refused(juce::String(why));
            const juce::File to = nextSlotFile(into, kWaveName, "wav");
            if (!into.isDirectory() || !to.replaceWithData(file.data(), file.size()))
                return refused("couldn't write in " + into.getFullPathName());
            {
                const juce::ScopedLock lock(keptLock_);
                kept_ = to;
                keptOsc_ = osc;
            }
            triggerAsyncUpdate();
            return "Sampling: Saved " + to.getFileName();
        });
    return true;
}

void PluginSampling::handleAsyncUpdate() {
    juce::File file;
    int osc = 0;
    {
        const juce::ScopedLock lock(keptLock_);
        std::swap(file, kept_);
        osc = keptOsc_;
    }
    keeping_ = false;
    if (file == juce::File()) return;
    cancel();
    processor_.loadFile(file, osc);
}

// ── The effects' control thread ──────────────────────────────────────────────

void PluginSampling::route(XtFxControl& c) {
    const Wanted w = wanted_.load();
    c.sample(w.on ? std::optional(XtFxSampling { w.type, w.preGain }) : std::nullopt);
    settle(w.ask, c.pending() || !c.drained());
}

// The copy's own DC is taken out from the take's arming, so it is given the chip's time to settle in
void PluginSampling::withoutChip() {
    settle(wanted_.load().ask, false);
}

void PluginSampling::settle(uint32_t ask, bool busy) {
    if (settling_ != ask || busy) {
        settling_ = ask;
        settled_ = 0;
        return;
    }
    if (settled_ < kFadeTicks) ++settled_;
    else routed_ = ask;
}
