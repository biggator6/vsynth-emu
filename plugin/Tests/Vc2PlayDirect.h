#pragma once
// The VC-2's part driven directly, the reference VSynthEmuVc2PlayTest holds the processor's VC-2 mode to (v455): a Vc2Synth
// started as xt_vc2synth's whole part starts its own, given a patch through its own steps (Vc2Synth::patchGiven), and fed
// a host's frames by the player's rules as Vc2PartPlayer.h states them, written out again here at 44.1 kHz, where a host
// frame is a part's frame (v457: and its system moved as Vc2PartPlayer::systemGiven gives it, `systemEdit`): the host's
// channel messages go in before the first block made once the host has reached their
// frame, on channel 1 (system and real-time bytes not taken); the nth block takes the input's frames from 32n, the input a
// block late (32 frames of silence, then the host's), zeros where the host hasn't given them (a block in a wait, run ahead
// of the host), each frame's words 1 and 5 the mean of its sides (v800: and word 4 the
// carrier's, a second input given beside it, by the same rule).  The bus: MAIN and MULTI × 2^-30.  v714: the host's
// transport's clocks (`transport`), each an F8 before the block it lands in.
#include "Vc2PlayDirectBreath.h"
#include "../Source/PluginVc2Fx.h"
#include "../Source/PluginVc2Patch.h"
#include "../Source/Vc2FxTypes.h"
#include "../Source/Vc2PartPlayer.h"
#include "../Source/Vc2SynthOsTasks.h"
#include "../Source/Vc2SystemStore.h"
#include "../Source/Vc2WavesInUse.h"
#include "../Source/XtHostInput.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <memory>
#include <string>
#include <vector>

