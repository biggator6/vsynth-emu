// The VC-2 mode's audio on the processor: see PluginVc2Play.h (v455).  Checked by VSynthEmuVc2PlayTest.
#include "PluginVc2Play.h"
#include "PluginParamIds.h"
#include "Vc2ChordSettings.h"
#include "XtEncoded.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <thread>
#include <utility>

namespace {
constexpr uint8_t kChannelFirst = 0x80, kSystemFirst = 0xf0, kClassBits = 0xf0;   // [FW] MIDI's status bytes
constexpr uint8_t kControlClass = 0xb0, kNoteOff = 0x80, kNoteOn = 0x90;   // [FW] a control change's, a note's
constexpr int kChordIds[] = { kVc2ChordSwitch, kVc2ChordHold, kVc2ChordGrid };   // v809

// The parameters of `params` that moved since `last` (each of them on a `base` pass), each written into the kept copy
// (`put`) unless it holds the value already (`holds`); true when one was written
template <class P, class Holds, class Put>
bool keepMoved(const std::vector<P>& params, std::vector<int>& last, bool base, Holds holds, Put put) {
    bool moved = false;
    for (size_t i = 0; i < params.size(); ++i) {
        const P& p = params[i];
        const int v = (int)std::lround(p.value->load());
        if (!base && v == last[i]) continue;
        last[i] = v;
        if (holds(p, v)) continue;
        put(p, v);
        moved = true;
    }
    return moved;
}
} // namespace

PluginVc2Play::PluginVc2Play(juce::AudioProcessorValueTreeState& apvts, PluginVc2Patch& patch, PluginMode mode)
    : patch_(patch), vc2_(mode == PluginMode::vc2) {
    for (const Vc2HostParam& h : vc2HostParams()) {
        juce::RangedAudioParameter* r = apvts.getParameter(h.paramId);
        Vc2SystemArea area {};
        if (r == nullptr) continue;
        if (h.id < kVc2FirstStored) {   // the system's, which no store holds: v457, the system's areas those the part reads
            const bool told = std::ranges::find(kChordIds, h.id) == std::end(kChordIds);
            std::atomic<float>* const value = apvts.getRawParameterValue(h.paramId);
            if (vc2SystemAreaOf(h.id, area)) system_.push_back({ &h, value, area, told });
            continue;
        }
        const int def = (int)std::lround(r->convertFrom0to1(r->getDefaultValue()));
        const auto kind = vc2EditKind(h.id);
        jassert(kind.has_value());   // every parameter of a patch lies in a block of the store
        if (!kind) continue;
        params_.push_back({ &h, apvts.getRawParameterValue(h.paramId), def, (size_t)(*kind - kVc2FirstEditKind) });
    }
    keeper_.last.assign(params_.size(), 0);
    keeper_.systemLast.assign(system_.size(), 0);
    fxOn_ = apvts.getRawParameterValue(Params::kFxOn);
}

void PluginVc2Play::prepare(double hostRate, int maxBlock) {
    const std::lock_guard<std::mutex> hold(controlLock_);
    rate_ = hostRate;
    scratch_.assign((size_t)std::max(maxBlock, 1), 0.0f);
    if (owned_) owned_->prepare(hostRate);
}

void PluginVc2Play::tick() {
    const std::lock_guard<std::mutex> hold(controlLock_);
    if (!vc2_ || !xtSynthVc2RomReady() || !xtSynthRomReady()) return;   // the part's ports read rom.2's too
    keepStore();
    chords_.begin();   // v809
    keepSystem();
    // v458: the effects given the store and the system as they stand; v714 on the clocks the part's on
    const Keeper& k = keeper_;
    mics_.begin();   // v807
    palette_.begin();   // v814
    const PluginVc2Mics::Asked mic = mics_.asked();
    fx_.tick(fxOn_->load() >= 0.5f, { k.none ? nullptr : &k.work, k.stands.seq, k.gen, k.system, k.systemSeq,
                                      owned_ ? owned_->sixClocks() : 0, mic });
    ownWaves_.begin();   // v810: the session's, or the process's; the part made again whenever they are others
    PluginVc2Waves::Waves waves = ownWaves_.waves();
    if (owned_ && !owned_->stuck() && (waves == nullptr || owned_->waves() == waves.get())) return;
    made(std::move(waves));
}

