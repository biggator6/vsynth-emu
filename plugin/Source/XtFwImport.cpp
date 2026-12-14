// A patch import's routines, run in the interpreter: see XtFwImport.h (v605).
#include "XtFwImport.h"
#include "XtFiles.h"
#include "XtFirmware.h"
#include "XtFwPatchMachine.h"

using xtfile::fail;

namespace {
// [FW] rom.2's patch import task (0x8948e330): its table's clear, a patch's mark, the numbering and the rewrite; the
// free patch numbers' count and the next one, and the work area's state of a patch number; the wave store's two
// queries the numbering makes of a number; the store's file layout, and its load (which reads only its two arguments,
// so not the default 0x8947e230 makes, which xtFwPatchStore calls first for a short file)
constexpr uint32_t kClear = 0x89481270, kMark = 0x89481360, kNumber = 0x894815a0, kRewrite = 0x894814e0;
constexpr uint32_t kFreeCount = 0x8948ce70, kNextFree = 0x8948cdd0, kSlotState = 0x894808e0;
constexpr uint32_t kWaveKept = 0x8949e5c0, kWaveData = 0x8949ee20;
constexpr uint32_t kToFile = 0x8947de90, kToStore = 0x8947dae0;
// [FW] a wave's key in the store is its number + 2999 (0x8948dff0), and the table holds the numbers 0 … 999
// (0x89481270 clears 1000); 0x894808e0's key: +4 its kind (1 a patch), +6 its number; state 2 a number no patch
// holds, 0 one a patch holds; 0x8949ee20's answer for a number no wave holds, -1
constexpr int kWaveKey = 2999, kTableNumbers = 1000;
constexpr uint32_t kKeyKind = 4, kKeyNumber = 6, kPatchKind = 1, kEmptySlot = 2, kHeldSlot = 0;
constexpr uint32_t kNoWave = 0xffffffffu;
// Where the harness puts them, past the store at kXtFwPatchStore
constexpr uint32_t kStore = kXtFwPatchStore, kFile = xtfw::kSamp + 0x2000, kTable = xtfw::kSamp + 0x6000;

// The store at kStore as its file layout at kFile; false (and why) if the firmware's routine fails
bool toFile(Sh4& c, std::string* why) {
    return c.call(kToFile, { kFile, kStore }, xtfw::kStack)
           || xtFwCallFailed(why, "the firmware's file layout failed", c);
}

// Each store's waves marked in the table, cleared first; false (and why) for a store not a patch's or a call failing
bool markAll(Sh4& c, const std::vector<std::vector<uint8_t>>& stores, std::string* why) {
    if (!c.call(kClear, { kTable }, xtfw::kStack)) return xtFwCallFailed(why, "the import's table wasn't cleared", c);
    for (const std::vector<uint8_t>& store : stores) {
        if (store.size() != static_cast<size_t>(kXtPatchBytes)) return fail(why, "not a patch's store");
        c.write(kStore, store.data(), store.size());
        if (!toFile(c, why)) return false;
        if (!c.call(kMark, { kTable, kFile }, xtfw::kStack)) return xtFwCallFailed(why, "the import's mark failed", c);
    }
    return true;
}

// A machine on the image with no patch's store of its own: the imports' that take none, or take several
std::unique_ptr<xtfw::Machine> blankMachine(std::string* why) {
    return xtFwPatchMachine(std::vector<uint8_t>(static_cast<size_t>(kXtPatchBytes), 0), why);
}
} // namespace

std::optional<XtImportNumbers> xtFwImportWaves(const std::vector<std::vector<uint8_t>>& stores,
                                               const XtImportTaken& taken, std::string* why) {
    const auto m = blankMachine(why);
    if (!m || !markAll(m->cpu, stores, why)) return std::nullopt;
    Sh4& c = m->cpu;
    c.hook(kWaveKept, [](Sh4& s) { s.ret(0); });
    c.hook(kWaveData, [&taken](Sh4& s) { s.ret(taken(static_cast<int>(s.r[4]) - kWaveKey) ? 0 : kNoWave); });
    uint32_t room = 0;
    if (!c.call(kNumber, { kTable }, xtfw::kStack, &room)) {
        xtFwCallFailed(why, "the import's numbering failed", c);
        return std::nullopt;
    }
    XtImportNumbers out;
    out.room = room != 0;
    for (uint32_t n = 0; n < static_cast<uint32_t>(kTableNumbers); ++n)
        out.number.push_back(static_cast<int16_t>(c.rd16(kTable + 2 * n)));
    return out;
}

std::optional<XtImportSlots> xtFwImportSlots(int count, const XtImportTaken& taken, std::string* why) {
    const auto m = blankMachine(why);
    if (!m) return std::nullopt;
    Sh4& c = m->cpu;
    c.hook(kSlotState, [&taken](Sh4& s) {
        const bool patch = s.rd16(s.r[4] + kKeyKind) == kPatchKind;
        s.ret(patch && taken(s.rd16(s.r[4] + kKeyNumber)) ? kHeldSlot : kEmptySlot);
    });
    uint32_t room = 0;
    if (!c.call(kFreeCount, { static_cast<uint32_t>(count) }, xtfw::kStack, &room)) {
        xtFwCallFailed(why, "the import's count of free patch numbers failed", c);
        return std::nullopt;
    }
    XtImportSlots out;
    out.room = room != 0;
    uint32_t from = 1;
    for (int k = 0; out.room && k < count; ++k) {
        uint32_t slot = 0;
        if (!c.call(kNextFree, { from }, xtfw::kStack, &slot)) {
            xtFwCallFailed(why, "the import's next free patch number failed", c);
            return std::nullopt;
        }
        out.slot.push_back(static_cast<int>(slot));
        from = slot + 1;
    }
    return out;
}

bool xtFwImportRewrite(std::vector<uint8_t>& store, const std::vector<int>& numbers, std::string* why) {
    if (numbers.size() != static_cast<size_t>(kTableNumbers)) return fail(why, "not the import's table of numbers");
    const auto m = xtFwPatchMachine(store, why);
    if (!m) return false;
    Sh4& c = m->cpu;
    for (uint32_t n = 0; n < static_cast<uint32_t>(kTableNumbers); ++n)
        c.wr16(kTable + 2 * n, static_cast<uint16_t>(numbers[n]));
    if (!toFile(c, why)) return false;
    if (!c.call(kRewrite, { kTable, kFile }, xtfw::kStack))
        return xtFwCallFailed(why, "the import's rewrite failed", c);
    if (!c.call(kToStore, { kStore, kFile }, xtfw::kStack))
        return xtFwCallFailed(why, "the firmware's load failed", c);
    c.read(kStore, store.data(), store.size());
    return true;
}
