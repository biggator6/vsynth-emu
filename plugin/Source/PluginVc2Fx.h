#pragma once
// The VC-2 mode's effects (v458; HARDWARE_FIRMWARE.md, "The VC-2 mode's effects"): rom.4's effect driver and chip
// (XtFxUnit on vc2Fx(), step 4.4's), behind the plugin's one Effects switch as the V-Synth's are (PluginEffects.cpp).
// - Vc2Fx: the unit and what its driver is given, the processor's and VSynthEmuVc2PlayTest's reference's alike: each ID
//   it reads as rom.4 answers it (vc2FxGive), the patch loaded at the start and again when another comes, the control
//   changes it keeps (CC 91 and 93, the MFX's Reverb and Chorus Sends: v402), then the driver's tick and pump.  v714:
//   Clock Source as the part's clock stands, and on clocks from outside their tempo, the ms over six, as the V-Synth's
//   effects have them (PluginEffects.cpp).  Not given: the Matrix's MFX-PRMs (rom.4 sends them to the part's mixer,
//   v401).
// - PluginVc2Fx: its threads.  The unit made on the control thread the first time the Effects switch is on in the VC-2
//   mode and started there, then handed to the audio thread; the audio thread's control changes reach the control
//   thread through a ring.
#include "PluginVc2Mics.h"
#include "Vc2SystemStore.h"
#include "XtFxControl.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

// A control change for the driver, as heard
struct Vc2FxControl {
    uint8_t number, value;
};
// [FW] the control changes rom.4's driver keeps (its receiver 0x89360b90): the MFX's Reverb Send, its Chorus Send
inline constexpr uint8_t kVc2FxReverbSend = 91, kVc2FxChorusSend = 93;

// The driver's IDs as rom.4 answers its reads: the patch's from `store` (rom.4's patch store, the store the part plays:
// first-bank IDs where the part reads them, zone 1's and COSM 1's; the effect types' own from their blocks' slots,
// vc2StoreTyped), the effects' system ones from `system` on the areas the driver reads them on (vc2FxSystemAreaOf); IDs
// 0…2 and 0x34 left at the driver's own defaults, and v714 Clock Source to the caller (Vc2Fx's, by the part's clock).
// Control thread
void vc2FxGive(XtFxControl& c, const std::vector<uint8_t>& store, const Vc2System& system);

class Vc2Fx {
public:
    explicit Vc2Fx(const std::string& rom4);   // control thread: rom.4's driver started as the XT starts it
    Vc2Fx(const Vc2Fx&) = delete;
    Vc2Fx& operator=(const Vc2Fx&) = delete;
    bool ok() const { return unit_.ok(); }
    // Control thread, before the audio thread has it: the IDs (no store: every ID's default), the patch loaded, the
    // chip played until it has all of it.  v714: `six`, here and in a tick, the part's clock: the ms over the last six
    // clocks from outside, 0 on its own (Vc2PartPlayer::sixClocks)
    void start(const std::vector<uint8_t>* store, const Vc2System& system, int six);
    // Control thread, a tick: the IDs again when they `moved`, the patch loaded again when `another` came, the driver's
    // tick, the control changes, the outside tempo, its pump
    void tick(const std::vector<uint8_t>* store, const Vc2System& system, bool moved, bool another,
              std::span<const Vc2FxControl> controls, int six);
    // v807: control thread, the mic setting that's on, taken by the driver's next tick
    void mic(const Vc2MicSetting& on) { unit_.control().mic(vc2MicAsked(on)); }
    XtFxUnit& unit() { return unit_; }

private:
    void clockSource(int six);   // v714
    const std::vector<uint8_t>& storeOf(const std::vector<uint8_t>* store) const { return store ? *store : defaults_; }
    XtFxUnit unit_;
    std::vector<uint8_t> defaults_;   // every ID's default, for no store (vc2DefaultStore)
};

class PluginVc2Fx {
public:
    // What a tick gives the driver: the store (none for every ID's default) by its number and the patch's generation, the
    // system by its number, and v714 the part's clock (Vc2Fx's `six`)
    struct Given {
        const std::vector<uint8_t>* store;
        uint64_t storeSeq;
        long gen;
        const Vc2System& system;
        uint64_t systemSeq;
        int six;
        const PluginVc2Mics::Asked& mic;   // v807: the mic setting that's on
    };
    // Control thread: `wanted` (the VC-2 mode with the Effects switch on) makes and starts the unit the first time;
    // once made, each tick gives it what moved and the control changes heard; the part's clock while `wanted` (as it last
    // was while not: each new tempo is words for the chip, and nothing takes them then)
    void tick(bool wanted, const Given& g);
    // Audio thread: the unit once started, none before or when it didn't start
    XtBusSink* sink() const { return sink_.load(std::memory_order_acquire); }
    // Audio thread: a control change; the driver's (CC 91 and 93) kept for the next tick, a full ring's dropped
    void controller(uint8_t number, uint8_t value);
    const std::string& failed() const { return failed_; }   // control thread: why it didn't start, empty if it did
    // For the checks, control thread: an ID as the driver's store holds it, 0 with no unit
    int driverValue(int id) const { return fx_ ? fx_->unit().control().get(id) : 0; }

private:
    std::unique_ptr<Vc2Fx> fx_;
    std::atomic<XtBusSink*> sink_ { nullptr };
    std::array<Vc2FxControl, 256> ring_ {};   // the control changes waiting, at most 256
    std::atomic<size_t> head_ { 0 }, tail_ { 0 };   // the control thread's next to take, the audio thread's next to put
    std::vector<Vc2FxControl> taken_;
    uint64_t storeSeq_ = 0, systemSeq_ = 0, micSeq_ = 0;
    long gen_ = -1;
    int six_ = 0;   // v714
    std::string failed_;
};
