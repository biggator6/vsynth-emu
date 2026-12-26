// The effects' tick, on their control thread (FxThread, PluginProcessor.cpp) or a test's: the chip and its driver, made
// the first time the Effects switch is on, then each tick what's changed sent to the driver.  Moved here from
// PluginProcessor.cpp in v172, when a driver that didn't start began to say so.  And the effects' parameters by the
// firmware's ID and the catalog, moved here as they stood in v207, to make room in PluginProcessor.cpp.
#include "PluginProcessor.h"
#include "PluginParamIds.h"

bool VSynthEmuProcessor::effectsWanted() const { return apvts.getRawParameterValue(Params::kFxOn)->load() >= 0.5f; }

// The Effects switch, in the V-Synth's tone part where a host has always seen it, and the one parameter the VC-2's
// layout has beside rom.4's (v499): its effects heard while it's on, as the V-Synth's (PluginVc2Play.h, v458)
void VSynthEmuProcessor::addEffectsSwitch(ParamList& params) {
    // The effect chip in the path.  On by default from v687 (the user's word, 2026-12-08; off before, as it takes a share
    // of a core): a new instance sounds as the XT does, and a session saved with it off still opens with it off
    params.push_back(std::make_unique<juce::AudioParameterBool>(Params::kFxOn, "Effects", true));
}

// The plugin's effect parameters, each the firmware's ID.
static const struct { const char* name; int id; } kFxKnobs[] = {
    { "fxMfxOn", 0x120 }, { "fxChoOn", 0x121 }, { "fxRevOn", 0x122 },
    { "fxMfxType", 0x177 }, { "fxMfxMaster", 0x178 }, { "fxMfxCho", 0x179 }, { "fxMfxRev", 0x17a },
    { "fxChoType", 0x1fc }, { "fxChoMaster", 0x1fd }, { "fxChoRev", 0x1fe },
    { "fxRevType", 0x230 }, { "fxRevMaster", 0x231 },
    { "fxMaster", 0x3e }, { "fxGain", 0x76 }, { "fxExtInType", 0x78 }, { "fxExtInSource", 0x7c }
};

int VSynthEmuProcessor::fxKnobId(const juce::String& parameter) {
    for (const auto& k : kFxKnobs) if (parameter == k.name) return k.id;
    return -1;
}

const char* VSynthEmuProcessor::fxKnobOf(int id) {
    const auto* k = std::ranges::find_if(kFxKnobs, [id](const auto& knob) { return knob.id == id; });
    return k == std::end(kFxKnobs) ? nullptr : k->name;
}

// All of it to the driver's store, which only takes what's changed.
void VSynthEmuProcessor::fxApply(XtFxControl& c) {
    c.set(0x11d, synth_.fxPatchTempo());
    c.set(0x41, synth_.fxClockSix() ? 1 : 0);
    if (hearing_.effects(c)) return;   // v739: another patch's
    for (const auto& [id, value] : fxValues()) c.set(id, value);
}

std::vector<std::pair<int, int>> VSynthEmuProcessor::fxValues() const {
    std::vector<std::pair<int, int>> values;
    for (const auto& k : kFxKnobs)
        values.emplace_back(k.id, (int)std::lround(apvts.getRawParameterValue(k.name)->load()));
    for (int id = 0; id < PluginFxState::kIds; ++id)
        if (const int v = fxParam(id, PluginFxState::kNoEdit); v != PluginFxState::kNoEdit) values.emplace_back(id, v);
    return values;
}

void VSynthEmuProcessor::setFxParam(int id, int value) {
    if (id < 0 || id >= PluginFxState::kIds) return;
    fx_.edits[id].store(value, std::memory_order_relaxed);
    compare_.touch();
}


int VSynthEmuProcessor::fxParam(int id, int fallback) const {
    const int v = id >= 0 && id < PluginFxState::kIds ? fx_.edits[id].load(std::memory_order_relaxed) : PluginFxState::kNoEdit;
    return v == PluginFxState::kNoEdit ? fallback : v;
}

const XtFxCatalog& VSynthEmuProcessor::fxCatalog() {
    if (!fxCatalog_.ok) {
        juce::String rom;
        { const std::lock_guard<std::mutex> lock(fx_.lock); rom = fx_.rom; }
        if (rom.isNotEmpty()) fxCatalog_ = xtFxCatalog(rom.toRawUTF8());
    }
    return fxCatalog_;
}

void VSynthEmuProcessor::fxTick() {
    const std::lock_guard<std::mutex> lock(fx_.lock);
    if (!effectsWanted() || !fx_.unit) sampling_.withoutChip(fx_.rom);   // v721: MAIN recorded straight, not from the chip
    if (!effectsWanted() && !fx_.unit) return;
    if (!fx_.unit) {
        if (fx_.rom.isEmpty()) return;
        // A driver that didn't start says why, and is used no further: one whose ROM won't load has no store to set.
        const auto started = [this](XtFxUnit& unit) {
            if (unit.ok()) return true;
            setStatus("Effects didn't start: " + juce::String(unit.control().error()));
            fx_.rom.clear();
            return false;
        };
        auto u = std::make_unique<XtFxUnit>(fx_.rom.toRawUTF8());
        if (!started(*u)) return;
        fxApply(u->control());
        u->control().loadPatch();
        fx_.patchPending = false;
        u->settle();
        if (!started(*u)) return;
        fx_.unit = std::move(u);
        synth_.setBusSink(fx_.unit.get());
        fx_.running = true;
    }
    XtFxControl& c = fx_.unit->control();
    fxApply(c);
    if (fx_.patchPending.exchange(false)) c.wantPatch();
    if (effectsWanted()) sampling_.route(c);   // v721
    c.tick();
    if (effectsWanted()) {    // nothing's taking the words otherwise
        c.setMatrix(synth_.fxMatrix(0), synth_.fxMatrix(1), synth_.fxMatrix(2));
        c.outsideClock(synth_.fxClockSix());
    }
    c.pump();
}
