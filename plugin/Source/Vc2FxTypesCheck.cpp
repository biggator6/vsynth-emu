// xt_vc2patch's effect types (v801): Vc2FxTypes' change of a Type and vc2StorePut, against rom.4's own front as its
// screens edit the MFX, the Chorus and the Reverb.  One store for each side, compared whole after every step: every type
// chosen in turn, each of its IDs moved, the type left and come back to (its values kept), then a patch's load, which
// forgets them; and walks of drawn changes and edits, values past an ID's ends too, over the disk image's patches and
// random stores.  XT_VC2PATCH_MAIN only.
#ifdef XT_VC2PATCH_MAIN
#include "Vc2FxTypes.h"
#include "Vc2Params.h"
#include "Vc2PatchCheck.h"
#include "Vc2PatchFile.h"
#include "Vc2PatchStore.h"
#include <algorithm>
#include <array>

namespace {
constexpr uint32_t kTake = 0x893018b0, kGive = 0x893018c0;   // [FW] the OS's lock round a put, taken and given back
constexpr uint32_t kFront = 0x8992e208, kFrontAt = 0x8C042000;   // [FW] the front's object, whose +0x10 is that lock
constexpr uint32_t kPatchCame = 0x89325360;   // [FW] (a part's number's address, 0 for the whole patch): it's loaded
constexpr uint32_t kTell = 0x89311250;        // [FW] the hub told of it, its listeners not run here
constexpr int kWalk = 24;                     // a walk's steps

// [FW] a block's set-up (object, part, zone, COSM) and its put (object, value, ID), in vc2FxBlocks' order
struct FrontBlock {
    uint32_t setUp, put;
};
constexpr std::array<FrontBlock, kVc2FxBlocks> kFrontBlocks { {
    { 0x89321c10, 0x89321d10 },
    { 0x89321de0, 0x89321eb0 },
    { 0x89321fb0, 0x89322080 },
} };

// rom.4's front and the port, each on its own copy of one store
class Fronts {
public:
    Fronts(Vc2Fw& fw, Vc2PatchTally& t) : fw_(fw), t_(t) {
        const auto nothing = [](Sh4& c) { c.ret(0); };
        for (const uint32_t at : { kTake, kGive, kTell }) fw_.cpu.hook(at, nothing);
        fw_.cpu.wr32(kFront, kFrontAt);
        fw_.cpu.wr8(kVc2Args, 0);
    }
    ~Fronts() {
        for (const uint32_t at : { kTake, kGive, kTell }) fw_.cpu.unhook(at);
    }
    Fronts(const Fronts&) = delete;
    Fronts& operator=(const Fronts&) = delete;
    void patch(const std::vector<uint8_t>& store) {
        mine_ = store;
        memory_.forget();
        if (!fw_.call(kPatchCame, { kVc2Args, 0 })) t_.differs("rom.4's own load of a patch faulted");
        fw_.cpu.write(kVc2StoreB, store.data(), store.size());   // after it: it clears the store's first byte
    }
    void put(size_t block, int id, int value) {
        const FrontBlock& f = kFrontBlocks[block];
        const bool ran = fw_.call(f.setUp, { kVc2Object, 0, 0, 0 })
                         && fw_.call(f.put, { kVc2Object, (uint32_t)value, (uint32_t)id });
        memory_.put(mine_, id, value);
        std::vector<uint8_t> theirs(mine_.size());
        fw_.cpu.read(kVc2StoreB, theirs.data(), theirs.size());
        ++t_.compared;
        if (ran && theirs == mine_) return;
        const auto [ours, rom4] = std::ranges::mismatch(mine_, theirs);
        const std::string at = ours == mine_.end() ? "" : " at byte " + std::to_string(ours - mine_.begin()) + ", " +
                                                              std::to_string(*ours) + " for " + std::to_string(*rom4);
        t_.differs(vc2ParamName(id) + " (" + std::to_string(id) + ") to " + std::to_string(value) +
                   (ran ? ": the stores part" + at : ": rom.4's put faulted"));
        mine_ = theirs;   // said once, not at every step after
    }
    int type(size_t block) const { return xtStoreValue(vc2Store(), mine_, vc2FxBlocks()[block].typeId); }

private:
    Vc2Fw& fw_;
    Vc2PatchTally& t_;
    std::vector<uint8_t> mine_;
    Vc2TypeMemory memory_;
};

// A value in a range, or up to two past either end
int roundRange(int min, int max, std::mt19937& rng) {
    constexpr int kPast = 2;
    return min - kPast + (int)(rng() % (unsigned)(max - min + 1 + 2 * kPast));
}
int drawn(int id, std::mt19937& rng) {
    const XtTypedDesc* d = vc2TypedDesc(id);
    return roundRange(d->min, d->max, rng);
}

// A block's IDs that are no type's: its switch, its levels and its sends, by the block its edits are sent in
std::vector<int> plainIds(const Vc2FxBlock& b) {
    const auto kind = vc2EditKind(b.typeId);
    std::vector<int> ids;
    for (int id = 0; id < kVc2FirstTyped; ++id)   // the system's have no kind
        if (id != b.typeId && vc2EditKind(id) == kind && vc2ParamDesc(id) != nullptr) ids.push_back(id);
    return ids;
}

// Each of them at its range's ends and one past either: below 0 rom.4 holds it at the top, as it compares unsigned
void plainEnds(Fronts& fronts, size_t block) {
    for (const int id : plainIds(vc2FxBlocks()[block])) {
        const XtParamDesc* d = vc2ParamDesc(id);
        const int min = d->min - d->centre, max = d->max - d->centre;
        for (const int v : { min - 1, min, max + 1, max }) fronts.put(block, id, v);
    }
}

void plainPut(Fronts& fronts, size_t block, std::mt19937& rng) {
    const std::vector<int> ids = plainIds(vc2FxBlocks()[block]);
    const int id = ids[rng() % ids.size()];
    const XtParamDesc* d = vc2ParamDesc(id);
    fronts.put(block, id, roundRange(d->min - d->centre, d->max - d->centre, rng));
}

// Every type of a block: chosen, each of its IDs moved, then left for the next and come back to once
void everyType(Fronts& fronts, size_t block, std::mt19937& rng) {
    const Vc2FxBlock& b = vc2FxBlocks()[block];
    for (int t = 0; t < (int)b.types.size(); ++t) {
        const Vc2FxType& type = b.types[(size_t)t];
        fronts.put(block, b.typeId, t);
        for (int id = type.first; id < type.first + type.count; ++id) fronts.put(block, id, drawn(id, rng));
        fronts.put(block, b.typeId, (t + 1) % (int)b.types.size());
        fronts.put(block, b.typeId, t);
    }
}

void walk(Fronts& fronts, std::mt19937& rng) {
    for (int s = 0; s < kWalk; ++s) {
        const size_t block = rng() % kVc2FxBlocks;
        const Vc2FxBlock& b = vc2FxBlocks()[block];
        if (rng() % 4 == 0) {
            plainPut(fronts, block, rng);
            continue;
        }
        const int on = fronts.type(block);
        const bool known = on >= 0 && on < (int)b.types.size();
        if (rng() % 2 == 0 || !known) {
            fronts.put(block, b.typeId, (int)(rng() % b.types.size()));
            continue;
        }
        const Vc2FxType& type = b.types[(size_t)on];
        const int id = type.first + (int)(rng() % (unsigned)type.count);
        fronts.put(block, id, drawn(id, rng));
    }
}
} // namespace

