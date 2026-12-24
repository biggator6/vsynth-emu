// The SAMPLING page's recorder (PluginSampling.h, v721)
#include "PluginSampling.h"
#include "PluginAppFolder.h"
#include "PluginPlayedWave.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "XtEncoded.h"
#include "XtFwWaveFile.h"
#include "XtFxControl.h"
#include <cmath>
#include <optional>

namespace {
const char* const kFolderKey = "samplingFolder";
constexpr std::array<const char*, 2> kWaveNames { "Resample", "Input" };   // a kept wave's, after its number
// The settings in Setting's order: each its key in settings.xml, its range and what it is before it is set
struct SettingDef {
    const char* key;
    PluginSampling::Range range;
};
constexpr std::array<SettingDef, PluginSampling::kSettings> kSettingDefs { {
    { "samplingType", { 0, 3, 0 } },
    { "samplingPreGain", { -12, 36, 0 } },        // [FW] Pre Gain's descriptor (0x4fd)
    { "samplingSource", { 0, 1, 0 } },
    { "samplingTrigger", { 0, 3, 0 } },
    { "samplingLevel", { 0, 127, 63 } },          // [MAN] -12 dB, the first template's (p. 104)
    { "samplingPreTrigger", { 0, 100, 0 } },      // [MAN] 0 to 1000 ms (p. 110)
    { "samplingMetronome", { 0, 2, 0 } },         // OFF, the plugin's own (d-44): the XT's templates have REC
    { "samplingClickLevel", { 0, 127, 100 } },
    { "samplingCountIn", { 0, 2, 1 } },           // [MAN] 1MES, the first template's (p. 104)
    { "samplingBeats", { 1, 31, 4 } },            // [MAN] p. 111
    { "samplingBeatUnit", { 0, 4, 1 } },
} };
constexpr uint8_t kSequencerStart = 0xfa, kSequencerStop = 0xfc;   // MIDI's
// Ticks of the control thread (10 ms) from the chip having the routing's words to its fades having played: 0.2 s of them
// (xt_fx control's lead), and a tick over
constexpr int kFadeTicks = 21;

float timesOf(int dB) {
    return std::pow(10.0f, static_cast<float>(dB) / 20.0f);
}
}

PluginSampling::PluginSampling(VSynthEmuProcessor& p, XtSampling& sampler) : processor_(p), sampler_(sampler) {
    const auto settings = appSettings();
    for (size_t s = 0; s < kSettings; ++s) {
        const Range& r = kSettingDefs[s].range;
        settings_[s] = juce::jlimit(r.least, r.most, settings->getIntValue(kSettingDefs[s].key, r.first));
    }
    sampler_.setGain(timesOf(get(kPreGain)));
    sampler_.setClickLevel(get(kClickLevel));
    const juce::String path = settings->getValue(kFolderKey);
    if (path.isNotEmpty()) folder_ = juce::File(path);
}

PluginSampling::~PluginSampling() {
    cancelPendingUpdate();
}

const PluginSampling::Range& PluginSampling::range(Setting s) {
    return kSettingDefs[s].range;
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
    const XtSampler::State state = take->state.load(std::memory_order_acquire);
    if (state == XtSampler::State::waiting) return Phase::waiting;
    if (state == XtSampler::State::countIn) return Phase::counting;
    if (state != XtSampler::State::ready) return Phase::recording;
    return routed_.load() == wanted_.load().ask ? Phase::ready : Phase::arming;
}

void PluginSampling::want(bool routed, bool again) {
    Wanted w = wanted_.load();
    const auto type = static_cast<int8_t>(get(kType)), preGain = static_cast<int8_t>(get(kPreGain));
    const Wanted asked { w.ask, type, preGain, routed, get(kSource) == kInput };
    if (!again && (asked == w || (!routed && !w.on))) return;
    w = asked;
    ++w.ask;
    wanted_.store(w);
}

