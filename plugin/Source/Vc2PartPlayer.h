#pragma once
// The VC-2's part played in the plugin (v455; HARDWARE_FIRMWARE.md, "The VC-2 in the plugin"): Vc2Synth on its OS model,
// made and started as xt_vc2synth's whole part makes its own (rom.4's start, rom.4's system defaults, so Part 1 Receive
// Switch on, or the plugin's system over them (v457), the waves loaded, the tasks on their OS), fed the host's MIDI and
// blocks in time order, its bus heard at the host's rate.
// - The front's stand-in: at the start, the parameters' messages a front sends for the system (kFrontStart: the
//   calibration's, the system's with part 1's receive channel, the assignments', the routing's reset), each the front's
//   to send through the OS MIDI task as xt_vc2synth's whole part sends them; then a patch as Vc2Synth::patchGiven.  Which
//   messages rom.4's own front sends at its start, and in what order, isn't traced (VC2_MODE_PLAN.md, step 4.5's "The
//   front"); those it sends for an edit of the patch are (v713, patchEdited).
// - The host's channel messages go in as MIDI IN's (source 1), as their bytes, before the block they come in front of.  A
//   block is the 32 frames the read needs next (XtRateOut), so a message waits a block at most.
// - A block's input: the host's through XtHostInput, 32 frames at 44.1 kHz, a block late at 44.1 kHz, read at the block's
//   own place (the nth block since the input's start reads its frames from 32n), zeros where the host hasn't given them;
//   each frame's words 1 (the mic, kind 6's ring) and 5 (the tracker) the mean of its L and R (vc2InputWord), the rest 0.
//   v800: and word 4 (kind 7's, a Processor patch's carrier) the same of the carrier's input, a bus of its own (d-39),
//   brought to 44.1 kHz and placed as the mic is, so the two keep step; with nothing on it, 0 as before.
//   v806 (HARDWARE_FIRMWARE.md {#vc2-mic-path}): that is with the Effects off.  With them on the input goes into rom.4's
//   chip, the carrier its left and the mic its right, and a block's words are what the chip handed back with the block
//   before: word 1 the mic past its Pre Gain, EQ and pre-effect, words 4 and 5 the two sides as they came.  So the
//   carrier and the tracker's mic are a block and a frame later than with them off, the mic a block and 137 frames, its
//   pre-effect's look-ahead: 3.8 ms.
// - The bus out: MAIN and MULTI as rom.4's unit sums them, a word at the XT's full scale heard at 2^-30 of it (the unit's
//   +6 dB on rom.4: HARDWARE_FIRMWARE.md, "rom.4's frame through the unit"), DIR and the sends nowhere.
// - A wait inside a pass (the notes' task's on a fade) takes the blocks after the one asked for, running ahead of the
//   host: their input is what the host has given at their places, mostly none, and the host's input there, when it
//   comes, is passed over, so the input keeps its latency.  Their frames wait in XtRateOut ahead of the host, a second's at
//   most, and the next reads hear them first; meanwhile the host's messages wait for the next block asked for.  A wait
//   that would run past the second stops the part (stuck), silent from then; the plugin makes another (PluginVc2Play).
// - The clock (v714): the host's transport stands in for MIDI's F8s, by XtSynth's own rule (XtHostClock).  Each clock goes
//   in as rom.4's real-time byte, before the block it lands in, and reaches the clock object with Clock Source on MIDI.
//   Until the host tells a tempo Clock Source reads INT, so the Patch Tempo stands.  A patch given tells the clock task,
//   as the XT's message of it does.
// - The Multi Chord Memory (v808, Vc2PartChords): in front of the messages; its notes go in as rom.4's own do.
// - Breath (v813, Vc2Breath): the mic's level, of the input frames' word 3 (with the effects on the chip's, the mic past
//   its Pre Gain; without, the mic as it is), every 50 ms as a controller of the part's, in front of the block.
// Audio thread, but the constructor and prepare.
#include "Vc2Breath.h"
#include "Vc2PartChords.h"
#include "Vc2PartView.h"
#include "Vc2PatchStore.h"
#include "Vc2Synth.h"
#include "XtBus.h"
#include "XtHostClock.h"
#include "XtHostInput.h"
#include "XtPreview.h"
#include "XtRateOut.h"
#include <array>
#include <atomic>
#include <bitset>
#include <cstdint>
#include <memory>
#include <vector>

struct Vc2LoadedWaves;

