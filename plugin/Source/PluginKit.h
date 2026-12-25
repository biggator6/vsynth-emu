#pragma once
// A Rhythm Kit in the plugin (v732; HARDWARE_FIRMWARE.md {#rhythm-kit-load}; the user's d-37, a PATCH / RHYTHM switch in
// the patch box).  A kit is five patches of a project, by their numbers: R01's 493 to 497, and five on for each kit
// [MAN p. 102] [FW 0x897a0f80].  Its first patch loads as any patch does, onto the parameters, the effects and the
// arpeggio, which a kit takes from it; the other four go behind it as the synth's other parts (XtZones::kit, v731),
// each its settings and waves.  The session keeps them ("kitNumber", "kitStores").  Message thread, all of it.
#include "PluginProject.h"
#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

class VSynthEmuProcessor;

inline constexpr int kKits = 4, kKitPatches = 5, kKitFirst = 493;   // R01…R04 [MAN p. 102]
// The number in its project of kit `kit`'s (1…4) patch of slot `slot` (0…4): the keys' octave from C2 on
constexpr int kitPatchNumber(int kit, int slot) { return kKitFirst + (kit - 1) * kKitPatches + slot; }
juce::String kitLabel(int kit);   // "R01"

// The kit behind a patch: its number, 0 for a patch alone, and the stores of its slots 1…4
struct PluginKit {
    int number = 0;
    std::array<std::vector<uint8_t>, kKitPatches - 1> stores;
};

struct PluginKits {
    // Kit `kit` of the project whose patches are `from`: a number the project hasn't plays an initialized patch, as the
    // XT's empty numbers do, and is said with what else isn't here.  False, `why` saying why, with no firmware, a file
    // that isn't a patch, or none of the five there; the patch or kit playing goes on then
    static bool load(VSynthEmuProcessor& p, const ProjectPatches& from, int kit, std::string* why = nullptr);
    // RHYTHM and PATCH, as the XT's mode menu [FW 0x894764f0]: in, the patch browsed kept to come back to, and the kit
    // played last (else the project's first); out, that patch loaded again, else the project's first patch
    static bool enter(VSynthEmuProcessor& p, const ProjectPatches& from, std::string* why = nullptr);
    static bool leave(VSynthEmuProcessor& p, const ProjectPatches& from, std::string* why = nullptr);
    // Which kit plays, 0 for a patch
    static int playing(const VSynthEmuProcessor& p);
};

// A project's file for its patch `number`, by its name's three digits; none without one
juce::File patchNumbered(const ProjectPatches& from, int number);
// Whether any of kit `kit`'s five is in the project, false for a number that is no kit's; and the first
// kit that is, 0 for none
bool hasKit(const ProjectPatches& from, int kit);
int firstKit(const ProjectPatches& from);

// The session's, both ways: a patch alone takes the kit's words out; none, or a word of theirs unread, is a patch
void kitToState(juce::ValueTree& state, const PluginKit& kit);
PluginKit kitFromState(const juce::ValueTree& state);
