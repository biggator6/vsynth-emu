#pragma once
// The XT's metronome (v723; HARDWARE_FIRMWARE.md {#sampler-metronome}): rom.2's one object (0x89cf7eac), a timer on the
// tempo clock's ticks that starts a click each beat, an accent on a measure's first, and the audio task's 32 frames of
// it, for one take of the sampler, whose START and STOP it follows and whose Count In it counts.  Heard, never
// recorded: its owner adds it to the outs once what is recorded has been taken.  No JUCE, nothing locked or allocated.
#include "XtMetronomeSound.h"
#include "XtSampler.h"
#include <cstdint>
#include <memory>
#include <utility>

// Its state, for the arpeggio's check: heard, going, which click and where in it
struct XtMetronomeNow {
    bool mixed, on, accented;
    int place, frames;
};

class XtMetronome {
public:
    static constexpr int kFrames = XtSampler::kFrames;   // the audio task's block
    enum class Type : uint8_t { off, rec, always };      // Metro Type (0x50a)
    struct Setup {
        Type type = Type::off;
        uint8_t beats = 4;   // Beat's numerator (0x50e), 1 to 31
        uint8_t unit = 1;    // and its denominator (0x50f): 2, 4, 8, 16, 32
    };
    // [FW 0x894a7840] The sampler's set-up for a take of `measures` Count In: ALWAYS clicks from here.  No `sound`: silent
    void setUp(const Setup& s, int measures, std::shared_ptr<const XtMetronomeSound> sound);
    // The recorder has gone from `was` to `is`, by START, a trigger or STOP
    void follow(XtSampler::State was, XtSampler::State is);

    // [FW 0x8930eb00] [FW 0x894daef0] `ticks` of the tempo clock passed, 480 a quarter, a millisecond's at a time; true
    // when the measures counted in have gone by: the recorder is to start here
    bool tick(int32_t ticks);
    // The arpeggio's while Real Rec runs (v741): heard from here, quiet until its first beat [FW 0x894da750];
    // each beat as its step begins [FW 0x894da9f0]; and quiet again.  hold() with nothing going
    void hold(std::shared_ptr<const XtMetronomeSound> sound) { sound_ = std::move(sound); }
    void open();
    void beat(bool accented);
    void close() { mixed_ = false; }
    XtMetronomeNow now() const { return { mixed_, on_, accented_, place_, frames_ }; }

    // [FW 0x894dab5a] The next block's click at Metronome Level (0x50b), mono, in the bus's units; false when silent
    bool block(int32_t* out, int level);
    // The same added to the outs, L then R a frame, at the level the preview's words reach MAIN at
    // (XtSynthOut.cpp)
    void addTo(float* lr, int level);

private:
    void start();                          // [FW 0x894da820] [FW 0x894da850]
    bool click();                          // [FW 0x894daef0]
    void sound(bool accented);             // which click plays, from its start
    Setup setup_;
    std::shared_ptr<const XtMetronomeSound> sound_;
    int measures_ = 0;                     // [FW 0x894a6a66] the recorder's +0x1a8
    bool mixed_ = false;                   // [FW 0x89cf7e94] the audio task has it
    bool on_ = false;                      // [FW] +0x1c, and +0x20, which goes with it
    bool accented_ = true;                 // [FW] +0x2c, which click
    int place_ = 0;                        // [FW] +0x3c
    int frames_ = XtMetronomeSound::kAccentFrames;   // [FW 0x894da7e0] +0x40: an accent begins with START, then its tick
    int beat_ = 0;                         // [FW] +0x44, in the measure
    int left_ = 0;                         // [FW 0x894a6710] the recorder's +0x1ac: accents before it starts
    int64_t now_ = 0;                      // [FW 0x898586f0]
    int64_t next_ = 0;                     // [FW] +0x50, when the next click is due
};