// A word of the part's input frames from a host frame's two sides as XtHostInput gives them: their mean, into words
// kMicWord and kTrackerWord (below), the rest 0, silence exactly 0.  The mean is the plugin's own (2026-11-25), as its mic
// is a stereo input and the XT's one jack: this rule, here alone.  Which words the mic and the raw sides are is the
// chip's (v805: slot 0x92 is word 1's), and not held to a recording of an XT's
inline int32_t vc2InputWord(int32_t l, int32_t r) { return (int32_t)(((int64_t)l + (int64_t)r) / 2); }

// [FW] a parameters' message (its class, 0x40) and its word: a kind 0…13 and a second byte (Vc2MidiDispatch.cpp)
inline constexpr uint8_t kVc2ParametersMessage = 0x40;
inline constexpr uint32_t kVc2RoutingOn = 0x80 << 8;   // kind 0's second byte: the routing's reset
// [FW] the kinds: 3 the calibration's dispatcher and the voices' counts, 4 the system's dispatcher (part 1's receive
// channel, Patch Remain), 5 the assignments' (Vc2PartSettingsMessages.cpp)
inline constexpr uint32_t kVc2Calibration = 3, kVc2SystemRead = 4, kVc2AssignsRead = 5;
// The front's stand-in's messages at the part's start, in their order: the calibration's, the system's, the
// assignments', and kind 0 with the routing's reset
inline constexpr uint32_t kVc2FrontStart[] = { kVc2Calibration, kVc2SystemRead, kVc2AssignsRead, 0 | kVc2RoutingOn };

