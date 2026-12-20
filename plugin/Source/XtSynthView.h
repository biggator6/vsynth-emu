#pragma once
// What the editor shows of the synth's modulation (v464; research/NEXT_ISSUES.md item 2, the user's d-5: a modulator as
// a ring beside the knob, the knob saying what's stored): the newest note's Matrix sums by slot and Multi Step
// Modulator terms by destination, as its last conversion pass left them (XtVoice::mx and msm), which XtSynth's
// converters add to the knobs (XtSynthKnobs.cpp, XtSynthEnvKnobs.cpp).  The audio thread takes them after each block;
// the editor reads them on its timer.  A sounding note is one not yet let go, else the newest still sounding; none, no
// note.  Only the panel's zone's notes (v682): the knobs and the wave the editor shows are that zone's.  It reads XtSynth's
// voices (a friend) and changes nothing; and (v700) its Time Trip pad's finger, for the editor's pad, and (v712) the
// host's tempo, for its Tempo box.  No JUCE.
#include "XtMsm.h"
#include "XtOsc.h"
#include <atomic>
#include <cstdint>
#include <optional>

class XtSynth;

class XtSynthView {
public:
    // Audio thread, after a render; or none sounding, for a block the players didn't play
    void take(const XtSynth& s);
    void none();
    // Any thread
    bool sounding() const { return sounding_.load(std::memory_order_acquire); }
    int matrix(int slot) const { return mx_[slot].load(std::memory_order_relaxed); }
    int msm(int dest) const { return msm_[dest].load(std::memory_order_relaxed); }
    // v485, the WAVE page's playhead: where in OSC 1's or 2's wave the newest note plays, in frames; -1 for none
    int32_t frame(int osc) const { return frame_[osc].load(std::memory_order_relaxed); }
    // v690, the WAVE page's NEXT NOTE: the panel's zone's STEP count for OSC 1 or 2, which the next note there takes
    int steps(int osc) const { return steps_[osc].load(std::memory_order_relaxed); }
    // v700, the Time Trip pad's finger as the synth's pad has it, whatever plays: the host's controllers', the
    // editor's pad's and the Time Trip knob's alike; none lifted, and none for a block the players didn't play
    std::optional<XtTripPad::Finger> padFinger() const;
    // v712: the tempo the host tells, whatever plays: each block's from the audio thread, one with none (0) keeping the
    // last as XtSynth::hostClock does; 0 before any
    void hostTempo(double bpm) { if (bpm > 0.0) hostTempo_.store((float)bpm, std::memory_order_relaxed); }
    float hostTempo() const { return hostTempo_.load(std::memory_order_relaxed); }

private:
    static constexpr int kOscs = 2;
    static constexpr int kPadShift = 8, kPadMask = 0xff;   // the finger's word: X above, Y below; 0 none
    std::atomic<int> pad_ { 0 };
    std::atomic<float> hostTempo_ { 0.0f };
    std::atomic<int32_t> frame_[kOscs] { -1, -1 };
    std::atomic<int> steps_[kOscs] { 0, 0 };
    std::atomic<bool> sounding_ { false };
    std::atomic<int16_t> mx_[kXtMatrixSlots] {};
    std::atomic<int16_t> msm_[kXtMsmDests] {};
};
