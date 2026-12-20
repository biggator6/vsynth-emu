// xt_vc2patch's edits (v713): the kind vc2EditKind gives each ID against the message rom.4's own front sends for it.  A
// screen edits a parameter through its block's object: the set-up aims it at the block in the part's store, the setter
// writes the value, the end tells the MIDI hub (0x8931a4e0 → 0x89311250, hooked here) class 0x40 with the block's kind.
// For each of the ten blocks, in every zone and COSM: the set-up run, where it aims, the end run, and every ID the port
// places there, typed ones by their slots, against the kind told.  Then no kind for an ID no patch holds.
// XT_VC2PATCH_MAIN only.
#ifdef XT_VC2PATCH_MAIN
#include "Vc2Params.h"
#include "Vc2PatchCheck.h"
#include "Vc2PatchStore.h"
#include <set>

namespace {
constexpr uint32_t kTell = 0x89311250;    // [FW] (ring, the message's bytes, its word): told to each listener
constexpr uint32_t kEditClass = 0x40;     // [FW] the parameters' message's status
constexpr uint32_t kKindBits = 0xff, kPartBits = 0xff00;   // [FW] its word's first two bytes: the kind, the part

// [FW] a block's set-up (object, part, zone or line, COSM) and the end of its edit (object, 0: no SysEx sent); the zones
// or lines and the COSMs it has
struct EditBlock {
    uint32_t setUp, end;
    int blocks, cosms;
};
constexpr EditBlock kBlocks[] = {
    { 0x89321a60, 0x89321aa0, 1, 1 },  { 0x89321c10, 0x89321c90, 1, 1 },  { 0x89321de0, 0x89321e30, 1, 1 },
    { 0x89321fb0, 0x89322000, 1, 1 },  { 0x89322160, 0x893221e0, 8, 1 },  { 0x89322480, 0x89322510, 16, 1 },
    { 0x893225f0, 0x89322670, 16, 1 }, { 0x89322790, 0x89322830, 16, 2 }, { 0x89322a10, 0x89322a60, 1, 1 },
    { 0x89322b50, 0x89322bb0, 16, 1 },
};

// What the hub was told last: the status and the word, and how many times
struct Told {
    uint32_t status = 0, word = 0;
    int times = 0;
};

// The place in the store an ID's block starts at, a typed ID's by its slots
int placeOf(int id, int block, int cosm) {
    return xtStoreSection(vc2Store(), id < kVc2FirstTyped ? id : vc2StoreSlotBase(id), block, cosm);
}
} // namespace

long vc2PatchEdits(Vc2Fw& fw) {
    Vc2PatchTally t { "edits" };
    Told told;
    fw.cpu.hook(kTell, [&told](Sh4& c) {
        told = { c.rd8(c.r[5]), c.rd32(c.r[6]), told.times + 1 };
        c.ret(0);
    });
    std::set<int> held;   // the IDs some block's edit answered for
    for (const EditBlock& e : kBlocks)
        for (int c = 0; c < e.cosms; ++c)
            for (int b = 0; b < e.blocks; ++b) {
                told = {};
                const bool ran = fw.call(e.setUp, { kVc2Object, 0, (uint32_t)b, (uint32_t)c });
                const long at = (long)fw.cpu.rd32(kVc2Object + 4) - (long)kVc2StoreB;
                const bool ended = ran && fw.call(e.end, { kVc2Object, 0 });
                if (!ended || told.times != 1 || told.status != kEditClass || (told.word & kPartBits) != 0)
                    t.differs("block " + std::to_string(b) + ": an edit's end told no message of part 0's");
                for (int id = 0; id < kVc2Ids; ++id) {
                    if (placeOf(id, b, c) != at) continue;
                    held.insert(id);
                    ++t.compared;
                    const int mine = vc2EditKind(id).value_or(-1), theirs = (int)(told.word & kKindBits);
                    if (mine != theirs)
                        t.differs(vc2ParamName(id) + " (" + std::to_string(id) + "): kind " + std::to_string(mine) +
                                  ", rom.4's " + std::to_string(theirs));
                }
            }
    fw.cpu.unhook(kTell);
    for (int id = 0; id < kVc2Ids; ++id)
        if (held.contains(id) != vc2EditKind(id).has_value())
            t.differs(vc2ParamName(id) + " (" + std::to_string(id) + "): a kind, or none, and rom.4 the other way");
    return t.say("IDs' edit messages, in every zone and COSM, against rom.4's own, " + std::to_string(held.size()) +
                 " IDs");
}
#endif
