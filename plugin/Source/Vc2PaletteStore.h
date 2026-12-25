#pragma once
// The VC-2's Patch Palette in a project's "VC-2 Palette.s00" (v814; HARDWARE_FIRMWARE.md {#vc2-patch-palette}): 64
// entries, eight banks of eight, each a patch of the project by the Bank Select and Program Change that call it, and
// the mic setting that goes with it, packed by rom.4's own descriptors.  Any thread; nothing is read or put before
// rom.4's parameters are in (vc2LoadParams).
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

inline constexpr const char* kVc2PaletteFile = "VC-2 Palette.s00";   // [FW 0x89515fe0] its name in a project's folder
inline constexpr size_t kVc2PaletteBanks = 8, kVc2PaletteNumbers = 8;
inline constexpr size_t kVc2PaletteEntries = kVc2PaletteBanks * kVc2PaletteNumbers;

struct Vc2PaletteEntry {
    int patch = 0;   // the project's patch, from 1; 0 for none
    int mic = 1;     // the mic setting, 1 to 8
    bool operator==(const Vc2PaletteEntry&) const = default;
};
using Vc2PaletteKept = std::array<Vc2PaletteEntry, kVc2PaletteEntries>;   // bank by bank

// The messages a patch is called by, and back, as rom.4 has them [FW 0x89318a20]: Bank Select MSB 87, LSB 0 for patches
// 1 to 64 and from 1 on 128 each past those, the Program Change from 0
struct Vc2PatchCall {
    int msb = 0, lsb = 0, program = 0;
    bool operator==(const Vc2PatchCall&) const = default;
};
Vc2PatchCall vc2PatchCall(int patch);           // all 0, which calls none, for no patch or one past the last callable
int vc2PatchCalled(const Vc2PatchCall& call);   // 0 for none

// Out of a file's bytes; false for one that isn't such a file, `out` left as it was
[[nodiscard]] bool vc2PaletteRead(const std::vector<uint8_t>& file, Vc2PaletteKept& out);
// Into a file's bytes, over its own, everything else of it as it was; false as above, nothing written
[[nodiscard]] bool vc2PalettePut(const Vc2PaletteKept& kept, std::vector<uint8_t>& file);