void PluginSampling::arm() {
    if (keeping_.load()) return;
    XtSampler::Setup setup;
    setup.type = get(kType);
    setup.trigger = static_cast<XtSampler::Trigger>(get(kTrigger));
    if (readLevels()) setup.threshold = levels_.threshold(get(kLevel));
    setup.preTrigger = get(kPreTrigger);
    setup.countIn = get(kMetronome) == 0 ? 0 : get(kCountIn);   // [FW 0x894a7864] none with the metronome OFF
    const long room = XtSampler::ringFrames(setup.preTrigger) + XtSampler::kSpare;
    if (sampler_.arm(setup, static_cast<long>(kRate) * kMostSeconds + room, get(kSource) == kInput, click()))
        want(true, true);   // the wait is the take's, whose own DC settles in it, though the chip is routed already
}

XtTake::Click PluginSampling::click() {
    XtTake::Click made;
    made.setup.type = static_cast<XtMetronome::Type>(get(kMetronome));
    made.setup.beats = static_cast<uint8_t>(get(kBeats));
    made.setup.unit = static_cast<uint8_t>(get(kUnit));
    const bool unread = get(kMetronome) != 0 && !sound_;
    const std::vector<std::string> images = unread ? xtSynthRomPaths() : std::vector<std::string>();
    if (!images.empty()) sound_ = XtMetronomeSound::load(images.front());
    made.sound = sound_;
    return made;
}

bool PluginSampling::readLevels() {
    const std::vector<std::string> images = levels_.loaded() ? std::vector<std::string>() : xtSynthRomPaths();
    if (!images.empty()) levels_.load(images.front());
    return levels_.loaded();
}

void PluginSampling::start() {
    const Phase now = phase();
    if (now >= Phase::ready && now <= Phase::counting) sampler_.start();
}

void PluginSampling::cancel() {
    if (keeping_.load()) return;
    sampler_.letGo();
    want(false);
}

bool PluginSampling::started() {
    const Phase now = phase();
    return now >= Phase::waiting && now <= Phase::recording;
}

void PluginSampling::set(Setting s, int value) {
    const SettingDef& def = kSettingDefs[s];
    const int to = juce::jlimit(def.range.least, def.range.most, value);
    if (to == settings_[s] || started()) return;
    settings_[s] = to;
    keepSetting(def.key, juce::String(to));
    if (s == kPreGain) {
        sampler_.setGain(timesOf(to));
        if (wanted_.load().on) want(true);
        return;
    }
    if (s == kClickLevel) {
        sampler_.setClickLevel(to);
        return;
    }
    const Phase now = phase();
    if (now == Phase::arming || now == Phase::ready) arm();   // the set-up again, as the XT's screen runs it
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
    const bool input = take.input;
    sampler_.play(false);
    keeping_ = true;
    PluginWaveEdits::onPool(
        processor_, "Sampling: writing the wave",
        [this, samples = std::move(samples), channels, into, osc, input](const std::atomic<bool>&) -> juce::String {
            const auto refused = [this](const juce::String& why) {
                keeping_ = false;   // the take stays: OK again, in another folder, or Cancel
                return "Sampling: " + why;
            };
            const auto wav = pcm16Wav(samples, channels);
            std::vector<uint8_t> file;
            std::string why = "the take won't make a wave";
            if (!wav || !xtFwWaveFile(*wav, file, &why)) return refused(juce::String(why));
            const juce::File to = nextSlotFile(into, kWaveNames[input ? 1 : 0], "wav");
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

// ── The audio thread ─────────────────────────────────────────────────────────

void PluginSampling::heard(const juce::MidiMessage& m) {
    if (m.getRawDataSize() == 0 || (m.isNoteOnOrOff() && !m.isNoteOn())) return;   // a note-on of velocity 0 is an off
    sampler_.message(m.getRawData()[0]);
}

void PluginSampling::transport(bool moving, bool rendering) {
    sampler_.setRendering(rendering);
    if (moving != moving_) sampler_.message(moving ? kSequencerStart : kSequencerStop);
    moving_ = moving;
}

// ── The effects' control thread ──────────────────────────────────────────────

void PluginSampling::route(XtFxControl& c) {
    const Wanted w = wanted_.load();
    c.sample(w.on ? std::optional(XtFxSampling { w.type, w.preGain, w.input }) : std::nullopt);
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
