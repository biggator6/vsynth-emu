#pragma once
// The XT's two recorders of an arpeggio's pattern (v741; HARDWARE_FIRMWARE.md {#arp-record}) [MAN pp. 66-67]: Real Rec
// (rom.2's object 0x8987dc40), which plays the pattern round as RHYTHM and writes what is played into it on the
// arpeggio's own steps, and Step Rec (0x8987e9f8), which writes it at a cursor.  Both keep what each of the 16 lines
// is for: a note's or a controller's, or nobody's yet; with every line taken, a new note or controller isn't recorded.
// Checked against the firmware's own objects by xt_arp's recording section (XtArpRecorderCheck.cpp).  Real-time: no
// allocation, no locks.
#include "XtArpeggio.h"
#include "XtMetronome.h"
#include <array>
#include <cstdint>

// What a line is for and what is held on it, by the firmware's offsets
struct XtArpRecLine {
    static constexpr int kNone = -1;
    bool ctrl = false;            // +0xd35
    int number = kNone;           // +0xd45: the note or the controller
    int began = kNone;            // +0xd55: the step its held note is on
    int pending = kNone;          // +0xd66: a cell the next step takes
    bool ends = false;            // +0xd86: the note's end, which the next step takes
};

class XtArpRecorder {
public:
    enum class Mode : uint8_t { off, real, step };       // [FW 0x8987cef4]
    static constexpr int kLines = XtArpPattern::kLines, kNone = XtArpRecLine::kNone;
    static constexpr int kLateMs = 20;                   // [FW 0x89305920] later than this after a step: the next one's
    static constexpr int kCtrlBit = 0x80;                // a line's State, over its Note/CC

    // [FW 0x8930d990] A recording of `m` into `p`; `s` the patch's arpeggio, its Grid and End Point among it
    void start(Mode m, const XtArpPattern& p, const XtArpSettings& s);
    void stop();
    void setSettings(const XtArpSettings& s);            // [FW 0x8930c190] its part for these two
    // The pattern edited while it records, or another patch's (the plugin's own): the lines free till now, and
    // those whose State or Note/CC it changes, read from it; all where it is empty, as after ALL CLEAR
    // [FW 0x89304000]
    void put(const XtArpPattern& p);
    // [FW 0x893058c0] [FW 0x89305d70] A key, its velocity 1 to 127, and its release [FW 0x89305a90] [FW 0x89305ec0]
    void noteOn(int note, int velocity);
    void noteOff(int note);
    void controller(int number, int value);              // [FW 0x89305bf0] [FW 0x89305f00]
    void forward();                                      // [FW 0x89303da0] Step Rec's cursor, a key held or not
    void back();                                         // [FW 0x89306040] with no key held
    void tick(int32_t ticks);                            // a millisecond gone by, and the tempo clock's ticks in it

    Mode mode() const { return mode_; }
    bool playing() const { return mode_ == Mode::real; }
    bool stepping() const { return mode_ == Mode::step; }
    int step() const;                                    // [FW 0x89303f50] the step playing, or the cursor
    const XtArpPattern& pattern() const { return pattern_; }
    uint32_t changes() const { return changes_; }        // moves with each cell or line written
    XtArpeggio& player() { return player_; }             // what Real Rec plays: its messages for the sound
    XtMetronome& metronome() { return metronome_; }
    const std::array<XtArpRecLine, kLines>& lines() const { return lines_; }
    int held() const { return held_; }                   // +0xdb8

private:
    XtArpeggio player_;
    XtMetronome metronome_;
    XtArpPattern pattern_;
    std::array<XtArpRecLine, kLines> lines_;
    Mode mode_ = Mode::off;
    uint32_t changes_ = 0;
    int end_ = 0;                     // +0xb2: the End Point, the last step
    int cursor_ = 0;                  // +0xe3
    int held_ = 0;
    int64_t now_ = kLateMs + 1;       // the OS's milliseconds [FW 0x89301940]
    int64_t stepAt_ = 0;              // +0xd28: when the last step began

    void readLines();                                    // [FW 0x89305250]
    XtArpRecLine* lineFor(int number, bool ctrl);        // none: nullptr
    XtArpRecLine* lineToWrite(int number, bool ctrl);
    int indexOf(const XtArpRecLine& l) const { return static_cast<int>(&l - lines_.data()); }
    bool late() const { return now_ - stepAt_ > kLateMs; }
    int wrapped(int step) const { return step % (end_ + 1); }
    void write(int step, const XtArpRecLine& l, int cell);
    void clearTies(const XtArpRecLine& l, int from);
    void tieTo(XtArpRecLine& l, int to);                 // [FW 0x89305640]
    void stepBegan(int step);                            // [FW 0x89304d50]
    void lineStep(XtArpRecLine& l, int step);
    void layOut() { player_.setPattern(pattern_); }      // [FW 0x8930ca30]
};
