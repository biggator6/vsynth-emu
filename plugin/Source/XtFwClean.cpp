// A project's clean, run in the interpreter: see XtFwClean.h (v606).
#include "XtFwClean.h"
#include "XtFiles.h"
#include "XtFwPatchMachine.h"
#include "XtProject.h"

using xtfile::fail;

namespace {
// [FW] the clean (0x89480a20(table, +0x10, +0x11, +0x12, +0x13), r4 a local it never reads, the last two on the
// stack); the wave store's two queries, its delete and its move; the renumbering's copy of a patch to a number
constexpr uint32_t kClean = 0x89480a20;
constexpr uint32_t kWaveKept = 0x8949e5c0, kWaveData = 0x8949ee20, kWaveDelete = 0x8949fc70, kWaveMove = 0x8949f6d0;
constexpr uint32_t kPatchCopy = 0x894801c0;
// [FW] +0x10 and +0x12: .data's 01 at 0x8985cf54 and 0x8985cf56 (from ROM 0x898389e0), which nothing in rom.2 writes
constexpr uint32_t kOn = 1;
// [FW] a wave's key is its number + 2999; the table holds 0 … 999 (0x89481270 clears 1000); 0x8949ee20 gives -1 for
// no record and -2 for one with no set; 0x8949fc70 answers 1 for a record deleted, 0x8949f6d0 0 for a move, -1 for
// none; a patch's key: +6 its number
constexpr int kWaveKey = 2999, kTableNumbers = 1000;
constexpr uint32_t kNoRecord = 0xffffffffu, kNoSet = 0xfffffffeu, kDeleted = 1;
constexpr uint32_t kMovedOk = 0, kMoveRefused = 0xffffffffu;
constexpr uint32_t kKeyNumber = 6;
constexpr uint32_t kCleanFailed = 0xffffffffu;   // [FW] the clean's -1: a move the store refused
// Where the harness puts them: the table, the local r4 points at (the bank's stores: xtFwPutBank's)
constexpr uint32_t kTable = xtfw::kSamp + 0x2000, kLocal = xtfw::kSamp + 0x1000;
// The clean's steps: a mark and a rewrite of each of 512 stores, and for each patch the renumbering moves a copy and
// PATCH Init (0x89482540, 0.51 M steps, XtFwMachine.h): 512 of those and room, 20 calls' worth
constexpr uint64_t kCleanSteps = 20 * xtfw::kCallSteps;

size_t at(int number) { return static_cast<size_t>(number); }
// A number's halfword in the table: its new number, 0 for none
uint32_t tableWord(int number) { return kTable + 2 * static_cast<uint32_t>(number); }

// The wave store's four routines answered by `out.held`, each delete and move kept in `out`
void hookWaves(Sh4& c, XtFwCleaned& out) {
    const auto heldAt = [&out](uint32_t key) {
        const int n = static_cast<int>(key) - kWaveKey;
        return n > 0 && n < kTableNumbers ? out.held[at(n)] : XtCleanHeld::none;
    };
    c.hook(kWaveKept, [heldAt](Sh4& s) { s.ret(heldAt(s.r[4]) == XtCleanHeld::user ? 1 : 0); });
    c.hook(kWaveData, [heldAt](Sh4& s) {
        const XtCleanHeld h = heldAt(s.r[4]);
        s.ret(h == XtCleanHeld::link ? 0 : h == XtCleanHeld::user ? kNoSet : kNoRecord);
    });
    c.hook(kWaveDelete, [&out](Sh4& s) {
        const int n = static_cast<int>(s.r[4]) - kWaveKey;
        out.deleted.push_back(n);
        if (n > 0 && n < kTableNumbers) out.held[at(n)] = XtCleanHeld::none;
        s.ret(kDeleted);
    });
    c.hook(kWaveMove, [&out](Sh4& s) {
        const int to = static_cast<int>(s.r[4]) - kWaveKey, from = static_cast<int>(s.r[5]) - kWaveKey;
        const bool can = to > 0 && to < kTableNumbers && from > 0 && from < kTableNumbers
                         && out.held[at(from)] != XtCleanHeld::none;
        if (can) {
            out.moved.push_back({ to, from });
            out.held[at(to)] = out.held[at(from)];
            out.held[at(from)] = XtCleanHeld::none;
        }
        s.ret(can ? kMovedOk : kMoveRefused);
    });
}
} // namespace

std::optional<XtFwCleaned> xtFwClean(const std::vector<std::vector<uint8_t>>& stores,
                                     const std::vector<XtCleanHeld>& held, const XtCleanOptions& options,
                                     std::string* why) {
    if (stores.size() != at(kXtProjectPatches) || held.size() != at(kTableNumbers)) {
        fail(why, "not a bank of 512 patches and 1000 wave numbers");
        return std::nullopt;
    }
    const auto m = xtFwPatchMachine(std::vector<uint8_t>(static_cast<size_t>(kXtPatchBytes), 0), why);
    if (!m) return std::nullopt;
    Sh4& c = m->cpu;
    if (!xtFwPutBank(c, stores, why)) return std::nullopt;
    XtFwCleaned out;
    out.held = held;
    hookWaves(c, out);
    // Watched, not answered: the firmware's copy runs on
    c.hook(kPatchCopy, [&out](Sh4& s) {
        out.copied.push_back({ s.rd16(s.r[4] + kKeyNumber), s.rd16(s.r[5] + kKeyNumber) });
    });
    c.wr32(xtfw::kStack, kOn);
    c.wr32(xtfw::kStack + 4, options.keepPatchNumbering ? 0 : 1);
    uint32_t r0 = 0;
    if (!c.call(kClean, { kLocal, kTable, kOn, options.keepUnusedWaves ? 0u : 1u }, xtfw::kStack, &r0, kCleanSteps)) {
        xtFwCallFailed(why, "the clean failed", c);
        return std::nullopt;
    }
    if (r0 == kCleanFailed) {
        fail(why, "the clean gave up: the store refused a move");
        return std::nullopt;
    }
    for (int n = 0; n < kTableNumbers; ++n) out.number.push_back(static_cast<int16_t>(c.rd16(tableWord(n))));
    out.stores = xtFwBankStores(c, stores.size());
    return out;
}
