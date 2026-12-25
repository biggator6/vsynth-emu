// What the patch box browses: see UiPatchList.h (v732).
#include "UiPatchList.h"
#include "PluginFactoryBank.h"
#include "PluginProcessor.h"
#include <utility>

namespace {
juce::String placeIn(const ListedProject& b, const juce::String& what, int at, int of) {
    return projectName(b.project) + ", " + what + juce::String(at + 1) + " of " + juce::String(of);
}

juce::String patchesWhere(const ListedProject& b, std::optional<int> at) {
    const int count = b.project.patches.size();
    if (count == 0) return "not from a project: Browse... loads a patch or a project's folder";
    return at ? placeIn(b, {}, *at, count) : projectName(b.project) + ", " + juce::String(count) + " patches";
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
      [](const ListedProject&, int) { return true; }, patchesWhere,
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
    ListedProject b { std::move(project), {} };
    for (int kit = 1; kit <= kKits; ++kit) b.kits[(size_t)kit - 1] = hasKit(b.project, kit);
    return b;
}

const PatchLister& patchLister(bool rhythm) { return kListers[rhythm ? 1 : 0]; }

std::optional<int> patchToward(const PatchLister& l, const ListedProject& b, std::optional<int> at, int by) {
    for (int i = at.value_or(-1) + by; i >= 0 && i < l.count(b); i += by)
        if (l.here(b, i)) return i;
    return std::nullopt;
}
