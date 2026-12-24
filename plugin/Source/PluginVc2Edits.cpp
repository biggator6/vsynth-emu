// The effect types' own parameters on the processor (v801): PluginVc2Play's, moved on the FX page by rom.4's ID, no
// host parameters, as the V-Synth's aren't (the user's scope, 2026-11-21).  An edit waits in PluginVc2Patch under its
// lock till the control thread writes it into the store the part plays and the session keeps (keepStore).  Checked by
// VSynthEmuVc2PlayTest's effect types run (Vc2PlayTypes.cpp).
#include "PluginVc2Play.h"
#include "Vc2Params.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <ranges>

void PluginVc2Play::setFxParam(int id, int value) {
    if (vc2TypedDesc(id) == nullptr) return;
    const std::lock_guard<std::mutex> hold(patch_.lock);
    patch_.edits.push_back({ id, value });
}

int PluginVc2Play::fxParam(int id, int fallback) const {
    const std::lock_guard<std::mutex> hold(patch_.lock);
    const auto newestFirst = std::views::reverse(patch_.edits);
    const auto newest = std::ranges::find(newestFirst, id, &PluginVc2Patch::Edit::id);
    if (newest != newestFirst.end()) return newest->value;
    // An ID of a type its block isn't on yet: the Type has moved, and the control thread hasn't written it
    return patch_.store.empty() || !vc2FxTypeHas(patch_.store, id) ? fallback : vc2StoreTyped(patch_.store, id);
}

void PluginVc2Play::beginKept() {
    if (keeper_.none) keeper_.work = vc2DefaultStore();
    keeper_.none = false;
}

// A value written over the kept copy as rom.4's front puts it, its block's edit message (`edit`) marked for the part
void PluginVc2Play::putKept(const Vc2HostParam& p, int value, size_t edit) {
    Keeper& k = keeper_;
    beginKept();
    if (p.id == kVc2CosmType)
        putCosmType(p, value);
    else
        k.types.put(k.work, p.id, value, p.zone, p.cosm);
    k.stands.editSeq[edit] = k.stands.seq + 1;
}

// v802: a COSM's Type, its new type's slots with it.  The host has a parameter for every type's, each at its default
// since the patch came or where it was left, so they are what rom.4's front keeps aside; THRU's one ID has none
void PluginVc2Play::putCosmType(const Vc2HostParam& type, int value) {
    std::map<int, int> now;
    for (const Param& p : params_)
        if (p.h->id >= kVc2CosmTyped && p.h->zone == type.zone && p.h->cosm == type.cosm)
            now[p.h->id] = (int)std::lround(p.value->load());
    vc2CosmTypePut(keeper_.work, value, type.zone, type.cosm, [&now](int id) {
        const auto v = now.find(id);
        return v != now.end() ? v->second : vc2TypedDesc(id)->def;
    });
}

// The edits whose IDs are the types' their blocks are on, each put; the rest left in `edits`, for a Type that moves in
// the same pass.  True when one was.  With no store every block is on its first type, which has nothing to set
bool PluginVc2Play::putEdits(std::vector<PluginVc2Patch::Edit>& edits) {
    const auto put = [this](const PluginVc2Patch::Edit& e) {
        const auto kind = vc2EditKind(e.id);
        if (!kind || keeper_.none || !vc2FxTypeHas(keeper_.work, e.id)) return false;
        putKept({ e.id, 0, 0, {} }, e.value, (size_t)(*kind - kVc2FirstEditKind));
        return true;
    };
    return std::erase_if(edits, put) > 0;
}
