// The SAMPLING page's recorder (PluginSampling.h, v721)
#include "PluginSampling.h"
#include "PluginAppFolder.h"
#include "PluginPlayedWave.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "XtEncoded.h"
#include "XtFwWaveFile.h"

namespace {
const char* const kFolderKey = "samplingFolder";
constexpr std::array<const char*, 2> kWaveNames { "Resample", "Input" };   // a kept wave's, after its number
constexpr uint8_t kSequencerStart = 0xfa, kSequencerStop = 0xfc;   // MIDI's
}

PluginSampling::PluginSampling(VSynthEmuProcessor& p, XtSampling& sampler)
    : processor_(p), sampler_(sampler), templates_(firstTemplate()) {
    setAll();
    const juce::String path = appSettings()->getValue(kFolderKey);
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
    const XtSampler::State state = take->state.load(std::memory_order_acquire);
    if (state == XtSampler::State::waiting) return Phase::waiting;
    if (state == XtSampler::State::countIn) return Phase::counting;
    if (state != XtSampler::State::ready) return Phase::recording;
    return routed_.load() == wanted().ask ? Phase::ready : Phase::arming;
}

void PluginSampling::arm() {
    if (keeping_.load()) return;
    readTemplates();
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
    made.sound = get(kMetronome) != 0 ? metronomeSound() : sound_;
    return made;
}

std::shared_ptr<const XtMetronomeSound> PluginSampling::metronomeSound() {
    const std::vector<std::string> images = sound_ ? std::vector<std::string>() : xtSynthRomPaths();
    if (!images.empty()) sound_ = XtMetronomeSound::load(images.front());
    return sound_;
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
