#pragma once
// A Multi Step Modulator track's graph, its sixteen steps, and what the XT's menu on it does (v742;
// HARDWARE_FIRMWARE.md {#msm-graph}; the manual's p. 84).  Each works on all sixteen, whatever the End
// Point.  Checked against the firmware's own menu by xt_msm's graphs section (XtMsmGraphCheck.cpp).
#include <array>

constexpr int kXtMsmGraphSteps = 16, kXtMsmPresetGraphs = 16;
using XtMsmGraph = std::array<int, kXtMsmGraphSteps>;   // each -63 to +63

struct XtMsmGraphEdit {
    const char* name;             // the menu's
    void (*run)(XtMsmGraph&);
};
// Reset, Invert, Reverse, Shift R and Shift L, in the menu's order [FW 0x893f1480]
constexpr int kXtMsmGraphEdits = 5;
extern const std::array<XtMsmGraphEdit, kXtMsmGraphEdits> kXtMsmGraphMenu;

// "Preset Graph Pattern"'s sixteen, read from the user's rom.2 with the tracks' tables (xtMsmLoadTables)
const XtMsmGraph& xtMsmPresetGraph(int n);
