#pragma once
// The effects' own state in the processor (v739, out of PluginProcessor.h as it stood, which was at the kit's line
// limit): the chip and its driver, their control thread, and the effects' values that aren't parameters.
#include "XtFxControl.h"
#include <juce_core/juce_core.h>
#include <atomic>
#include <climits>
#include <memory>
#include <mutex>

struct PluginFxState {
    static constexpr int kIds = 0x8d0, kNoEdit = INT_MIN;
    PluginFxState() {
        for (auto& e : edits) e.store(kNoEdit, std::memory_order_relaxed);
    }
    // The effect chip and its driver, made the first time the Effects switch is on.  They cost a core's share and some
    // memory, so not before.
    std::unique_ptr<juce::Thread> thread;
    std::unique_ptr<XtFxUnit> unit;
    std::mutex lock;                         // one control thread at a time: its own, or a test's
    juce::String rom;                        // under lock
    std::atomic<bool> running { false };
    bool manual = false;
    std::atomic<bool> patchPending { false };  // a saved state came back: all of it, as a patch change
    std::atomic<int> edits[kIds];
};
