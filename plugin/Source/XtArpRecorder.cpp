// The XT's Real Rec and Step Rec, begun and ended, and the lines they write (XtArpRecorder.h, v741;
// HARDWARE_FIRMWARE.md {#arp-record})
#include "XtArpRecorder.h"
#include <algorithm>

namespace {
constexpr int kTie = 1;                             // a cell of 1
constexpr int kRhythm = 5;                          // [FW 0x8930c326] Real Rec plays as RHYTHM, whatever the Motif
constexpr int kPlayKey = 10, kPlayVelocity = 127;   // [FW 0x8930d9f0] [FW 0x8930da1e] the key that sets it going

// A line's State and Note/CC as the pattern has them
uint8_t stateOf(int number, bool ctrl) {
    return static_cast<uint8_t>((ctrl ? XtArpRecorder::kCtrlBit : 0) | number);
}
}

void XtArpRecorder::start(Mode m, const XtArpPattern& p, const XtArpSettings& s) {
    stop();
    pattern_ = p;
    lines_.fill({});
    held_ = 0;
    cursor_ = 0;
    readLines();
    ++changes_;
    mode_ = m;
    layOut();
    setSettings(s);
    if (!playing()) return;
    metronome_.open();
    player_.noteOn(kPlayKey, kPlayVelocity);
}

void XtArpRecorder::stop() {
    if (playing()) {
        metronome_.close();
        player_.stop();
        player_.noteOff(kPlayKey);
    }
    mode_ = Mode::off;
}

void XtArpRecorder::setSettings(const XtArpSettings& s) {
    XtArpSettings played = s;
    played.on = true;
    played.motif = kRhythm;
    player_.setSettings(played);
    end_ = s.endPoint;
}

void XtArpRecorder::put(const XtArpPattern& p) {
    pattern_ = p;
    const auto empty = [](const auto& cells) { return std::ranges::count(cells, 0) == kLines; };
    if (std::ranges::all_of(p.cell, empty)) lines_.fill({});
    for (XtArpRecLine& l : lines_)
        if (p.line[indexOf(l)] != stateOf(l.number, l.ctrl)) l = {};
    readLines();
    ++changes_;
    layOut();
}

int XtArpRecorder::step() const {
    return stepping() ? cursor_ : player_.step;
}

// A line with anything in it, a tie or a step past the End Point too, is its State's and Note/CC's; the rest are free
void XtArpRecorder::readLines() {
    for (int line = 0; line < kLines; ++line) {
        const auto filled = [line](const auto& cells) { return cells[line] > 0; };
        if (std::ranges::none_of(pattern_.cell, filled)) continue;
        XtArpRecLine& l = lines_[static_cast<size_t>(line)];
        if (l.number != kNone) continue;
        l.ctrl = (pattern_.line[line] & kCtrlBit) != 0;
        l.number = pattern_.line[line] & (kCtrlBit - 1);
    }
}

// The line that is this note's or controller's, the last of them
XtArpRecLine* XtArpRecorder::lineFor(int number, bool ctrl) {
    const auto its = [=](const XtArpRecLine& l) { return l.number == number && l.ctrl == ctrl; };
    const auto found = std::find_if(lines_.rbegin(), lines_.rend(), its);
    return found == lines_.rend() ? nullptr : &*found;
}

// Its own line, or the first free one made its own: State and Note/CC written.  None with all 16 taken
XtArpRecLine* XtArpRecorder::lineToWrite(int number, bool ctrl) {
    if (XtArpRecLine* own = lineFor(number, ctrl)) return own;
    const auto free = std::ranges::find(lines_, kNone, &XtArpRecLine::number);
    if (free == lines_.end()) return nullptr;
    free->number = number;
    free->ctrl = ctrl;
    pattern_.line[indexOf(*free)] = stateOf(number, ctrl);
    return &*free;
}

void XtArpRecorder::write(int step, const XtArpRecLine& l, int cell) {
    pattern_.cell[step][indexOf(l)] = static_cast<uint8_t>(cell);
    ++changes_;
}

// A note's end: the ties an earlier pass left from `from` on go, to the first cell that isn't one
void XtArpRecorder::clearTies(const XtArpRecLine& l, int from) {
    for (int s = from; pattern_.cell[wrapped(s)][indexOf(l)] == kTie; ++s) write(wrapped(s), l, 0);
}

// Step Rec's release: its note tied from the step after its own to the cursor
void XtArpRecorder::tieTo(XtArpRecLine& l, int to) {
    const int began = l.began;
    const int ties = to < began ? end_ - began + to + 1 : to - began;
    for (int n = 1; n <= ties; ++n) write(wrapped(began + n), l, kTie);
    l.began = kNone;
    clearTies(l, to + 1);
}
