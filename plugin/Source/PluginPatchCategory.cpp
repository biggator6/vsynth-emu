// The playing patch's Category: see PluginPatchCategory.h (v738).
#include "PluginPatchCategory.h"
#include "PluginKit.h"
#include "PluginPatchParts.h"
#include "PluginProcessor.h"
#include "XtPatchCategory.h"

namespace {
const juce::Identifier kShown { "shownCategory" };
}

std::optional<int> PluginPatchCategory::playing(const VSynthEmuProcessor& p) {
    const std::vector<uint8_t> store = p.keptStore();
    if (store.empty() || PluginKits::playing(p) != 0 || !p.hasRom()) return std::nullopt;
    return xtPatchCategory(store);
}

bool PluginPatchCategory::give(VSynthEmuProcessor& p, int category, std::string* why) {
    if (!playing(p)) {
        if (why) *why = "no patch is loaded";
        return false;
    }
    std::vector<uint8_t> store = p.keptStore();
    if (!xtFwPatchSet(store, xtPatchCategorySets(category), why)) return false;
    PluginPatchParts::keep(p, store, 0);
    return true;
}

std::optional<int> PluginPatchCategory::shown(const VSynthEmuProcessor& p) {
    const juce::var kept = p.apvts.state[kShown];
    const int category = kept;
    if (kept.isVoid() || category < 0 || category >= kXtPatchCategories) return std::nullopt;
    return category;
}

void PluginPatchCategory::show(VSynthEmuProcessor& p, std::optional<int> category) {
    if (category) p.apvts.state.setProperty(kShown, *category, nullptr);
    else p.apvts.state.removeProperty(kShown, nullptr);
}
