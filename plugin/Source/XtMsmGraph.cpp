// The Multi Step Modulator's menu on a track's graph: see XtMsmGraph.h (v742).
#include "XtMsmGraph.h"
#include <algorithm>
#include <functional>

namespace {
void reset(XtMsmGraph& g) { g.fill(0); }                                               // [FW 0x893f1504]
void invert(XtMsmGraph& g) { std::ranges::transform(g, g.begin(), std::negate {}); }   // [FW 0x893f1530]
void reverse(XtMsmGraph& g) { std::ranges::reverse(g); }                               // [FW 0x893f1570]
void shiftRight(XtMsmGraph& g) { std::rotate(g.begin(), g.end() - 1, g.end()); }       // [FW 0x893f15d0]
void shiftLeft(XtMsmGraph& g) { std::rotate(g.begin(), g.begin() + 1, g.end()); }      // [FW 0x893f1640]
} // namespace

const std::array<XtMsmGraphEdit, kXtMsmGraphEdits> kXtMsmGraphMenu { {
    { "Reset Value", reset }, { "Invert Value", invert }, { "Reverse Value", reverse },
    { "Shift Value R", shiftRight }, { "Shift Value L", shiftLeft },
} };
