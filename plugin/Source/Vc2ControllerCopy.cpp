// The VC-2's Patch Controller Copy by rom.4: see Vc2ControllerCopy.h (v804).  Every address is rom.4's.
#include "Vc2ControllerCopy.h"
#include "Sh4Interp.h"
#include "Vc2PatchFile.h"
#include "Vc2PatchStore.h"
#include "XtFwMachine.h"
#include <algorithm>
#include <memory>

namespace {

constexpr uint32_t kPage = 0x8944faa0, kExecute = 16;   // [FW] the window's (page, event); its Execute's event
constexpr uint32_t kBusyAt = 0x10, kCategoryAt = 0x14;  // [FW] the page's: a copy under way, the Patch Category
constexpr uint32_t kBank = 0x899613e8, kCountAt = 4;    // [FW] the patches' bank: its base, its count (a halfword)
constexpr size_t kBankSlots = 512;                      // [FW] as many as the bank holds
constexpr uint32_t kCell = 0x8940f1c0;                  // [FW] (ID, zone, line) → the value a window's cell shows
constexpr int kFrom = 0x13ff, kTo = 0x1400;             // [FW] the window's own cells, patches from 1
constexpr int kCategory = 0x12c;                        // [FW] Patch Category
constexpr uint32_t kTask = 0x8992e208;                  // [FW] the task record whose lock a store's write takes
// [FW] what the copy tells the rest of the XT, none of it a store's: its message and the wait after it, the window's
// redraw, the bank's save begun, the lock and its release
constexpr uint32_t kTold[] = { 0x894095a0, 0x893f38f0, 0x8940c220, 0x8931ac40, 0x893018b0, 0x893018c0 };
constexpr uint32_t kPageRoom = xtfw::kEv, kTaskRoom = kPageRoom + 0x100, kSlots = xtfw::kSamp;
constexpr uint8_t kLoaded = 0;   // [FW] a slot's state, its first byte: a patch in it (2 is INIT PATCH, passed over)

bool fail(std::string* why, const std::string& what) {
    if (why) *why = what;
    return false;
}

uint32_t bankPatchAt(size_t k) { return kSlots + (uint32_t)(k * (size_t)kVc2StoreBytes); }

// The window open on `source`, FROM the bank's first patch TO its last
void openCopyWindow(Sh4& c, const std::vector<uint8_t>& source, size_t patches) {
    c.wr32(kBank, kSlots);
    c.wr16(kBank + kCountAt, (uint16_t)patches);
    c.wr32(kTask, kTaskRoom);
    c.wr32(kPageRoom + kBusyAt, 0);
    c.wr16(kPageRoom + kCategoryAt, (uint16_t)xtStoreValue(vc2Store(), source, kCategory));
    for (const uint32_t at : kTold) c.hook(at, [](Sh4& s) { s.ret(0); });
    c.hook(kCell, [&source, patches](Sh4& s) {
        const int id = (int16_t)s.r[4];
        const bool stored = id < kFrom;
        s.ret(stored ? (uint32_t)xtStoreValue(vc2Store(), source, id) : id == kTo ? (uint32_t)patches : 1u);
    });
}
} // namespace

bool vc2ControllerCopy(const std::vector<uint8_t>& source, std::vector<std::vector<uint8_t>>& into, std::string* why) {
    const auto patchSized = [](const std::vector<uint8_t>& s) { return s.size() == (size_t)kVc2StoreBytes; };
    if (!patchSized(source) || !std::ranges::all_of(into, patchSized)) return fail(why, "not a VC-2 patch's store");
    if (into.empty()) return true;
    if (into.size() > kBankSlots) return fail(why, "more patches than the VC-2's bank holds");
    const auto cpu = std::make_unique<Sh4>();
    if (!vc2PatchFilesLoaded() || !cpu->loadRom(vc2PatchFilesRom().c_str())) return fail(why, "rom.4 can't be read");
    xtfw::forCalls(*cpu);
    for (size_t k = 0; k < into.size(); ++k) {
        cpu->write(bankPatchAt(k), into[k].data(), into[k].size());
        cpu->wr8(bankPatchAt(k), kLoaded);
    }
    openCopyWindow(*cpu, source, into.size());
    if (!cpu->call(kPage, { kPageRoom, kExecute }, xtfw::kStack))
        return fail(why, "rom.4's controller copy: " + cpu->error());
    for (size_t k = 0; k < into.size(); ++k) {
        const uint8_t state = into[k].front();
        cpu->read(bankPatchAt(k), into[k].data(), into[k].size());
        into[k].front() = state;
    }
    return true;
}
