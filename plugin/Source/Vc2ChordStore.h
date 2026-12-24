#pragma once
// The VC-2's Multi Chord Memory in a project's "VC-2 System.s00" (v809; HARDWARE_FIRMWARE.md {#vc2-chord-file}): the
// Grid and the twelve chords, in the system record rom.4 writes there whole.  The Switch and Hold aren't in it.
// Any thread; nothing is read or put before rom.4's parameters are in (vc2LoadParams).
#include "Vc2ChordMemory.h"
#include <cstdint>
#include <vector>

inline constexpr const char* kVc2SystemFile = "VC-2 System.s00";   // [FW 0x89515f90] its name in a project's folder

struct Vc2ChordsKept {
    Vc2Chords chords;
    int grid = 0;
    bool operator==(const Vc2ChordsKept&) const = default;
};

struct Vc2System;
void vc2ChordsInto(Vc2System& system, const Vc2Chords& chords);   // the twelve written over a system's own

// Out of a file's bytes; false for one that isn't such a file, `out` left as it was
[[nodiscard]] bool vc2ChordsRead(const std::vector<uint8_t>& file, Vc2ChordsKept& out);
// Into a file's bytes, over its own, everything else of it as it was; false as above, nothing written
[[nodiscard]] bool vc2ChordsPut(const Vc2ChordsKept& kept, std::vector<uint8_t>& file);
