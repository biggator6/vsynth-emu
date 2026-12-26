#pragma once
// The arpeggio's recorders (XtArpRecorder.h) in XtSynth, between the message thread and the audio's (v741;
// HARDWARE_FIRMWARE.md {#arp-record}).  The page asks for a recording and its end, moves Step Rec's cursor and hands in
// a pattern edited meanwhile; the audio thread takes each at its next block, records the keys and controllers it plays,
// and shows the pattern back as it is written.  Nothing on the audio thread locks or allocates.
#include "XtArpPatternWords.h"
#include "XtArpRecorder.h"
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>

class XtArpRecording {
public:
    using Mode = XtArpRecorder::Mode;

    // ── The message thread ──
    // Real Rec, Step Rec or, `off`, their end.  `sound` the metronome's, the first one given kept; none: it is silent
    void ask(Mode m, const std::shared_ptr<const XtMetronomeSound>& sound = {});
    void move(int by) { moves_.fetch_add(by, std::memory_order_relaxed); }   // Step Rec's cursor
    void put(const XtArpPattern& p);          // the pattern as edited, or another patch's: recorded into from here
    Mode mode() const;                        // as asked, or as it is
    bool waiting() const { return asked_.load(std::memory_order_acquire) != kNothing; }   // not yet taken
    int step() const { return step_.load(std::memory_order_relaxed); }
    // Moves with what is recorded; and the pattern with it, false while one put in hasn't been taken
    uint32_t changes() const { return changes_.load(std::memory_order_acquire); }
    bool read(XtArpPattern& p) const;

    // ── The audio thread ──
    // What was asked, done, `p` and `s` the patch's pattern and settings now; true as a recording begins or ends
    bool take(const XtArpPattern& p, const XtArpSettings& s);
    bool on() const { return recorder_.mode() != Mode::off; }
    // A key and its release, and a controller, played as they are recorded [FW 0x8930af50].  A key already down isn't
    // recorded again, nor is a bank select [FW 0x8930aff0], nor the mode messages, which hosts send as they stop
    void noteOn(int note, int velocity);
    void noteOff(int note);
    void controller(int number, int value);
    void tick(int32_t ticks);                 // a millisecond's tempo ticks
    XtArpeggio& player() { return recorder_.player(); }
    void click(float* lr) { recorder_.metronome().addTo(lr, kClickLevel); }
    void panic();                             // its end, with no message sent

private:
    static constexpr int kNothing = -1;
    static constexpr int kClickLevel = 127;   // [FW 0x8930d9f0]
    void begin(Mode m, const XtArpPattern& p, const XtArpSettings& s);
    void follow(const XtArpSettings& s);
    void show();
    XtArpRecorder recorder_;                  // the audio thread's
    XtArpSettings given_;
    std::array<uint16_t, 8> keys_ {};         // the keys down, as the router's tracker has them
    uint32_t shown_ = 0, tookPut_ = 0;
    std::shared_ptr<const XtMetronomeSound> sound_;   // written before the first ask, never after
    ArpPatternWords recorded_, put_;
    std::atomic<int> asked_ { kNothing }, moves_ { 0 }, step_ { 0 };
    std::atomic<Mode> mode_ { Mode::off };
    std::atomic<uint32_t> changes_ { 0 }, puts_ { 0 }, taken_ { 0 };
};
