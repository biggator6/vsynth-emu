// A Rhythm Kit's 61 keys: see PluginKitKeys.h (v733).
#include "PluginKitKeys.h"
#include "PluginProcessor.h"
#include <algorithm>
#include <ranges>

namespace {
const juce::Identifier kKeyChosen { "kitKey" };
constexpr int kOctave = 12, kTopKey = 127;

// The kit as the synth has it: the set sent last with the panel's zone and its patch's common from the parameters; no
// set for none
struct KitNow {
    std::shared_ptr<const XtSynth::Zones> set;
    XtSynth::Controls panel;
    int number;

    explicit KitNow(VSynthEmuProcessor& p)
        : set(PluginKits::playing(p) != 0 ? PluginZonePanel::sent(p) : nullptr), panel(p.currentControls()),
          number(p.panelNumber()) {
        if (set && !set->kit) set = nullptr;
    }
    const XtSynth::Controls& zone(int of) const {
        return of == number ? panel : set->set(of / kXtZones).ctl[of % kXtZones];
    }
    // The number of the zone a key plays, as XtSynth::noteOn finds it
    int zoneOf(int key) const {
        const int slot = xtKitSlot(key).value_or(0);
        const XtSynth::Controls& common = slot == number / kXtZones ? panel : set->set(slot).ctl[0];
        const int shifted = std::clamp(key + kOctave * common.octave, 0, kTopKey);
        return slot * kXtZones + XtSynth::xtZoneOf(common.zoneUpper, shifted);
    }
};
} // namespace

std::vector<KitKey> PluginKitKeys::all(VSynthEmuProcessor& p) {
    const KitNow now(p);
    std::vector<KitKey> keys;
    if (!now.set) return keys;
    for (int key = kKitFirstKey; key <= kKitLastKey; ++key) {
        const int number = now.zoneOf(key);
        const XtSynth::Controls& c = now.zone(number);
        KitKey& made = keys.emplace_back(KitKey { number, c.on || c.osc2.on, {} });
        for (size_t i = 0; i < kKitAmounts.size(); ++i) made.amount[i] = c.*kKitAmounts[i].value;
    }
    return keys;
}

std::optional<int> PluginKitKeys::current(VSynthEmuProcessor& p) {
    const KitNow now(p);
    if (!now.set) return std::nullopt;
    const auto its = [&now](int key) { return now.zoneOf(key) == now.number; };
    const int chosen = p.apvts.state.getProperty(kKeyChosen, 0);
    if (chosen >= kKitFirstKey && chosen <= kKitLastKey && its(chosen)) return chosen;
    const auto keys = std::views::iota(kKitFirstKey, kKitLastKey + 1);
    const auto at = std::ranges::find_if(keys, its);
    return at == keys.end() ? std::nullopt : std::optional<int>(*at);
}

bool PluginKitKeys::select(VSynthEmuProcessor& p, int key, juce::String* why) {
    const KitNow now(p);
    if (!now.set || key < kKitFirstKey || key > kKitLastKey) {
        if (why != nullptr) *why = "no key " + juce::String(key) + " of a Rhythm Kit";
        return false;
    }
    if (!PluginZonePanel::select(p, now.zoneOf(key), why)) return false;
    p.apvts.state.setProperty(kKeyChosen, key, nullptr);
    return true;
}
