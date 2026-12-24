#pragma once
// What the checks of a session's own VC-2 waves share (v810): VSynthEmuArpPluginTest's Vc2WavesKeptTest.cpp and
// VSynthEmuVc2PlayTest's Vc2PlayWaves.cpp.
#include "../Source/PluginProcessor.h"
#include <juce_core/juce_core.h>

inline PluginVc2Waves& ownWavesOf(VSynthEmuProcessor& p) { return p.vc2Play().ownWaves(); }

// The control thread ticked by hand till the session's waves are in and none are on their way, a minute at most; the
// library then
inline PluginVc2Waves::Now wavesSettled(VSynthEmuProcessor& p) {
    constexpr int kStepMs = 10, kMostSteps = 6000;
    p.vc2Play().tick();   // a session's that waited starts here
    for (int k = 0; k < kMostSteps; ++k) {
        const PluginVc2Waves::Now n = ownWavesOf(p).now();
        if (n.ready && !n.loading) break;
        juce::Thread::sleep(kStepMs);
        p.vc2Play().tick();
    }
    p.vc2Play().tick();   // and the part made on them
    return ownWavesOf(p).now();
}
