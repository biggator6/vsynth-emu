// The VC-2 mode's effects: see PluginVc2Fx.h (v458).  Checked by VSynthEmuVc2PlayTest's effects run (Vc2PlayFx.cpp)
// against Vc2PlayDirect with a Vc2Fx of its own.
#include "PluginVc2Fx.h"
#include "PluginVc2Patch.h"
#include "Vc2Params.h"
#include "Vc2PatchStore.h"
#include "Vc2SynthClock.h"
#include "XtEncoded.h"
#include "XtFiles.h"
#include "XtFxImage.h"
#include <utility>

namespace {
constexpr int kCosmTypedFirst = 0x926;   // [FW] the COSMs' typed IDs from here: the effect types' own are below it
}

void vc2FxGive(XtFxControl& c, const std::vector<uint8_t>& store, const Vc2System& system) {
    const int ids = vc2Fx().ids;
    for (int id = 0; id < ids; ++id) {
        if (id == Vc2SynthClock::kClockSource) continue;   // v714
        Vc2SystemArea area {};
        if (vc2FxSystemAreaOf(id, area)) c.set(id, vc2SystemValue(system, area, id));
        else if (id >= kVc2FirstTyped && id < kCosmTypedFirst) c.set(id, vc2StoreTyped(store, id));
        else if (id >= kVc2FirstStored && id < kVc2FirstTyped) c.set(id, xtStoreValue(vc2Store(), store, id));
    }
}

// v806: the mic as it comes, so that the part hears it: no word of it reaches the slot the part takes it from before
// rom.4's mic set-up has run
Vc2Fx::Vc2Fx(const std::string& rom4) : unit_(rom4.c_str(), vc2Fx()), defaults_(vc2DefaultStore()) {
    unit_.control().mic(vc2MicAsked(vc2MicFlat()));
}

void Vc2Fx::clockSource(int six) { unit_.control().set(Vc2SynthClock::kClockSource, six > 0 ? 1 : 0); }

void Vc2Fx::start(const std::vector<uint8_t>* store, const Vc2System& system, int six) {
    if (!ok()) return;
    vc2FxGive(unit_.control(), storeOf(store), system);
    clockSource(six);
    unit_.control().loadPatch();
    unit_.settle();
}

void Vc2Fx::tick(const std::vector<uint8_t>* store, const Vc2System& system, bool moved, bool another,
                 std::span<const Vc2FxControl> controls, int six) {
    XtFxControl& c = unit_.control();
    if (moved) vc2FxGive(c, storeOf(store), system);
    clockSource(six);
    if (another) c.wantPatch();
    c.tick();
    for (const Vc2FxControl& k : controls) c.controller(k.number, k.value);
    c.outsideClock(six);   // nothing on the part's own clock
    c.pump();
}

void PluginVc2Fx::tick(bool wanted, const Given& g) {
    if (wanted) six_ = g.six;
    const bool moved = g.storeSeq != storeSeq_ || g.systemSeq != systemSeq_, another = g.gen != gen_;
    if (!fx_) {
        head_.store(tail_.load(std::memory_order_acquire), std::memory_order_release);   // with no unit, none kept
        if (!wanted || !failed_.empty()) return;
        auto made = std::make_unique<Vc2Fx>(xtSynthVc2RomPath());
        made->mic(g.mic.setting);   // v807
        micSeq_ = g.mic.seq;
        made->start(g.store, g.system, six_);
        if (!made->ok()) {
            failed_ = made->unit().control().error();
            return;
        }
        fx_ = std::move(made);
        storeSeq_ = g.storeSeq;
        systemSeq_ = g.systemSeq;
        gen_ = g.gen;
        head_.store(tail_.load(std::memory_order_acquire), std::memory_order_release);   // none heard before it counts
        sink_.store(&fx_->unit(), std::memory_order_release);
        return;   // started: its first tick the next
    }
    storeSeq_ = g.storeSeq;
    systemSeq_ = g.systemSeq;
    gen_ = g.gen;
    taken_.clear();
    for (size_t at = head_.load(std::memory_order_relaxed); at != tail_.load(std::memory_order_acquire); ++at)
        taken_.push_back(ring_[at % ring_.size()]);
    head_.store(head_.load(std::memory_order_relaxed) + taken_.size(), std::memory_order_release);
    if (g.mic.seq != std::exchange(micSeq_, g.mic.seq)) fx_->mic(g.mic.setting);   // v807
    fx_->tick(g.store, g.system, moved, another, taken_, six_);
}

void PluginVc2Fx::controller(uint8_t number, uint8_t value) {
    if (number != kVc2FxReverbSend && number != kVc2FxChorusSend) return;
    const size_t tail = tail_.load(std::memory_order_relaxed);
    if (tail - head_.load(std::memory_order_acquire) >= ring_.size()) return;
    ring_[tail % ring_.size()] = { number, value };
    tail_.store(tail + 1, std::memory_order_release);
}
