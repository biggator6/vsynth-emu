// A COSM's types on the processor (v802), VSynthEmuArpPluginTest's part for them.  A COSM's types share its slots, and
// the host has a parameter for every type's.  So: a patch's load puts the type's it's on from the patch and every other
// type's at its default; a Type chosen plays its own parameters' values, as rom.4's front writes them, a type left and
// come back to at the values it had; a move of a type the COSM isn't on waits for it; and a session saved after an edit
// opens on the store it was saved with.  Each in every zone and COSM.
#include "TestControls.h"
#include "TestPatches.h"
#include "Vc2PatchPluginTest.h"
#include "../Source/PluginProcessor.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/Vc2FxTypes.h"
#include "../Source/Vc2Params.h"
#include "../Source/Vc2PatchStore.h"

namespace {
constexpr int kZones = 2, kCosms = 2;
constexpr int kHostFirst = 0x927;   // THRU's one typed ID, 0x926, has no parameter

struct OneCosm {
    VSynthEmuProcessor& p;
    int zone, cosm;
    std::string at() const { return "zone " + std::to_string(zone + 1) + " COSM " + std::to_string(cosm + 1) + ": "; }
    void type(int t) const { setParam(p, vc2HostParamId(kVc2CosmType, zone, cosm), (float)t); }
    int typeOn() const { return (int)paramValue(p, vc2HostParamId(kVc2CosmType, zone, cosm)); }
    int param(int id) const { return (int)paramValue(p, vc2HostParamId(id, zone, cosm)); }
    void move(int id, int v) const { setParam(p, vc2HostParamId(id, zone, cosm), (float)v); }
    // A type's parameters whose slots the store the part plays reads otherwise
    int apart(int t) const {
        const std::vector<uint8_t> store = p.vc2Play().current();
        const Vc2FxType& run = vc2CosmTypes()[(size_t)t];
        int n = 0;
        for (int id = std::max(run.first, kHostFirst); id < run.first + run.count; ++id)
            n += vc2StoreTyped(store, id, zone, cosm) != param(id) ? 1 : 0;
        return n;
    }
};

int elsewhere(int id) {   // a value in its range that isn't its default
    const XtTypedDesc* d = vc2TypedDesc(id);
    return d->def == d->max ? d->min : d->max;
}

void loaded(TestChecks& check, const OneCosm& c) {
    int off = 0;
    for (int t = 0; t < (int)vc2CosmTypes().size(); ++t) {
        const Vc2FxType& run = vc2CosmTypes()[(size_t)t];
        for (int id = std::max(run.first, kHostFirst); t != c.typeOn() && id < run.first + run.count; ++id)
            off += c.param(id) != vc2TypedDesc(id)->def ? 1 : 0;
    }
    check(off == 0, c.at() + std::to_string(off) + " parameters of other types aren't at their defaults after a load");
    check(c.apart(c.typeOn()) == 0, c.at() + "its own type's should be as the patch reads");
}

void changed(TestChecks& check, const OneCosm& c) {
    const int types = (int)vc2CosmTypes().size(), first = c.typeOn();
    for (int step = 1; step <= types; ++step) {   // every type, round to the patch's own
        const int t = (first + step) % types;
        const Vc2FxType& run = vc2CosmTypes()[(size_t)t];
        const std::string at = c.at() + "Type " + std::to_string(t) + ": ";
        if (run.first >= kHostFirst && step % 2 == 0) {   // moved before the COSM is on it
            const std::vector<uint8_t> before = c.p.vc2Play().current();
            c.move(run.first, elsewhere(run.first));
            check(c.p.vc2Play().current() == before, at + "a move of it while another plays shouldn't reach the slots");
        }
        c.type(t);
        check(c.apart(t) == 0, at + std::to_string(c.apart(t)) + " of its parameters aren't what plays once chosen");
        if (run.first < kHostFirst) continue;
        const int last = run.first + run.count - 1;
        c.move(last, elsewhere(last));
        check(c.apart(t) == 0, at + "its last parameter moved should play");
    }
    check(c.typeOn() == first && c.apart(first) == 0, c.at() + "the patch's own type back, at the values it had");
}

void session(TestChecks& check, const OneCosm& c) {
    const std::vector<uint8_t> want = c.p.vc2Play().current();
    juce::MemoryBlock state;
    c.p.getStateInformation(state);
    VSynthEmuProcessor back(PluginMode::vc2);
    back.setStateInformation(state.getData(), (int)state.getSize());
    check(back.vc2Play().current() == want, c.at() + "a session after its edits should open on the same store");
}
} // namespace

void vc2CosmTypeChecks(TestChecks& check, const std::vector<DiskPatch>& patches, const juce::File& work) {
    if (patches.empty() || vc2CosmTypes().empty()) return check(false, "no VC-2 patch or COSM types to change");
    const juce::File file = work.getChildFile("vc2cosm").getChildFile("types.p02");
    writeTestFile(file, patches.front().bytes);
    VSynthEmuProcessor p(PluginMode::vc2);
    check(p.loadVc2Patch(file), "a patch should load to change its COSMs' types");
    for (int zone = 0; zone < kZones; ++zone)
        for (int cosm = 0; cosm < kCosms; ++cosm) {
            const OneCosm c { p, zone, cosm };
            loaded(check, c);
            changed(check, c);
            session(check, c);
        }
}
