// VSynthEmuVc2PlayTest's effect types run (v801; PluginVc2Edits.cpp): on a .p02 with the effects on, each block's every
// type chosen by its parameter and its every ID moved by the page's call, the control thread ticked by hand.  After each
// type the store is the one Vc2TypeMemory makes from the same puts (held to rom.4's own front by xt_vc2patch), and the
// effects' driver has every typed ID as the store reads it.  An edit reads back before the tick and is in a session
// saved before it; a session saved after comes back with the store; one made with its Type in the same tick is kept, one
// of a type its block isn't on dropped, one not yet taken gone with another patch; and with no patch loaded, kept too.
#include "TestPatches.h"
#include "Vc2PlayRig.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/Vc2FxTypes.h"
#include "../Source/Vc2Params.h"
#include "../Source/Vc2PatchStore.h"
#include <cstdio>

namespace {
constexpr double kRate = 44100.0;
constexpr int kTypedFirst = 0x56a, kTypedEnd = 0x926;   // [FW] the effect types' own IDs

using Store = std::vector<uint8_t>;

// Both sides of an edit: the processor's, and the store the same puts make
struct Edited {
    VSynthEmuProcessor& p;
    Store store;
    Vc2TypeMemory types;
    void type(int typeId, int value) {
        setParam(p, vc2HostParamId(typeId, 0, 0), (float)value);
        types.put(store, typeId, value);
    }
    void own(int id, int value) {
        p.vc2Play().setFxParam(id, value);
        types.put(store, id, value);
    }
};

// A value an ID isn't at: its top, or its bottom where it stands at its top
int elsewhere(const Store& store, int id) {
    const XtTypedDesc* d = vc2TypedDesc(id);
    return vc2StoreTyped(store, id) == d->max ? d->min : d->max;
}

// The first typed ID the driver hasn't as the store reads it, or 0
int driverUnlike(VSynthEmuProcessor& p, const Store& store) {
    for (int id = kTypedFirst; id < kTypedEnd; ++id)
        if (p.vc2Play().fx().driverValue(id) != vc2StoreTyped(store, id)) return id;
    return 0;
}

int movedOnThePlugin(TestChecks& check, Edited& e, const std::string& name) {
    int moved = 0;
    for (const Vc2FxBlock& b : vc2FxBlocks())
        for (size_t t = 0; t < b.types.size(); ++t) {
            const Vc2FxType& type = b.types[t];
            const std::string at = name + vc2ParamName(b.typeId) + " " + type.name + ": ";
            e.type(b.typeId, (int)t);
            e.p.vc2Play().tick();
            check(e.p.vc2PatchStore() == e.store, at + "the store after the Type isn't the one its change makes");
            for (int id = type.first; id < type.first + type.count; ++id, ++moved) {
                const int v = elsewhere(e.store, id);
                e.own(id, v);
                check(e.p.vc2Play().fxParam(id, v - 1) == v, at + vc2ParamName(id) + " should read back at once");
            }
            e.p.vc2Play().tick();
            check(e.p.vc2PatchStore() == e.store, at + "the store after its own IDs moved isn't the one they make");
            const int unlike = driverUnlike(e.p, e.store);
            check(unlike == 0, at + "the driver hasn't " + vc2ParamName(unlike) + " as the store reads it");
        }
    return moved;
}

// The processor's session in a new instance, its control thread ticked: the store it plays
Store storeBack(VSynthEmuProcessor& p) {
    juce::MemoryBlock state;
    p.getStateInformation(state);
    const auto back = vc2ProcessorFromState(state, kRate);
    return back->vc2PatchStore();
}

// Two types of the MFX's with IDs to set, and the first ID of each
struct Two {
    int typeId, one, other, ofOne, ofOther;
};
Two twoTypes() {
    const Vc2FxBlock& mfx = vc2FxBlocks().front();
    return { mfx.typeId, 1, 2, mfx.types[1].first, mfx.types[2].first };
}

void edges(TestChecks& check, Edited& e, const std::string& name) {
    const Two t = twoTypes();
    e.type(t.typeId, t.one);
    e.p.vc2Play().tick();
    e.own(t.ofOne, elsewhere(e.store, t.ofOne));
    check(storeBack(e.p) == e.store, name + "a session saved before the tick should hold the edit");
    e.p.vc2Play().tick();
    check(storeBack(e.p) == e.store, name + "a session saved after the tick should hold the edit");
    e.type(t.typeId, t.other);
    e.own(t.ofOther, elsewhere(e.store, t.ofOther));
    e.p.vc2Play().tick();
    check(e.p.vc2PatchStore() == e.store, name + "a Type and its own ID moved in one tick should both be kept");
    e.p.vc2Play().setFxParam(t.ofOne, vc2TypedDesc(t.ofOne)->min);
    e.p.vc2Play().tick();
    check(e.p.vc2PatchStore() == e.store, name + "an ID of a type the MFX isn't on should move nothing");
}

// The patch loaded again: an edit not yet taken gone, of an ID the patch as loaded would take, and a type left before it
// come back to at its defaults
void loadedAgain(TestChecks& check, Edited& e, const juce::File& file, const Store& asLoaded, const std::string& name) {
    int id = kTypedFirst;
    const auto taken = [&asLoaded](int i) {
        const XtTypedDesc* d = vc2TypedDesc(i);
        return d != nullptr && d->max > d->min && vc2FxTypeHas(asLoaded, i);
    };
    while (id < kTypedEnd && !taken(id)) ++id;
    check(id < kTypedEnd, name + "the patch should be on a type with an ID to set");
    if (id == kTypedEnd) return;
    e.p.vc2Play().setFxParam(id, elsewhere(asLoaded, id));
    check(e.p.loadVc2Patch(file), name + "the patch should load again");
    e.p.vc2Play().tick();
    check(e.p.vc2PatchStore() == asLoaded, name + "an edit should go with the patch it was made on");
    e.store = asLoaded;
    e.types.forget();
    const Two t = twoTypes();
    for (const int type : { t.one, t.other }) {
        e.type(t.typeId, type);
        e.p.vc2Play().tick();
        check(e.p.vc2PatchStore() == e.store, name + "a type left before the patch came should be at its defaults");
    }
}

// No patch: the Type and its own ID over rom.4's defaults
void withoutPatch(TestChecks& check) {
    VSynthEmuProcessor p(PluginMode::vc2);
    effectsOff(p);
    p.fxManualTicks();
    p.prepareToPlay(kRate, kVc2PlayBlock);
    p.vc2Play().tick();
    const Two t = twoTypes();
    const XtTypedDesc* d = vc2TypedDesc(t.ofOne);
    check(p.vc2Play().fxParam(t.ofOne, d->def) == d->def, "with no patch an ID should read as its default");
    setParam(p, vc2HostParamId(t.typeId, 0, 0), (float)t.one);
    const int v = d->def == d->max ? d->min : d->max;
    p.vc2Play().setFxParam(t.ofOne, v);
    p.vc2Play().tick();
    const Store store = p.vc2PatchStore();
    check(!store.empty() && vc2StoreTyped(store, t.ofOne) == v, "with no patch the edit should be kept");
}
} // namespace

void vc2PlayTypeChecks(TestChecks& check, const DiskPatch& patch, const juce::File& work) {
    check(vc2FxBlocks().size() == kVc2FxBlocks, "rom.4's three effect blocks should be in");
    if (vc2FxBlocks().empty()) return;
    const juce::File file = work.getChildFile(patch.name);
    writeTestFile(file, patch.bytes);
    const std::string name = patch.name + "'s effect types: ";
    const auto p = vc2ProcessorWithEffects(check, file, kRate);
    const Store asLoaded = p->vc2PatchStore();   // as the file reads: VSynthEmuArpPluginTest's part for the patches
    Edited e { *p, asLoaded, {} };
    const int moved = movedOnThePlugin(check, e, name);
    edges(check, e, name);
    loadedAgain(check, e, file, asLoaded, name);
    withoutPatch(check);
    std::printf("vc2play types: %d of the effect types' own IDs moved on %s\n", moved, patch.name.c_str());
}
