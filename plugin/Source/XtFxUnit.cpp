// The effects whole: the chip, its driver and the frame's way through (XtFxControl.h; moved from XtFxControl.cpp as it
// stood, v274).
#include "XtFxChip.h"
#include "XtFxControl.h"
#include <algorithm>
#include <climits>

// ------------------------------------------------------------------ the unit
XtFxUnit::XtFxUnit(const char* romPath, const XtFxImage& image)
    : chip_(std::make_unique<XtFxChip>()), control_(romPath, nullptr, image), frameGain_(image.frameGain),
      feedsUsb_(image.feedsUsb), dirInOut_(image.dirInOut) {}
XtFxUnit::~XtFxUnit() = default;

void XtFxUnit::settle() {
    XtFxChip& chip = *chip_;
    while (ok() && !control_.drained()) { control_.pump(); control_.service(chip); chip.runFrame(); }
}

int32_t XtFxUnit::truncated(float x) {
    // FTRC: toward zero, and to the limits past them.  This is on the XT's numbers: a frame's gain, a power of two, moves
    // no bits.  (The limits, spelled out, as a cast past them is undefined in C++.  An ARM host's cast happens to do the
    // same, so no check run here can show them missing; an Intel host's doesn't.)
    return x >= 2147483648.0f ? INT32_MAX : x <= -2147483648.0f ? INT32_MIN : (int32_t)x;
}

namespace {
// A bus word as the chip takes it: its top 24 bits, one shift for every word (toChip's and wordIn's, v696)
int32_t top24(int32_t i) {
    return i >> 8;
}
} // namespace

int32_t XtFxUnit::toChip(float x) {
    return top24(truncated(x));
}

void XtFxUnit::pushMain(const int32_t* lr, int frames) {
    mainFrames_ = std::clamp(frames, 0, 32);
    std::copy(lr, lr + 2 * mainFrames_, main_);
}

// [FW 0x894db3e0] MAIN L and R (words 0 and 1) with what was pushed for them added to the truncated word, as the SH-4's
// add does, before the chip takes its top 24 bits; every other word as toChip has it
int32_t XtFxUnit::wordIn(const float* f, unsigned w, int i) const {
    const int32_t word = truncated(f[w] * frameGain_);
    const bool onMain = w < 2 && i < mainFrames_;
    return top24(onMain ? xtBusAdd(word, main_[2 * i + (int)w]) : word);
}

float XtFxUnit::fromChip(int32_t word) { return (float)word * 0x1p-23f; }

void XtFxUnit::process(const float* frame, float* lr, int frames) {
    XtFxChip& chip = *chip_;
    const int32_t* in = in_.take(frames);                                         // the outside input's frames, zeros past what came
    for (int i = 0; i < frames; ++i) {
        control_.service(chip);
        const float* f = frame + 8 * i;
        for (unsigned w = 0; w < 8; ++w) chip.setGram(0x20 + 2 * w, wordIn(f, w, i));
        frameIn(in, i);
        chip.runFrame();
        frameBack(i);
        sampledBack(i);   // v721
        // what a program wrote at a slot reads one on, once the chip has rotated: the mix, and DIR where the image's joins it
        const float dirs = dirInOut_ ? 1.0f : 0.0f;   // v805
        lr[2 * i] = fromChip(chip.gram(0xa1)) + dirs * fromChip(chip.gram(0xa5));
        lr[2 * i + 1] = fromChip(chip.gram(0xa3)) + dirs * fromChip(chip.gram(0xa7));
    }
    mainFrames_ = 0;   // what was pushed for MAIN is this process()'s alone (v696)
}
