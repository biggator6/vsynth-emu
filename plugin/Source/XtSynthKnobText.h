// XtSynth's knobs from a settings text, where the XtSynth command line (XtSynthCliCosm.cpp) and PluginTest read the
// same form (v674: each held its own copy).
#pragma once
#include "XtSynthControls.h"
#include <cstdio>

// A Side Band Filter's knobs.  `which` 0, the 1st: "hpf,lpf,lpfKf,subDetune,octave,detune,detuneLfo,detuneOwn,
// detuneEnv,width,widthKf,widthLfo,widthOwn,widthEnv"; 1, the 2nd: "q,lpf,lpfKf,octave,…", with no subDetune.
// What the text leaves out keeps its value.
inline void xtSideBandFromText(const char* e, int which, XtControls::Cosm::SideBand& b) {
    if (which == 0) {
        std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", &b.hpf, &b.lpf, &b.lpfKf, &b.subDetune, &b.octave,
                    &b.detune, &b.detuneLfo, &b.detuneOwn, &b.detuneEnv, &b.width, &b.widthKf, &b.widthLfo, &b.widthOwn,
                    &b.widthEnv);
        return;
    }
    std::sscanf(e, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", &b.q, &b.lpf, &b.lpfKf, &b.octave, &b.detune, &b.detuneLfo,
                &b.detuneOwn, &b.detuneEnv, &b.width, &b.widthKf, &b.widthLfo, &b.widthOwn, &b.widthEnv);
}