class Vc2PartPlayer final : private Vc2BlockSink {
public:
    static constexpr int kBlock = 32, kWords = 8;
    static constexpr int kMicWord = 1, kTrackerWord = 5;              // [FW] the part mixer's +4 and +0x14
    static constexpr int kCarrierWord = 4;                            // [FW] v800: kind 7's, INPUT L by v204's mapping
    static constexpr int kMainL = 0, kMainR = 1, kMultiL = 4, kMultiR = 5;   // [FW] the bus frame's words
    static constexpr float kLevel = 0x1p-30f;                         // a word's level out, the unit's on rom.4
    static constexpr size_t kMostAhead = 44100;                       // frames a wait may run ahead: a second
    static constexpr size_t kMessages = 1024;                         // the host's messages waiting for a block
    // Not on the audio thread, rom.4's tables in: the part made and started on its OS, with `waves` if loaded, at the
    // host's rate, on `system` (v457), rom.4's defaults when none
    Vc2PartPlayer(const Vc2LoadedWaves* waves, double hostRate, const Vc2System* system = nullptr);
    ~Vc2PartPlayer() override;
    Vc2PartPlayer(const Vc2PartPlayer&) = delete;
    Vc2PartPlayer& operator=(const Vc2PartPlayer&) = delete;
    // Not on the audio thread: the host's rate, for the output and the input
    void prepare(double hostRate);
    // A patch as Vc2Synth::patchGiven gives it, at a block's edge: `store`'s kVc2StoreBytes copied, or none for every ID's
    // default.  v800: then a Processor patch's held C4, its carrier's note, which on the XT the effects' driver posts as it
    // takes a patch (0x89360790; HARDWARE_FIRMWARE.md, {#vc2-sidechain}): here, as that driver runs with the Effects alone
    void patchGiven(const uint8_t* store);
    // v713: parameters of the patch edited, at a block's edge, as rom.4's front gives an edit (HARDWARE_FIRMWARE.md,
    // {#vc2-edit-message}): `store` copied, then the message of each block in `kinds` (by vc2EditKind, less the first)
    // through the OS MIDI task before the next block.  The part reads the patch again and its sounding voices take it as
    // they sound; a patch given cuts them
    using EditKinds = std::bitset<kVc2EditKinds>;
    void patchEdited(const uint8_t* store, const EditKinds& kinds);
    uint64_t patchSeq = 0;   // the plugin's number of the patch given or edited last (PluginVc2Play's)
    // v457: the system as a front's edit of it gives it, at a block's edge: copied into the part, then the system's
    // message (kind 4) when system B's area moved, the assignments' (kind 5) when the system's did, both through the OS
    // MIDI task before the next block.  Which messages rom.4's front sends on a system edit isn't traced (the stand-in's)
    void systemGiven(const Vc2System& system, bool systemB, bool assigns);
    uint64_t systemSeq = 0;   // v457: the plugin's number of the system given last
    Vc2PartView* view = nullptr;   // v456: written after each block heard (PluginVc2Play's); none, nothing written
    // v458: the effects a block's frames go through (rom.4's unit, PluginVc2Fx), set at each host block's start; none,
    // the copy without the chip (MAIN and MULTI at the unit's level)
    XtBusSink* fx = nullptr;
    // v811: a library wave heard from the WAVES page (PluginVc2Preview), set as fx is: added to MAIN after the bus, as
    // rom.4's audio task adds it (0x89396300), before the effects
    XtPreview* preview = nullptr;
    // v714: the host's transport at a host block's first frame, before its frames are rendered: its tempo (0 for none
    // told), whether it's running, and where in quarter notes
    void hostClock(double bpm, bool moving, double ppq);
    // v714: any thread: the ms over the last six clocks from outside as of the last block, 0 on the part's own clock
    int sixClocks() const { return six_.load(std::memory_order_relaxed); }
    // A channel message, before the frames rendered after it; false when the queue is full and it's dropped
    bool message(uint8_t status, uint8_t data1, uint8_t data2);
    // A piece of the host's input, `n` frames, most() at the most (inL and inR, both nullptr for none; inR nullptr with
    // inL a mono input), before the frames out that it covers are rendered: a block's input is what the pieces given
    // so far hold at its place
    void input(const float* inL, const float* inR, int n) { input({ inL, inR }, {}, n); }
    // v800: the same with the carrier's piece beside the mic's, each a side's frames or none (r none: a mono input)
    struct Sides {
        const float *l = nullptr, *r = nullptr;
        Sides from(int at) const { return { l != nullptr ? l + at : nullptr, r != nullptr ? r + at : nullptr }; }
    };
    void input(const Sides& mic, const Sides& carrier, int n);
    int most() const { return in_.most(); }
    // `n` host frames of the part out
    void render(float* left, float* right, int n);
    bool stuck() const;
    const Vc2LoadedWaves* waves() const { return waves_; }
    Vc2Synth& part() { return *part_; }
    // What happened: blocks given (ahead of the host's ask among them), messages given and dropped, input frames dropped,
    // blocks whose frames found no room
    struct Counts {
        long blocks = 0, ahead = 0, messages = 0, dropped = 0, inputDropped = 0, lost = 0;
    };
    const Counts& counts() const { return counts_; }

private:
    // A block's input outlives the waits inside it: each block given takes the next of these, and gives it back when
    // mixed, so a block nested in another's wait never writes over the outer one's (a stack by depth, kInputs deep)
    static constexpr size_t kInputs = 16;
    void mixed(const float* frames) override;
    void viewed(const float* lr);   // v456: the view, after a block's frames `lr` (L, R) are out
    void viewedBands();             // v459: the vocoder engine's bands into the view
    bool next(Vc2PartEvent& e);
    bool nextBlock(Vc2PartEvent& e);   // v714: next's block, or a clock due before it
    void produce();
    const int32_t* inputOf(int64_t n);
    const Vc2LoadedWaves* waves_;
    std::unique_ptr<Vc2Synth> part_;
    XtRateOut out_;
    XtHostInput in_, carrier_;   // v800: the carrier's beside the mic's, pushed and taken frame for frame with it
    float carrierPeak_ = 0.0f;   // v800: the last block's given, for the view
    std::vector<uint8_t> store_;
    std::array<Vc2MidiMessage, kMessages> queue_ {};
    std::array<uint32_t, kMessages> words_ {};   // each message's word: a parameters' message's kind, else 0
    bool queue(const Vc2MidiMessage& m, uint32_t word);
    size_t head_ = 0, tail_ = 0;
    using Frames = std::array<std::array<int32_t, kWords>, kBlock>;
    std::array<Frames, kInputs> inputs_ {};
    // v806: the same blocks' input for the chip's two sides, L the carrier and R the mic, and the frames it handed back
    // with the last block it played: each heard once, zeros while the chip is out
    std::array<std::array<int32_t, 2 * kBlock>, kInputs> sides_ {};
    Frames handed_ {};
    void throughEffects(const float* frames, float* lr);
    size_t inputDepth_ = 0;   // the blocks given and not yet mixed
    bool wanted_ = false;    // the block the read asked for not yet given
    int64_t inputBlocks_ = 0;   // the blocks given since the input's start (prepare); v493: × 32 past 2^31 in 13.5 h
    Counts counts_;
    XtHostClock host_;                // v714
    Vc2PartChords chords_;            // v808
    Vc2Breath breath_;                // v813: the mic's volume as a controller, its number and the frames since its last
    int breathAssign_ = 0, breathFrames_ = 0;
    void breathed();
    bool chordsPlayed();              // its messages into the queue; false when one was dropped
    std::atomic<int> six_ { 0 };      // v714: sixClocks
};
