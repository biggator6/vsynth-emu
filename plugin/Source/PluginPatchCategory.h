#pragma once
// The playing patch's Category, and the one the patch box browses by (v738; HARDWARE_FIRMWARE.md {#patch-category}):
// the first is in the patch's kept store, set by rom.2's setter, so a save writes it and a session keeps it, and
// nothing heard goes by it; the second is the session's own, no patch's.  Message thread.
#include <optional>
#include <string>

class VSynthEmuProcessor;

struct PluginPatchCategory {
    // None with no patch loaded, and in a Rhythm Kit
    static std::optional<int> playing(const VSynthEmuProcessor& p);
    // False, `why` saying why, with none playing or no firmware
    static bool give(VSynthEmuProcessor& p, int category, std::string* why = nullptr);
    // The one the patch box shows alone, none for every patch
    static std::optional<int> shown(const VSynthEmuProcessor& p);
    static void show(VSynthEmuProcessor& p, std::optional<int> category);
};
