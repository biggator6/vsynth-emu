#pragma once
// What the patch box browses (v732; research/UI_DESIGN.md {#patch-box}): a project's patches, or in Rhythm mode its four
// kits.  Each is a row of one table (patchLister): how many there are, which one plays, each one's name and whether it
// is there, where the box says it is, and its load; the box's arrows, menu and line go by the row alone.  With a
// category browsed by (v738), a patch of another isn't there.
#include "PluginKit.h"
#include "PluginProject.h"
#include <array>
#include <optional>
#include <string>
#include <vector>

class VSynthEmuProcessor;

// A project as the box last listed it, and which of its kits have a patch there (hasKit), found once with it
struct ListedProject {
    ProjectPatches project;
    std::array<bool, kKits> kits {};
    std::optional<int> category;       // the one browsed by (v738), its name, and each patch's own, read with it
    juce::String categoryName;
    std::vector<int> categories;
};
// `category`'s patches alone, or every one; every one, too, with no firmware to name it by
void listCategory(ListedProject& b, std::optional<int> category);
// The project with none browsed by, whatever the box's is: the copy window's, whose source is any patch
ListedProject everyCategory(ListedProject b);
// ", Pad/Strings" for a project browsed by one, else nothing
juce::String categoryWords(const ListedProject& b);
ListedProject listedProject(ProjectPatches project);

struct PatchLister {
    int (*count)(const ListedProject&);
    std::optional<int> (*at)(const VSynthEmuProcessor&, const ListedProject&);
    juce::String (*name)(const ListedProject&, int);
    bool (*here)(const ListedProject&, int);
    juce::String (*where)(const ListedProject&, std::optional<int> at);
    bool (*load)(VSynthEmuProcessor&, const ListedProject&, int, std::string* why);
};
const PatchLister& patchLister(bool rhythm);

// The next that is there from `at`, `by` −1 or 1 at a time; from none, the first by 1.  None at the end
std::optional<int> patchToward(const PatchLister& l, const ListedProject& b, std::optional<int> at, int by);
