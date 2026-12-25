// xt_files' RHYTHM Init (v735; XtFwPatchInit.h's xtFwKitInit), XT_FILES_MAIN only.  The window's own EXECUTE (0x893c5ac0)
// run with a Rhythm Kit's five parts holding an image patch: each slot's part must be xtFwKitInit's byte for byte, the
// other eleven as they were, and the patch's change asked for each of the five in turn; CANCEL moves nothing.  Then what
// it is for: each key of a slot's octave plays a zone of its own, by the store's own splits and Octave Shift.
#ifdef XT_FILES_MAIN
#include "XtFwPatchInit.h"
#include "XtInitWindow.h"
#include <algorithm>
#include <cstdio>
#include <set>

namespace {
constexpr uint32_t kOnKitButton = 0x893c5ac0;               // [FW] the window's button callback
const std::vector<int> kKitParts { 0, 12, 13, 14, 15 };     // [FW 0x897a0f7a]
constexpr int kScreen = 6;
constexpr int kOctaveShift = 0x112, kRangeUpper = 0x124;    // [FW] zone 1's, a zone an ID
constexpr int kKitFirst = 36, kOctaveKeys = 12;             // [FW 0x897a0f58]

// The zone `key` plays by a store's splits: the first whose Range Upper it isn't over
int zoneAt(const std::vector<uint8_t>& store, int key) {
    int zone = 0;
    while (zone < kXtZones - 1 && key > xtPatchValue(store, kRangeUpper + zone)) ++zone;
    return zone;
}

// How many zones the twelve keys of slot `slot` play
size_t zonesOfOctave(const std::vector<uint8_t>& store, int slot) {
    std::set<int> zones;
    const int shift = kOctaveKeys * xtPatchValue(store, kOctaveShift);
    for (int k = 0; k < kOctaveKeys; ++k)
        zones.insert(zoneAt(store, kKitFirst + slot * kOctaveKeys + k + shift));
    return zones.size();
}
} // namespace

int xtKitInitCheck(const XtDiskImage& disk, bool first) {
    XtKitPatches init;
    std::string why;
    if (!xtFwKitInit(init, &why)) {
        std::printf("kit init: the RHYTHM Init failed: %s\n", why.c_str());
        return 1;
    }
    const std::vector<uint8_t> over = xtInitImagePatch(disk);
    XtInitWindow w(kOnKitButton, over, kKitParts), cancel(kOnKitButton, over, kKitParts);
    std::vector<std::vector<uint8_t>> was;
    for (int part = 0; w.ok && part < XtInitWindow::kParts; ++part) was.push_back(w.store(part));
    const bool ran = w.ok && !over.empty() && w.press(XtInitWindow::kExecute);
    long executed = ran ? 0 : -1, othersMoved = 0, reads = 0;
    size_t zones = 0;
    for (int part = 0; ran && part < XtInitWindow::kParts; ++part)
        if (std::ranges::find(kKitParts, part) == kKitParts.end())
            othersMoved += xtfile::storeBytesApart(w.store(part), was[static_cast<size_t>(part)]);
    for (size_t slot = 0; slot < init.size(); ++slot) {
        if (ran) executed += xtfile::storeBytesApart(w.store(kKitParts[slot]), init[slot].store);
        reads += xtPatchCheckStore(init[slot], first).different;
        zones += zonesOfOctave(init[slot].store, static_cast<int>(slot));
    }
    const bool asked = w.asked.executed(kScreen, kKitParts);
    const bool cancelled = cancel.ok && cancel.press(XtInitWindow::kCancel) && cancel.asked.cancelled();
    long cancelMoved = 0;
    for (const int part : kKitParts) cancelMoved += cancelled ? xtfile::storeBytesApart(cancel.store(part), over) : 1;
    const size_t keys = init.size() * kOctaveKeys;
    const int wrong = (executed != 0) + (othersMoved != 0) + !asked + (cancelMoved != 0) + (reads != 0)
                      + (zones != keys);
    if (first && !asked) w.asked.say("kit init: EXECUTE");
    std::printf("kit init: EXECUTE (0x893c5ac0) on a kit's five parts over an image patch against xtFwKitInit, "
                "%ld bytes different, the other parts' %ld moved, the changes asked %s; CANCEL %ld bytes moved; "
                "%zu keys on %zu zones; %ld values different from the firmware's reads; %d wrong\n",
                executed, othersMoved, asked ? "for the five" : "wrongly", cancelMoved, keys, zones, reads, wrong);
    return wrong;
}
#endif
