#pragma once
// The XT's sampler as its audio task runs it (v721; HARDWARE_FIRMWARE.md {#sampler}): rom.2's one recorder object
// (0x89ceb8f4), given the first four words of each frame the effect chip hands back, 32 frames at a time.  Armed, it
// keeps the last of them in a ring, the Pre Trigger's; started, it records the top 16 bits of words 0 and 1 (word 0 alone
// for the three mono types: the chip has made the mix or picked the side); stopped, the ring goes before what it
// recorded.  A port of the real-time part, which xt_sampler (XtSamplerCheck.cpp) holds to the firmware's.  No JUCE,
// nothing locked or allocated: its memory is given to it.
#include <cstdint>

class XtSampler {
public:
    static constexpr int kFrames = 32;    // [FW 0x894a7920] the audio task's block
    static constexpr int kWords = 4;      // [FW 0x894db220] a frame's words
    static constexpr int kMonoTypes = 1;  // [FW 0x894a7920] Sampling Type 0 is stereo, those from 1 on mono
    static constexpr int kSpare = 0x100;  // [FW 0x894a7be0] the frames left free at the end: at them it stops itself
    // [FW] +0x148
    enum class State : uint8_t { ready, waiting, countIn, recording, stopped, none };
    // [FW] +0x154, Trigger Mode (0x4fa)
    enum class Trigger : uint8_t { manual, midi, level, note };
    struct Setup {
        int type = 0;                      // Sampling Type (0x4f8): 0 stereo, 1 mix, 2 L, 3 R
        Trigger trigger = Trigger::manual;
        int32_t threshold = INT32_MAX;     // [FW] +0x114, Trigger Level's as the 128-word table at 0x897a7fe0 has it
        int preTrigger = 0;                // Pre Trigger (0x4fc), tens of milliseconds
        int countIn = 0;                   // Count In's measures (0x50c), 0 with the metronome off
    };
    // What it records into: `take`, the sample's memory, and `ring`, at least ringFrames() frames of the type's channels
    struct Memory {
        int16_t* take = nullptr;
        long takeSamples = 0;
        int16_t* ring = nullptr;
    };

    // [FW 0x894a71e4] The Pre Trigger's frames, whole blocks and one more: 441 frames a step
    static long ringFrames(int preTrigger);
    static int channelsOf(int type) { return type < kMonoTypes ? 2 : 1; }

    // [FW 0x894a7100] The set-up's part of it: ready, nothing recorded.  The ring must be zeroes.  False, and no sampling
    // (state 5), where the memory is no longer than the ring.
    bool arm(const Setup& s, const Memory& m);
    // [FW 0x894a6a10] START, or the trigger: from ready to waiting for a trigger, counting in, or recording; from
    // waiting to recording; from the count-in, its end, to recording.  False in the other states.
    bool start();
    // [FW 0x894a6ad0] STOP: nothing more is taken.  finish() then puts the take together, on any thread.
    void stop();
    // [FW 0x894a7e20] A MIDI message by its status byte (v722): waiting, NOTE's trigger is a note-on of any channel and
    // MIDI's the sequencer's start (0xfa); recording on MIDI's, its stop (0xfc) is STOP
    void message(uint8_t status);
    // [FW 0x894a6e80] A block of the chip's words, kFrames × kWords
    void block(const int32_t* words);
    // [FW 0x894a7c90] The ring, oldest first, before what was recorded; once, after a stop
    void finish();

    State state() const { return state_; }
    long recorded() const { return recorded_; }          // [FW] +0x11c, without the ring's
    long frames() const { return recorded_ + ring_; }    // the take whole
    int channels() const { return channelsOf(setup_.type); }
    // [FW] +0x130…+0x13c: the most each word has reached since it was last read; words 0 and 1 the sound recorded
    int32_t peak(int word) const { return peak_[word]; }
    void clearPeaks();

private:
    void meter(int word, int32_t v);
    void take(const int32_t* words);     // [FW 0x894a7920] the block's samples and peaks, and LEVEL's trigger
    void put();                          // [FW 0x894a7b10] them into the ring or the take
    Setup setup_;
    Memory memory_;
    State state_ = State::none;
    long capacity_ = 0, recorded_ = 0;   // [FW] +0x118, +0x11c, in frames
    long ring_ = 0, ringAt_ = 0;         // [FW] +0x124, +0x128
    int32_t block_[2 * kFrames] = {};    // [FW] +0xc
    int32_t peak_[kWords] = {};
};
