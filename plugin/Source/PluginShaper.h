#pragma once
// Sound Shaper on the processor (v743; HARDWARE_FIRMWARE.md {#sound-shaper}): the XT's templates out of the user's own
// V-SynthXT.rom (d-92), sought beside each copy of rom.2, in the folder over it, where the unpacker is run, and in the
// plugin's own; one loaded as a patch is, its waves the factory project's (d-94), with the setup saying what its eight
// knobs, eight switches and two pads are, which the session keeps until another patch loads.  Message thread.
#include "XtShaper.h"
#include "XtUpdateFile.h"
#include <juce_core/juce_core.h>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class VSynthEmuProcessor;

struct ShaperTemplate {
    juce::String name;                         // "Rock Lead"
    XtUpdateFile::File patch;
    std::optional<XtUpdateFile::File> setup;   // none: the XT's defaults
};

struct ShaperGroup {
    juce::String name;   // "Hard Lead"
    std::vector<ShaperTemplate> templates;
};

// What the update and rom.2 hold of it, read once a process
struct ShaperLibrary {
    XtUpdateFile update;
    XtShaperLists lists;
    std::vector<ShaperGroup> groups;
};

struct ShaperPlace {
    int group = 0, index = 0;
    bool operator==(const ShaperPlace&) const = default;
};

struct PluginShaper {
    static constexpr const char* kUpdateName = "V-SynthXT.rom";
    // None, `why` saying why, without rom.2 or the update; sought again at each call until it's found
    static std::shared_ptr<const ShaperLibrary> library(std::string* why = nullptr);
    // The update the user chose: used now, and kept for every project; false (and why) if it isn't it
    static bool choose(const juce::File& update, std::string* why = nullptr);
    // False (and why) with no such template, or in Rhythm mode
    static bool load(VSynthEmuProcessor& p, ShaperPlace at, std::string* why = nullptr);
    // The template playing, by its place; and its setup, a session's too where the update isn't found
    static std::optional<ShaperPlace> playing(const VSynthEmuProcessor& p);
    static std::optional<XtShaperSetup> setup(const VSynthEmuProcessor& p);
    static void forget(VSynthEmuProcessor& p);   // another patch loads
    // The project whose waves a template plays, and one of them put on an OSC, by its number
    static juce::File waveFolder();
    static bool setWave(VSynthEmuProcessor& p, int osc, int number, std::string* why = nullptr);
};
