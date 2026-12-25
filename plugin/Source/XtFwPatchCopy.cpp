// The V-Synth's PATCH Copy and RHYTHM Copy: see XtFwPatchCopy.h (v736).
#include "XtFwPatchCopy.h"
#include "XtFiles.h"
#include "XtFirmware.h"
#include "XtFwMachine.h"
#include "XtSynthZones.h"
#include <algorithm>
#include <array>

using xtfile::fail;

namespace {
// [FW] each part's copy from a stored patch, XtCopyPart's order: (the part copied to, the source, its zone there, its unit)
constexpr std::array<uint32_t, kXtCopyParts> kCopy { 0x8947f680, 0x8947ede0, 0x8947f120, 0x8947f3f0, 0x8947f860,
                                                     0x8947f900, 0x8947f990, 0x8947fa40, 0x8947fb10 };
// [FW] the stored patch of a number, (the bank, the number); the part table, whose object's +0 is its flag, +4 its patch
constexpr uint32_t kStoredPatch = 0x89478680, kPartTable = 0x897a0fc8;
// A source as the routines read it: +4 whether it is a stored patch, +6 its number, +8 the zone, +9 the unit
constexpr uint32_t kIsStored = 4, kNumber = 6, kZone = 8, kUnit = 9;

constexpr uint32_t kTo = xtfw::kSamp, kFrom = xtfw::kSamp + 0x8000, kSource = xtfw::kSamp + 0x10000;
constexpr uint32_t kObject = kSource + 0x10, kPart = kSource + 0x20;
constexpr int kUnits = 2;
constexpr int kOctaveShift = 0x112, kRangeUpper = 0x124;   // [FW] zone 1's split, a zone an ID
constexpr int kOctave = 12, kTopKey = 127;

bool zoneThere(int zone) { return zone >= 0 && zone < kXtZones; }
bool unitThere(int unit) { return unit >= 0 && unit < kUnits; }
} // namespace

bool xtFwPatchCopy(std::vector<uint8_t>& store, const std::vector<uint8_t>& from, const XtPatchCopy& what,
                   std::string* why) {
    const auto patch = static_cast<size_t>(kXtPatchBytes);
    if (store.size() != patch || from.size() != patch) return fail(why, "a copy needs two patches");
    if (!zoneThere(what.fromZone) || !zoneThere(what.toZone)) return fail(why, "no such zone");
    if (!unitThere(what.fromUnit) || !unitThere(what.toUnit)) return fail(why, "no such OSC or COSM");
    xtfw::Machine m(xtFwRomPath());
    if (!m.ok) return fail(why, "no firmware image");
    Sh4& c = m.cpu;
    c.write(kTo, store.data(), patch);
    c.write(kFrom, from.data(), patch);
    c.wr32(kPartTable, kObject);
    c.wr8(kObject, 1);
    c.wr32(kObject + 4, kTo);
    c.wr8(kPart, 0);
    c.wr16(kSource + kIsStored, 1);
    c.wr16(kSource + kNumber, 1);
    c.wr8(kSource + kZone, static_cast<uint8_t>(what.fromZone));
    c.wr8(kSource + kUnit, static_cast<uint8_t>(what.fromUnit));
    c.hook(kStoredPatch, [](Sh4& s) { s.ret(kFrom); });
    const uint32_t routine = kCopy[static_cast<size_t>(what.part)];
    if (!c.call(routine, { kPart, kSource, static_cast<uint32_t>(what.toZone), static_cast<uint32_t>(what.toUnit) },
                xtfw::kStack))
        return fail(why, ("the firmware's copy failed: " + c.error()).c_str());
    c.read(kTo, store.data(), patch);
    return true;
}

int xtStoreZoneOf(const std::vector<uint8_t>& store, int key) {
    const int shifted = std::clamp(key + kOctave * xtPatchValue(store, kOctaveShift), 0, kTopKey);
    int zone = 0;
    while (zone < kXtZones - 1 && shifted > xtPatchValue(store, kRangeUpper + zone)) ++zone;
    return zone;
}