long vc2PatchTypes(Vc2Fw& fw, const std::vector<Vc2PatchOnDisk>& files, int cases, int seed) {
    Vc2PatchTally t { "effect types" };
    std::mt19937 rng((unsigned)seed);
    size_t types = 0;
    for (const Vc2FxBlock& b : vc2FxBlocks()) types += b.types.size();
    {
        Fronts fronts(fw, t);
        Vc2PatchFile first;
        if (files.empty() || !vc2PatchRead(files.front().bytes.data(), files.front().bytes.size(), first))
            t.differs("no factory patch to change types on");
        for (int twice = 0; twice < 2 && !first.store.empty(); ++twice) {   // the second load forgets the first's
            fronts.patch(first.store);
            for (size_t b = 0; b < kVc2FxBlocks; ++b) {
                everyType(fronts, b, rng);
                plainEnds(fronts, b);
            }
        }
        for (int c = 0; c < (int)files.size() + cases; ++c) {
            Vc2PatchFile read;
            std::vector<uint8_t> store(kVc2StoreBytes);
            for (uint8_t& b : store) b = (uint8_t)rng();
            if (c < (int)files.size()) {
                const std::vector<uint8_t>& bytes = files[(size_t)c].bytes;
                if (vc2PatchRead(bytes.data(), bytes.size(), read)) store = read.store;
            }
            fronts.patch(store);
            walk(fronts, rng);
        }
    }
    return t.say("puts by rom.4's front, the whole store after each, over " + std::to_string(types) + " types");
}
#endif
