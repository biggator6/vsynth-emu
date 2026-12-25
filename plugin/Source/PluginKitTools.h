#pragma once
// The tools of the XT's RHYTHM menu on the kit playing (v735; HARDWARE_FIRMWARE.md {#kit-tools}): its name, its Init and
// its Delete; its Write, which also copies a kit to another number, is saveKit (PluginProjectSave.h).  Message thread.
#include "PluginKit.h"
#include <juce_core/juce_core.h>
#include <functional>
#include <string>

class VSynthEmuProcessor;

inline constexpr int kKitNameChars = 12;   // [FW] a patch's name

// What takes a deleted kit's file: the Trash; a check's own folder
using KitDiscard = std::function<bool(const juce::File&)>;
inline bool toTrash(const juce::File& file) { return file.moveToTrash(); }

struct PluginKitTools {
    // The kit's name, which is its first patch's [FW 0x893b2a40]: `name`, its spaces at the ends off.  In the session at
    // once, in the file when the kit is saved.  False, `why` saying why, for an empty one, one past twelve characters or
    // of a character the XT's file names don't take, or with no kit playing
    static bool name(VSynthEmuProcessor& p, const juce::String& name, std::string* why = nullptr);
    // rom.2's RHYTHM Init on the five (xtFwKitInit): the kit's number and its files stay, so a save is over them
    static bool init(VSynthEmuProcessor& p, std::string* why = nullptr);
    // Kit `kit`'s patches in `from` to the Trash; the kit playing goes on, and can be saved there again.  Refused for a
    // kit with no patch there and in the factory project, whose files the LIBRARY page doesn't change either (d-25)
    static bool remove(const ProjectPatches& from, int kit, std::string* why = nullptr,
                       const KitDiscard& discard = toTrash);
    // The kit playing's five are saved: a number that had no patch isn't among what the patch box says isn't here
    static void nowHere(VSynthEmuProcessor& p);
    // Why `remove` would be refused, empty where it wouldn't
    static juce::String whyKept(const ProjectPatches& from, int kit);
};
