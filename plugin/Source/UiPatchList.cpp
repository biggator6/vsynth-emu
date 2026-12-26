// What the patch box browses: see UiPatchList.h (v732).
#include "UiPatchList.h"
#include "PluginFactoryBank.h"
#include "PluginProcessor.h"
#include "XtPatchCategory.h"
#include <utility>

namespace {
juce::String placeIn(const ListedProject& b, const juce::String& what, int at, int of) {
    return projectName(b.project) + ", " + what + juce::String(at + 1) + " of " + juce::String(of);
}

bool patchThere(const ListedProject& b, int i) {
    return !b.category || b.categories[(size_t)i] == *b.category;
}

juce::String patchesWhere(const ListedProject& b, std::optional<int> at) {
    const int all = b.project.patches.size();
    if (all == 0) return "not from a project: Browse... loads a patch or a project's folder";
    int count = 0, before = 0;   // those there, and of them the ones before the one playing
    for (int i = 0; i < all; ++i) {
        const int there = patchThere(b, i) ? 1 : 0;
        count += there;
        before += at && i < *at ? there : 0;
    }
    const juce::String of = b.category ? b.categoryName + ", " : juce::String();
    if (at && patchThere(b, *at)) return placeIn(b, of, before, count);
    return projectName(b.project) + ", " + of + juce::String(count) + " patches";
}

// A kit's name, its first patch's; one with no patch in the project says so
juce::String kitName(const ListedProject& b, int i) {
    if (!b.kits[(size_t)i]) return kitLabel(i + 1) + "  (none of its patches here)";
    const juce::File first = patchNumbered(b.project, kitPatchNumber(i + 1, 0));
    return (kitLabel(i + 1) + "  " + patchNameOfFile(first).trim()).trimEnd();
}

// The patches', then the kits'
constexpr std::array<PatchLister, 2> kListers { {
    { [](const ListedProject& b) { return b.project.patches.size(); },
      [](const VSynthEmuProcessor&, const ListedProject& b) { return b.project.at; },
      [](const ListedProject& b, int i) { return b.project.patches[i].getFileNameWithoutExtension(); },
      patchThere, patchesWhere,
      [](VSynthEmuProcessor& p, const ListedProject& b, int i, std::string*) {
          browsePatch(p, b.project.patches[i]);   // a failure is the status line's
          return true;
      } },
    { [](const ListedProject&) { return kKits; },
      [](const VSynthEmuProcessor& p, const ListedProject&) { return std::optional<int>(PluginKits::playing(p) - 1); },
      kitName, [](const ListedProject& b, int i) { return b.kits[(size_t)i]; },
      [](const ListedProject& b, std::optional<int> at) { return placeIn(b, "kit ", at.value_or(0), kKits); },
      [](VSynthEmuProcessor& p, const ListedProject& b, int i, std::string* why) {
          return PluginKits::load(p, b.project, i + 1, why);
      } },
} };
} // namespace

ListedProject listedProject(ProjectPatches project) {
    ListedProject b;
    b.project = std::move(project);
    for (int kit = 1; kit <= kKits; ++kit) b.kits[(size_t)kit - 1] = hasKit(b.project, kit);
    return b;
}

void listCategory(ListedProject& b, std::optional<int> category) {
    b.category.reset();
    b.categories.clear();
    const std::vector<std::string> names = category ? xtPatchCategoryNames() : std::vector<std::string> {};
    if (names.empty()) return;
    b.categoryName = juce::String(names[(size_t)*category]);
    for (const juce::File& file : b.project.patches) {
        const auto bytes = fileBytesOf(file);
        b.categories.push_back(bytes ? xtPatchCategoryOfFile(bytes->data(), bytes->size()) : 0);
    }
    b.category = category;
}

ListedProject everyCategory(ListedProject b) {
    b.category.reset();
    return b;
}

juce::String categoryWords(const ListedProject& b) {
    return b.category ? ", " + b.categoryName : juce::String();
}

const PatchLister& patchLister(bool rhythm) { return kListers[rhythm ? 1 : 0]; }

std::optional<int> patchToward(const PatchLister& l, const ListedProject& b, std::optional<int> at, int by) {
    for (int i = at.value_or(-1) + by; i >= 0 && i < l.count(b); i += by)
        if (l.here(b, i)) return i;
    return std::nullopt;
}
