// The XT's sample PREVIEW as its SAMPLE Encode screen plays it (XtPreview.h, v696; HARDWARE_FIRMWARE.md {#wave-preview})
#include "XtPreview.h"
#include "XtBus.h"
#include <algorithm>
#include <iterator>

namespace {
constexpr int kSampleShift = 12;   // [FW 0x894a59b8] each sample shifted up 12 into the bus's int32 words
constexpr int kBlockWords = 8;     // [FW 0x894db4ee] the block's words a frame, MAIN L and R its first two
}

bool XtPreview::start(const Wave& w, long from, long to) {
    if (w.frames <= 0 || !w.samples) return false;   // [FW 0x894a561c] no frames, or no sample memory: 0, nothing started
    w_ = w;
    pos_ = from;                                     // [FW 0x894a5652] +0x40, not held to the wave
    end_ = w.frames >= to ? to : w.frames;           // [FW 0x894a5656] +0x30, the end held to the frames
    state_ = State::playing;                         // [FW 0x894a5666] state 3
    std::fill(std::begin(buf_), std::end(buf_), 0);  // [FW 0x894da700(1)] the buffer cleared, the flag up
    flag_ = true;
    return true;
}

void XtPreview::stop() {
    flag_ = false;               // [FW 0x894a5f68] 0x894da700(0)
    state_ = State::finished;    // [FW 0x894a6028] state 7, whatever it was
}

// [FW 0x894a6040] state 3: a stop once the place is at or past the end, signed
void XtPreview::update() {
    if (state_ == State::playing && pos_ >= end_) stop();
}

// [FW 0x894a5900] Mode 0's frames, mono (+0x20 not 1) or stereo, forward (+0x44 0: only the loop previews turn it).
// After a stop the firmware renders the block's other frames on past the end, into a buffer the mix never adds; here
// they're left as they were, and the place where the stop left it.  A place outside the wave reads nothing here where
// the firmware reads whatever is there: the Encode screen's Current is always in the wave, and a place past the end
// stops in its first frame, so that block is never heard either.
void XtPreview::block() {
    if (!flag_ || state_ != State::playing) return;   // [FW 0x894dab4a] the flag; [FW 0x894a5918] states 1 and 7 render nothing
    const int ch = w_.channels == 2 ? 2 : 1;
    for (int i = 0; i < kFrames && state_ == State::playing; ++i) {
        const bool inside = pos_ >= 0 && pos_ < w_.frames;
        const int16_t* s = inside ? w_.samples + (long)ch * pos_ : nullptr;
        const int32_t l = s ? s[0] : 0, r = s ? s[ch - 1] : 0;   // [FW 0x894a5a42] a mono wave's sample on both sides
        buf_[2 * i] = (int32_t)((uint32_t)l << kSampleShift);
        buf_[2 * i + 1] = (int32_t)((uint32_t)r << kSampleShift);
        ++pos_;                                       // [FW 0x894a5a5a] +0x40 on one
        update();
    }
}

void XtPreview::mix(int32_t* block) const {
    if (!flag_) return;   // [FW 0x894db4f0]
    for (int i = 0; i < kFrames; ++i)
        for (int side = 0; side < 2; ++side)
            block[kBlockWords * i + side] = xtBusAdd(block[kBlockWords * i + side], buf_[2 * i + side]);
}