// The part made again, the store given it before the audio thread has it; the last one goes once no block holds it
void PluginVc2Play::made(PluginVc2Waves::Waves waves) {
    auto next = std::make_unique<Vc2PartPlayer>(waves.get(), rate_, keeper_.hasSystem ? &keeper_.system : nullptr);
    next->patchGiven(keeper_.none ? nullptr : keeper_.work.data());
    next->patchSeq = keeper_.stands.seq;
    next->systemSeq = keeper_.systemSeq;
    next->view = &view_;
    live_.store(next.get());
    while (inUse_.load()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    owned_ = std::move(next);
    partsWaves_ = std::move(waves);   // the last part's let go after it
    ++built_;
}

// The store kept: from the patch's own when it came (its reads standing, only what differs from them written), then
// each parameter that moved written over it; posted, and kept as the session's, when it moved
void PluginVc2Play::keepStore() {
    Keeper& k = keeper_;
    bool base = false;
    std::vector<PluginVc2Patch::Edit> edits;   // v801: the effect types' own IDs moved since the last
    {
        const std::lock_guard<std::mutex> hold(patch_.lock);
        edits = patch_.edits;
        if (patch_.gen != k.gen) {
            k.none = patch_.store.size() != (size_t)kVc2StoreBytes;
            if (!k.none) k.work = patch_.store;
            k.gen = patch_.gen;
            k.types.forget();   // v801: as rom.4's front does with another patch
            base = true;
        }
    }
    const bool fromNone = k.none;
    const auto holds = [&k, base, fromNone](const Param& p, int v) {   // on the base pass, what the patch reads
        // v802: a type's its COSM isn't on waits for its Type: its slots are the type's it is on
        if (p.h->id >= kVc2CosmTyped && (k.none || !vc2CosmTypeHas(k.work, p.h->id, p.h->zone, p.h->cosm))) return true;
        return base && v == (fromNone ? p.def : vc2PatchValue(k.work, *p.h).value_or(v));
    };
    const auto put = [this](const Param& p, int v) { putKept(*p.h, v, p.edit); };
    // v801: an edit of the type a block was on goes in before its Type moves, one of the type it moves to after; one of
    // neither is dropped
    const size_t taken = edits.size();
    const bool before = putEdits(edits), params = keepMoved(params_, k.last, base, holds, put), after = putEdits(edits);
    const bool moved = before || params || after;
    if (moved || base) {
        ++k.stands.seq;
        if (base) k.stands.wholeSeq = k.stands.seq;
        post();
    }
    if (taken == 0 && (k.none || !(moved || base))) return;
    const std::lock_guard<std::mutex> hold(patch_.lock);
    if (patch_.gen != k.gen) return;
    if (!k.none) patch_.store = k.work;
    patch_.edits.erase(patch_.edits.begin(), patch_.edits.begin() + (std::ptrdiff_t)taken);
}

// v457: the system kept: rom.4's defaults once in, each system parameter the part reads written over them where it
// stands apart from them, then each that moved; posted when one did, its area's number moved with it
void PluginVc2Play::keepSystem() {
    Keeper& k = keeper_;
    const Vc2System* defaults = vc2SystemDefaults();
    if (defaults == nullptr) return;
    const bool base = !k.hasSystem;
    if (base) k.system = *defaults;
    k.hasSystem = true;
    const auto holds = [&k](const SystemParam& p, int v) { return v == vc2SystemValue(k.system, p.area, p.h->id); };
    const auto put = [&k](const SystemParam& p, int v) {
        vc2SystemPut(k.system, p.area, p.h->id, v);
        if (p.told) k.areaSeq[(size_t)p.area] = k.systemSeq + 1;
    };
    const bool chords = keepChords();
    if (!keepMoved(system_, k.systemLast, base, holds, put) && !chords) return;
    ++k.systemSeq;
    post();
}

bool PluginVc2Play::keepChords() {
    const PluginVc2Chords::Now n = chords_.now();
    if (!n.ready || n.seq == keeper_.chordsSeq) return false;
    keeper_.chordsSeq = n.seq;
    vc2ChordsInto(keeper_.system, n.chords);
    return true;
}

Vc2PartPlayer::EditKinds PluginVc2Play::Stands::editedSince(uint64_t had) const {
    Vc2PartPlayer::EditKinds kinds;
    for (size_t k = 0; k < editSeq.size(); ++k) kinds[k] = editSeq[k] > had;
    return kinds;
}

void PluginVc2Play::post() {
    Posted& p = posted_[(size_t)back_];
    p.stands = keeper_.stands;
    p.none = keeper_.none;
    if (!p.none) std::copy(keeper_.work.begin(), keeper_.work.end(), p.bytes.begin());
    p.systemSeq = keeper_.systemSeq;
    p.areaSeq = keeper_.areaSeq;
    if (keeper_.hasSystem) std::ranges::copy(keeper_.system.bytes, p.system.bytes.begin());
    back_ = newest_.exchange(back_ | kFresh, std::memory_order_acq_rel) & kSlot;
}

const PluginVc2Play::Posted* PluginVc2Play::taken() {
    if ((newest_.load(std::memory_order_acquire) & kFresh) == 0) return nullptr;
    front_ = newest_.exchange(front_, std::memory_order_acq_rel) & kSlot;
    return &posted_[(size_t)front_];
}

// ─── The audio thread's block ─────────────────────────────────────────────────

PluginVc2Play::Block PluginVc2Play::block() { return Block(*this, vc2_); }

PluginVc2Play::Block::Block(PluginVc2Play& owner, bool on) : owner_(owner), on_(on) {
    if (!on_) return;
    owner_.inUse_.store(true);
    p_ = owner_.live_.load();
    if (p_ == nullptr) return;
    p_->fx = owner_.fxOn_->load() >= 0.5f ? owner_.fx_.sink() : nullptr;   // v458: through the effects, or the copy
    p_->preview = owner_.preview_.taken();   // v811
    const Posted* s = owner_.taken();
    if (s == nullptr) return;
    if (s->systemSeq > p_->systemSeq) {   // v457: the system first, so that a patch given with it reads it
        const uint64_t had = p_->systemSeq;
        p_->systemGiven(s->system, s->areaSeq[(size_t)Vc2SystemArea::kB] > had,
                        s->areaSeq[(size_t)Vc2SystemArea::kSystem] > had);
        p_->systemSeq = s->systemSeq;
    }
    const uint64_t had = p_->patchSeq;
    if (s->stands.seq <= had) return;
    p_->patchSeq = s->stands.seq;
    // v713: a patch that came since the part's last is given as a patch; parameters moved over the one it has, as edits
    if (s->stands.wholeSeq > had) p_->patchGiven(s->none ? nullptr : s->bytes.data());
    else p_->patchEdited(s->bytes.data(), s->stands.editedSince(had));
}

PluginVc2Play::Block::~Block() {
    if (on_) owner_.inUse_.store(false);
}

// A channel message, on channel 1, part 1's by rom.4's system defaults (the host's channels all reach it, as all reach
// the V-Synth's); the rest (system messages, the real-time bytes) not taken
void PluginVc2Play::Block::message(const juce::MidiMessage& m) {
    const juce::uint8* raw = m.getRawData();
    const int size = m.getRawDataSize();
    if (p_ == nullptr || size < 2 || raw[0] < kChannelFirst || raw[0] >= kSystemFirst) return;
    const auto kind = (uint8_t)(raw[0] & kClassBits);
    p_->message(kind, raw[1], size > 2 ? raw[2] : 0);
    const bool down = kind == kNoteOn && size > 2 && raw[2] > 0;
    if (kind == kNoteOn || kind == kNoteOff) owner_.keys_.heard(raw[1], down);   // v809
    if (kind == kControlClass && size > 2) owner_.fx_.controller(raw[1], raw[2]);   // v458
}

void PluginVc2Play::Block::process(juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, int inputs,
                                   const Vc2PartPlayer::Sides& carrier) {
    const int n = buffer.getNumSamples(), channels = buffer.getNumChannels();
    if (p_ == nullptr || channels == 0) {
        buffer.clear();
        return;
    }
    const Vc2PartPlayer::Sides mic { inputs > 0 ? buffer.getReadPointer(0) : nullptr,
                                     inputs > 1 ? buffer.getReadPointer(1) : nullptr };
    L_ = buffer.getWritePointer(0);
    R_ = channels > 1 ? buffer.getWritePointer(1) : nullptr;
    // The block in pieces the input takes whole (the player's most(), the host's block as a rule): each piece's input in
    // before any of its frames are written over, then its spans between the MIDI's frames
    auto next = midi.cbegin();
    for (int piece = 0; piece < n;) {
        const int end = std::min(n, piece + p_->most());
        p_->input(mic.from(piece), carrier.from(piece), end - piece);
        int pos = piece;
        for (; next != midi.cend() && (*next).samplePosition < end; ++next) {
            const auto meta = *next;
            const int at = std::clamp(meta.samplePosition, pos, end);
            span(pos, at);
            pos = at;
            message(meta.getMessage());
        }
        span(pos, end);
        piece = end;
    }
    for (; next != midi.cend(); ++next) message((*next).getMessage());   // past the block's end: before the next
    for (int ch = 2; ch < channels; ++ch) buffer.clear(ch, 0, n);
}

// Frames [from, to) of the part out; a mono output the two sides' mean, through the scratch side
void PluginVc2Play::Block::span(int from, int to) {
    std::vector<float>& scratch = owner_.scratch_;
    for (int at = from; at < to;) {
        const int k = R_ != nullptr ? to - at : std::min(to - at, (int)scratch.size());
        float* r = R_ != nullptr ? R_ + at : scratch.data();
        p_->render(L_ + at, r, k);
        if (R_ == nullptr)
            for (int i = 0; i < k; ++i) L_[at + i] = 0.5f * (L_[at + i] + r[i]);
        at += k;
    }
}