class Vc2PlayDirect final : public Vc2BlockSink {
public:
    static constexpr int kBlock = 32, kWords = 8;
    static constexpr uint8_t kRealTimeFirst = 0xf8, kSystemFirst = 0xf0, kChannelBits = 0x0f;   // MIDI's status bytes
    static constexpr uint8_t kControlChange = 0xb0;
    static constexpr int kClockSource = 0x43;   // [FW] system B's: 0 INT, 1 MIDI
    // A host message at its frame
    struct Message {
        int frame;
        uint8_t status, data1, data2;
    };
    // v458: with `fxRom`, rom.4's effects of its own (Vc2Fx), started after the patch, ticked by hand (fxTick)
    explicit Vc2PlayDirect(const std::vector<uint8_t>* store, const std::string* fxRom = nullptr) {
        s_.start();
        if (const Vc2System* system = vc2SystemDefaults()) {
            system_ = *system;
            vc2SystemPut(system_, Vc2SystemArea::kB, kClockSource, 1);   // v714: the plugin's one default not rom.4's
            s_.giveSystem(system_);
        }
        if (const Vc2LoadedWaves* w = vc2Waves()) s_.giveWaves(*w);
        s_.sink = this;
        s_.runOnOs([this](Vc2PartEvent& e) { return next(e); });
        for (const uint32_t word : kVc2FrontStart) {   // the front's start, the parameters' messages, before any patch
            queue_.push_back({ kVc2ParametersMessage, 0, 0, 1 });
            words_.push_back(word);
        }
        while (!queue_.empty() && !s_.osTasks->os.stuck()) s_.osTasks->deliverNext();
        stream_.assign(2 * kBlock, 0);   // the input's latency at 44.1 kHz: a block of silence
        carrier_ = stream_;
        if (store != nullptr) store_ = *store;
        s_.patchGiven(store != nullptr ? &store_ : nullptr);
        s_.osTasks->clockSettings();   // v713: the clock told of the patch's tempo
        held();
        if (fxRom == nullptr) return;
        fx_ = std::make_unique<Vc2Fx>(*fxRom);
        fx_->start(store_.empty() ? nullptr : &store_, system_, 0);
    }
    // v800: another patch in its place, at a block's edge
    void give(const std::vector<uint8_t>& store) {
        store_ = store;
        types_.forget();
        another_ = true;
        patchGiven();
        held();
    }
    // v458: the effects' tick, as the control thread's between two host blocks: the IDs (given each time: the driver
    // takes only what moved), the driver's tick, the control changes it keeps heard since the last
    void fxTick() {
        if (!fx_) return;
        const Vc2ClockObject& clock = s_.clockObject;   // v714: the part's clock
        const int six = clock.external != 0 ? clock.six : 0;
        fx_->tick(store_.empty() ? nullptr : &store_, system_, true, another_, controls_, six);
        another_ = false;
        controls_.clear();
    }
    bool fxOk() const { return fx_ && fx_->ok(); }
    void fxHeard(bool on) { fxHeard_ = on; }   // v458: the Effects switch: off, the copy without the chip, as the player
    // A parameter moved, at a block's edge: written over the store the part reads, then the front's edit message of its
    // block's kind before the next block (v713; until then the patch given again)
    void edit(const Vc2HostParam& h, int value) {
        if (store_.empty()) store_ = vc2DefaultStore();
        types_.put(store_, h.id, value, h.zone, h.cosm);   // v801: an effect's Type with its slots' change
        s_.givePatch(&store_);
        queue_.push_back({ kVc2ParametersMessage, 0, 0, 1 });
        words_.push_back((uint32_t)vc2EditKind(h.id).value_or(0));
    }
    // v714: the host's transport at the frame reached, by the player's rule written again from the frames: the part's
    // next block at a place in clocks, 24 to the quarter, from where the host says it is (or, not running, from where
    // it stood), each block's clocks those up to its end; the first tempo told puts the part on them, and a move of more
    // than a clock gives none of what it passed.  A tempo of 0 tells nothing
    void transport(double bpm, bool moving, double ppq) {
        if (!(bpm > 0.0)) return;
        constexpr double kRate = 44100.0, kClocks = 24.0, kSeconds = 60.0;
        const long from = kBlock * blocks;
        const double stood = placeAt(from);
        perFrame_ = bpm * kClocks / (kSeconds * kRate);
        place_ = moving ? ppq * kClocks + (double)(from - at_) * perFrame_ : stood;
        placeFrom_ = from;
        const bool first = !s_.outsideClock;
        s_.outsideClock = true;
        if (first) s_.osTasks->clockSettings();
        if (first || std::fabs(place_ - stood) > 1.0) given_ = (long)std::ceil(place_) - 1;
    }
    // v457: system parameters moved together, at a block's edge (ID, value): written over the system, the system given
    // again, then the front's messages: the system's (kind 4) if one was system B's, the assignments' (5) if one was the
    // system's, in that order, before the next block
    void systemEdit(const std::vector<std::pair<int, int>>& moves) {
        bool systemB = false, assigns = false;
        for (const auto& [id, value] : moves) {
            Vc2SystemArea area {};
            if (!vc2SystemAreaOf(id, area)) continue;
            vc2SystemPut(system_, area, id, value);
            systemB = systemB || area == Vc2SystemArea::kB;
            assigns = assigns || area == Vc2SystemArea::kSystem;
        }
        s_.giveSystem(system_);
        for (const auto& [on, kind] : { std::pair { systemB, kVc2SystemRead }, std::pair { assigns, kVc2AssignsRead } })
            if (on) {
                queue_.push_back({ kVc2ParametersMessage, 0, 0, 1 });
                words_.push_back(kind);
            }
    }
    // The host's `n` frames: its input in (l, r), its messages at their frames, the part's frames out into left, right
    // v800: `carrier`, the second input's sides, silence for none
    void host(const float* l, const float* r, int n, const std::vector<Message>& messages, float* left, float* right,
              const Vc2PartPlayer::Sides& carrier = {}) {
        for (int i = 0; i < n; ++i) {
            stream_.push_back(XtHostInput::wordOf(l[i]));
            stream_.push_back(XtHostInput::wordOf(r[i]));
            for (const float* side : { carrier.l, carrier.r })
                carrier_.push_back(side != nullptr ? XtHostInput::wordOf(side[i]) : 0);
        }
        for (int i = 0; i < n; ++i, ++at_) {
            for (const Message& m : messages)
                if (m.frame == at_ && m.status < kSystemFirst && m.status < kRealTimeFirst) {
                    queue_.push_back({ (uint8_t)(m.status & ~kChannelBits), m.data1, m.data2, 1 });
                    words_.push_back(0);
                    const bool control = (m.status & ~kChannelBits) == kControlChange;   // v458: the effects' too
                    const bool kept = m.data1 == kVc2FxReverbSend || m.data1 == kVc2FxChorusSend;
                    if (fx_ && control && kept) controls_.push_back({ m.data1, m.data2 });
                }
            while ((long)out_.size() / 2 <= at_ && !s_.osTasks->os.stuck()) produce();
            const bool made = (long)out_.size() / 2 > at_;
            left[i] = made ? out_[(size_t)(2 * at_)] : 0.0f;
            right[i] = made ? out_[(size_t)(2 * at_ + 1)] : 0.0f;
        }
    }
    long ahead = 0, blocks = 0;   // the blocks made ahead in waits, and in all
    const Vc2Synth& part() const { return s_; }   // v457: for the checks of what its readers wrote

private:
    void patchGiven() {   // v714: the clock task told, as the XT's message of a patch tells it
        s_.patchGiven(store_.empty() ? nullptr : &store_);
        s_.osTasks->clockSettings();
    }
    // v800: [FW] a patch of Category 10 or 11 posts the notes' task its held C4 (0x89391e50: event 0x200)
    void held() {
        constexpr int kCategory = 0x12c, kFirstHeld = 10;
        if (!store_.empty() && xtStoreValue(vc2Store(), store_, kCategory) >= kFirstHeld) s_.post(0x8994fec8, 0x200);
    }
    double placeAt(long frame) const { return place_ + (double)(frame - placeFrom_) * perFrame_; }   // v714
    void produce() {
        wanted_ = true;
        const size_t had = out_.size();
        while (wanted_ && s_.osTasks->deliverNext()) {}
        wanted_ = false;
        if (out_.size() == had) out_.resize(had + 2 * kBlock, 0.0f);   // no block heard: silence, as the read's
    }
    bool next(Vc2PartEvent& e) {
        e = Vc2PartEvent {};
        if (!queue_.empty()) {
            e.block = false;
            e.message = queue_.front();
            e.word = words_.front();
            queue_.pop_front();
            words_.pop_front();
            return true;
        }
        if (s_.outsideClock && std::floor(placeAt(kBlock * (blocks + 1))) > (double)given_) {   // v714: a clock in it
            ++given_;
            e = Vc2PartEvent::ofRealTime(kRealTimeFirst);
            return true;
        }
        constexpr int kBreathAssign = 0xba;   // v813: Breath's 50 ms, a controller of its own before the block
        const int assign = vc2SystemValue(system_, Vc2SystemArea::kSystem, kBreathAssign);
        if (uint8_t value = 0; breath_.due(assign, value)) {
            e.block = false;
            e.message = { kControlChange, (uint8_t)assign, value, 3 };
            return true;
        }
        ahead += wanted_ ? 0 : 1;
        wanted_ = false;
        inputs_.emplace_back(kBlock * kWords, 0);   // the input at the block's own place, zeros where not yet given
        std::vector<int32_t>& f = inputs_.back();
        const long from = kBlock * blocks++, made = (long)stream_.size() / 2;
        for (long i = 0; i < kBlock && from + i < made; ++i) {
            const int32_t w = vc2InputWord(stream_[(size_t)(2 * (from + i))], stream_[(size_t)(2 * (from + i) + 1)]);
            f[(size_t)(kWords * i + Vc2PartPlayer::kMicWord)] = w;
            f[(size_t)(kWords * i + Vc2PartPlayer::kTrackerWord)] = w;
            f[(size_t)(kWords * i + Vc2PlayDirectBreath::kWord)] = w;
            constexpr int kKind7 = 4;   // [FW] the word kind 7 plays on both sides (v800)
            f[(size_t)(kWords * i + kKind7)] = vc2InputWord(carrier_[(size_t)(2 * (from + i))],
                                                            carrier_[(size_t)(2 * (from + i) + 1)]);
        }
        // v806: with the effects heard, the block hears what rom.4's chip gave back with the last it played, once: word 1
        // its slot 0x92, words 4 and 5 its left and right as they went in; its own input goes to the chip with it
        own_.push_back(f);
        if (fx_ && fxHeard_) {
            f = back_;
            back_.assign(back_.size(), 0);
        }
        breath_.heard(f, kWords);
        e.input = f.data();
        return true;
    }
    void throughChip(const float* frames, float* lr) {   // v806: the block mixed, the last given and not yet mixed
        const std::vector<int32_t>& own = own_.back();
        std::array<int32_t, 2 * kBlock> sides {};
        for (size_t i = 0; i < kBlock; ++i) {
            sides[2 * i] = own[kWords * i + 4];
            sides[2 * i + 1] = own[kWords * i + 1];
        }
        fx_->unit().pushInput(sides.data(), kBlock);
        fx_->unit().process(frames, lr, kBlock);
        for (size_t i = 0; i < kBlock; ++i) {
            back_[kWords * i + 1] = fx_->unit().sampled()[4 * i + 1];
            back_[kWords * i + 3] = fx_->unit().sampled()[4 * i + 3];   // v813
            back_[kWords * i + 4] = fx_->unit().returned()[2 * i];
            back_[kWords * i + 5] = fx_->unit().returned()[2 * i + 1];
        }
    }
    void mixed(const float* frames) override {
        if (fx_ && fxHeard_) {   // v458: through the effects
            std::array<float, 2 * kBlock> lr {};
            throughChip(frames, lr.data());
            own_.pop_back();
            out_.insert(out_.end(), lr.begin(), lr.end());
            return;
        }
        own_.pop_back();
        back_.assign(back_.size(), 0);
        for (int i = 0; i < kBlock; ++i) {
            const float* w = frames + kWords * i;
            out_.push_back((w[0] + w[4]) * 0x1p-30f);
            out_.push_back((w[1] + w[5]) * 0x1p-30f);
        }
    }
    Vc2Synth s_;
    Vc2System system_;   // v457: rom.4's defaults, the system parameters moved written over them
    std::vector<uint8_t> store_;
    Vc2TypeMemory types_;   // v801: the effect types left since the patch
    std::deque<Vc2MidiMessage> queue_;
    std::deque<uint32_t> words_;                // each message's word
    std::deque<std::vector<int32_t>> inputs_;   // each block's input, kept: a block's outlives the waits inside it
    std::vector<std::vector<int32_t>> own_;  // v806: the blocks given and not yet mixed, their own input
    std::vector<int32_t> back_ = std::vector<int32_t>(kBlock * kWords, 0);   // and the chip's last, not yet heard
    std::vector<int32_t> stream_, carrier_;    // the inputs as the part takes them, L and R a frame (v800: the carrier's)
    std::vector<float> out_;
    Vc2PlayDirectBreath breath_;   // v813
    long at_ = 0;
    bool wanted_ = false;
    std::unique_ptr<Vc2Fx> fx_;              // v458
    std::vector<Vc2FxControl> controls_;     // v458: the control changes for the next tick
    bool fxHeard_ = true, another_ = false;   // v806: another patch given since the effects' last tick
    double place_ = 0.0, perFrame_ = 0.0;    // v714: the host's place in clocks at the part's frame placeFrom_
    long placeFrom_ = 0, given_ = 0;         // and the last clock given
};
