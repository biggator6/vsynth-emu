// xt_vc2patch's COSM types (v802): a COSM's Type changed by vc2CosmTypePut, each type's values as they were left or its
// defaults, against rom.4's own front as its screen edits a COSM.  Over each zone's two COSMs, on the disk image's
// patches: every type chosen, its IDs moved, left and come back to, the whole store compared after each put; then the
// next COSM, which forgets what was kept.  XT_VC2PATCH_MAIN only.
#ifdef XT_VC2PATCH_MAIN
#include "Vc2FxTypes.h"
#include "Vc2Params.h"
#include "Vc2PatchCheck.h"
#include "Vc2PatchFile.h"
#include "Vc2PatchStore.h"
#include <algorithm>
#include <map>

namespace {
constexpr uint32_t kSetUp = 0x89322790, kPut = 0x89322930;   // [FW] (object, part, zone, COSM); (object, value, ID)
constexpr uint32_t kCame = 0x89325360;                       // [FW] a patch loaded: what was kept is forgotten
constexpr uint32_t kQuiet[] = { 0x893018b0, 0x893018c0, 0x89311250 };   // [FW] the OS's lock and the hub, not run
constexpr uint32_t kFrontObject = 0x8992e208, kFrontRoom = 0x8C042000;  // [FW] the front's object, as the effects' check
constexpr int kZonesDrawn = 2, kCosmsOfZone = 2;

// One COSM of one store, rom.4's copy in its memory and the port's
struct CosmFront {
    Vc2Fw& fw;
    Vc2PatchTally& t;
    std::vector<uint8_t> mine;
    int zone, cosm;
    std::map<int, int> kept {};   // by typed ID, as each type was left

    bool start() {
        fw.cpu.wr8(kVc2Args, 0);
        const bool ran = fw.call(kCame, { kVc2Args, 0 });
        fw.cpu.write(kVc2StoreB, mine.data(), mine.size());   // after it: it clears the store's first byte
        return ran && fw.call(kSetUp, { kVc2Object, 0, (uint32_t)zone, (uint32_t)cosm });
    }
    int on() const { return xtStoreValue(vc2Store(), mine, kVc2CosmType, zone, cosm); }
    void put(int id, int value) {
        const bool ran = fw.call(kPut, { kVc2Object, (uint32_t)value, (uint32_t)id });
        if (id == kVc2CosmType)
            type(value);
        else
            vc2StorePut(mine, id, value, zone, cosm);
        std::vector<uint8_t> theirs(mine.size());
        fw.cpu.read(kVc2StoreB, theirs.data(), theirs.size());
        ++t.compared;
        if (ran && theirs == mine) return;
        t.differs("COSM " + std::to_string(cosm + 1) + " of zone " + std::to_string(zone + 1) + ", ID " +
                  std::to_string(id) + " to " + std::to_string(value) + (ran ? "" : ": rom.4's put faulted"));
        mine = theirs;
    }

private:
    void type(int value) {
        const auto types = vc2CosmTypes();
        if (const int was = on(); was >= 0 && was < (int)types.size())
            for (int k = 0; k < types[(size_t)was].count; ++k) {
                const int id = types[(size_t)was].first + k;
                kept[id] = vc2StoreTyped(mine, id, zone, cosm);
            }
        vc2CosmTypePut(mine, value, zone, cosm, [this](int id) {
            const auto k = kept.find(id);
            return k != kept.end() ? k->second : vc2TypedDesc(id)->def;
        });
    }
};

void everyCosmType(CosmFront& front, std::mt19937& rng) {
    const int types = (int)vc2CosmTypes().size();
    for (int type = 0; type < types; ++type) {
        front.put(kVc2CosmType, type);
        const Vc2FxType& run = vc2CosmTypes()[(size_t)type];
        for (int id = run.first; id < run.first + run.count; ++id) {
            const XtTypedDesc* d = vc2TypedDesc(id);
            front.put(id, d->min + (int)(rng() % (unsigned)(d->max - d->min + 1)));
        }
        front.put(kVc2CosmType, (int)(rng() % (unsigned)types));
        front.put(kVc2CosmType, type);
    }
}
} // namespace

long vc2PatchCosmTypes(Vc2Fw& fw, const std::vector<Vc2PatchOnDisk>& files, int seed) {
    Vc2PatchTally t { "COSM types" };
    std::mt19937 rng((unsigned)seed);
    const int chosen = vc2ParamDesc(kVc2CosmType)->max + 1;   // the Types a patch can hold, by the ID's own range
    if ((int)vc2CosmTypes().size() != chosen)
        t.differs(std::to_string(vc2CosmTypes().size()) + " types' runs for " + std::to_string(chosen) + " Types");
    for (const uint32_t at : kQuiet) fw.cpu.hook(at, [](Sh4& c) { c.ret(0); });
    fw.cpu.wr32(kFrontObject, kFrontRoom);
    size_t next = 0;
    for (int zone = 0; zone < kZonesDrawn; ++zone)
        for (int cosm = 0; cosm < kCosmsOfZone && next < files.size(); ++cosm, ++next) {
            Vc2PatchFile read;
            const std::vector<uint8_t>& bytes = files[next].bytes;
            if (!vc2PatchRead(bytes.data(), bytes.size(), read)) {
                t.differs("a factory patch didn't read");
                continue;
            }
            CosmFront front { fw, t, read.store, zone, cosm };
            if (!front.start()) t.differs("rom.4's set-up of a COSM's front faulted");
            everyCosmType(front, rng);
        }
    for (const uint32_t at : kQuiet) fw.cpu.unhook(at);
    return t.say("puts by rom.4's front, the whole store after each, over " + std::to_string(vc2CosmTypes().size()) +
                 " types");
}
#endif
