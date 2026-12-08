#pragma once
// The WAVE page's NEXT NOTE (v690; the user's UI list for the next release: "return to zero or event forward/back when
// editing events in step or event mode", 2026-12-08): the STEP count the editor asks an OSC's next note to take, held
// for the audio thread, which takes it at a block's start, before the block's notes, into XtSynth::setStepCount.  One
// ask an OSC, the newest winning; none (-1) when nothing is asked.  Nothing locks or allocates.
#include <array>
#include <atomic>

class PluginNextEvent {
public:
    static constexpr int kOscs = 2;
    // Message thread: OSC `osc`'s next note to take `count` (0 the first step)
    void ask(int osc, int count) {
        if (osc >= 0 && osc < kOscs && count >= 0) asked_[(size_t)osc].store(count, std::memory_order_release);
    }
    // Audio thread: each OSC's ask, if it has one, given to `set(osc, count)` and gone
    template <class Set>
    void take(Set&& set) {
        for (int osc = 0; osc < kOscs; ++osc) {
            const int count = asked_[(size_t)osc].exchange(-1, std::memory_order_acq_rel);
            if (count >= 0) set(osc, count);
        }
    }

private:
    std::array<std::atomic<int>, kOscs> asked_ { { -1, -1 } };
};
