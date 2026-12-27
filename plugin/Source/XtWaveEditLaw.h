#pragma once
// The twelve sample edits' law in our own words, for xt_waveedit alone (v726, XtWaveEditCheck.cpp): what
// HARDWARE_FIRMWARE.md {#sample-edit} says each does, written from the reading, to hold rom.2's EXECUTE as
// XtFwWaveEdit runs it to.
#ifdef XT_WAVEEDIT_MAIN
#include "XtFwWaveEdit.h"
#include <algorithm>

// A loop, its first and last frame
struct XtLawSpan {
    long start = 0, end = 0;
    bool operator==(const XtLawSpan&) const = default;
    XtLawSpan movedBy(long frames) const { return { start + frames, end + frames }; }
};
struct XtLawWave {
    int channels = 1;
    std::vector<int16_t> pcm;   // interleaved
    XtLawSpan forward, backward;
    long frames() const { return static_cast<long>(pcm.size()) / channels; }
    long last() const { return std::max(0L, frames() - 1); }
    XtLawSpan whole() const { return { 0, last() }; }
    bool operator==(const XtLawWave&) const = default;
};
// A wave of `pcm`, both loops all of it
XtLawWave xtLawWave(int channels, std::vector<int16_t> pcm);

struct XtLawCase {
    XtLawWave wave;
    std::optional<XtLawWave> clipboard, other;
    XtWaveEditOp op;
};
struct XtLawResult {
    XtLawWave wave;
    std::optional<XtLawWave> clipboard, other;
    long from = 0, to = 0, current = 0;
    XtWaveRefusal refused = XtWaveRefusal::none;
    void regionAt(long first, long frames) { from = first, to = first + frames; }   // Edit Start and End on what came in
};
XtLawResult xtWaveEditLaw(const XtLawCase& c);
#endif
