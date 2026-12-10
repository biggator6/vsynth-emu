#pragma once
// The XT's sample PREVIEW as its SAMPLE Encode screen plays it (v696; HARDWARE_FIRMWARE.md {#wave-preview}): rom.2's one
// preview player (0x89ce8e84), started from Current to the next event, rendered a block at a time by the audio task
// before the tones, and added into the block's MAIN L and R as int32 words after the bus is truncated, before the block
// goes to the effect chip.  A port of the real-time part, mode 0 (a wave in sample memory) and the Encode screen's
// state 3 (play to an end) alone, which xt_preview (XtPreviewCheck.cpp) holds to the firmware's.  No JUCE, nothing
// locked or allocated.
#include <cstdint>

class XtPreview {
public:
    static constexpr int kFrames = 32;   // [FW 0x894a599e] the audio task's block, the render's 32 frames
    // The wave's sample memory as the start's getters give it (0x8949e740 stereo, 0x8949e790 frames, 0x8949ed70(wave, 0)
    // its first chunk): int16 frames, L then R a frame when stereo
    struct Wave {
        const int16_t* samples = nullptr;
        int channels = 1;
        long frames = 0;
    };

    // [FW 0x894a55d0] The Encode screen's start: the wave's frames and samples taken, the place `from`, the end `to`
    // held to the frames (signed), playing; the buffer cleared and the flag up (0x894da700(1)).  False, nothing changed,
    // for a wave with no frames or no samples, as the firmware returns 0 there.
    bool start(const Wave& w, long from, long to);
    // [FW 0x894a58d0 → 0x894a5f60] A stop, the screen's second press or the end: the flag down (0x894da700(0)),
    // finished (state 7), whatever it was doing.
    void stop();
    // [FW 0x894daac0's 0x894a5900] The audio task's block: while the flag is up, 32 frames into the buffer, each the
    // sample at the place shifted up 12, a mono wave's on both sides, the place on one, then the update (0x894a6040),
    // whose stop at the end leaves the flag down for the mix (the block it ends in is never heard).
    void block();
    // [FW 0x894db3e0] Whether the mix adds the buffer this block (the flag, as the block left it), and the buffer: int32
    // L then R a frame, in the XT's bus words
    bool heard() const { return flag_; }
    const int32_t* words() const { return buf_; }
    // [FW 0x894db3e0] The mix on a block of the bus's int32 words, 8 a frame: the buffer added to MAIN L and R (words 0
    // and 1) while the flag is up, wrapping as the SH-4's add does.  xt_preview's; the sink adds them as it truncates
    // (XtBusSink::pushMain).
    void mix(int32_t* block) const;
    // What the Encode screen draws (0x8943e2bc): the line at the place while it plays (states 2 to 4), else at Current
    bool playing() const { return state_ == State::playing; }
    long place() const { return pos_; }

private:
    // [FW] +0x18: 1 a wave given, 3 playing to the end (the Encode screen's), 7 finished (the screen's update turns it
    // back to 1, 0x8943e300, so the next press starts)
    enum class State { idle, playing, finished };
    void update();   // [FW 0x894a6040] state 3's: at or past the end, the stop
    Wave w_;
    long pos_ = 0, end_ = 0;   // [FW] +0x40, +0x30
    State state_ = State::idle;
    bool flag_ = false;        // [FW] 0x89cf7e78 + 0x18
    int32_t buf_[2 * kFrames] = {};   // [FW] 0x89cf78f8
};
