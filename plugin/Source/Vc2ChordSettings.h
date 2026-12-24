#pragma once
// What the VC-2's Multi Chord Memory is asked for (v808): the Switch, Hold, the Grid and the twelve chords from rom.4's
// system areas, and from the patch its arpeggio's settings, its pattern and its Patch Category, as rom.4's loaders read
// them (0x8930ce30, 0x8930d170, 0x8930d340, 0x8930d520, 0x8930bbf0, 0x893045c0).  The patch's own Arpeggio Switch, Hold,
// Motif and Grid count for nothing on the VC-2.  Checked against those loaders by xt_vc2chord.
#include "Vc2ChordMemory.h"
#include "Vc2SystemStore.h"
#include "XtArpeggio.h"
#include <cstdint>
#include <vector>

// [FW] system D's Switch and Hold; the system's Grid, and the chords' first note, from which each note is two IDs on
inline constexpr int kVc2ChordSwitch = 0x37, kVc2ChordHold = 0x38, kVc2ChordGrid = 0xbd, kVc2ChordFirst = 0xc0;

// The ID of a key name's nth note, both from 0
constexpr int vc2ChordId(size_t name, size_t n) {
    return kVc2ChordFirst + 2 * static_cast<int>(name * Vc2Chords::kNotes + n);
}

struct Vc2ChordAsked {
    XtArpSettings settings;
    XtArpPattern pattern;
    Vc2Chords chords;
    int patchCategory = 0;
};

// `store` the patch's kVc2StoreBytes, or empty for every ID's default
Vc2ChordAsked vc2ChordAsked(const std::vector<uint8_t>& store, const Vc2System& system);
Vc2Chords vc2ChordsOf(const Vc2System& system);
