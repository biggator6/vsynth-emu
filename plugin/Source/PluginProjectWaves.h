#pragma once
// A wave from outside a project taken into it by a save (PluginProjectSave.h; v703, the user's d-29 and d-30,
// 2026-12-15): what plays it (PluginPlayedWave.h) decides.  A link, or a V-Synth wave the OSC plays as its file holds
// it, is copied as it is at the next free slot, or found at the slot the folder holds it at already (v677).  Any other
// is the XT's own file of it, written after the save on the encode pool: rom.2's loader by the file's extension, the
// session's Truncate, loops and encode set as Save Wave… sets them (playedWaveEdits), its writer (xtFwWaveFile); from
// the file where the XT's loader takes it (xtFwImportWave), else (d-29) from the audio the plugin plays as a 16-bit
// 44.1 kHz WAV (playedPcmWav).  Its file "NNN name.wav", the name the XT's loader gives the outside file's
// (xtImportedWaveName).  The session keeps which file each written wave became (its property "projectWaves": the file,
// its time and what plays it), so a save that finds it in the folder takes its slot and writes no second copy.
// Message thread, but for the pool's writes.
#include "PluginPlayedWave.h"
#include "PluginProjectSave.h"
#include "XtFwWaveFile.h"
#include <juce_core/juce_core.h>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class VSynthEmuProcessor;

// A wave the XT writes after the save
struct ProjectWaveWrite {
    juce::File to;                 // its file at its slot in the project's Wave folder
    std::vector<uint8_t> wave;     // the file the XT's loader loads: the OSC's, or what the plugin plays of it
    std::string loadedAs;          // a name whose extension picks that loader
    XtWaveEdits edits;             // what the save sets on it
};

// One save's waves from outside: the project's Wave folder, the slots held, and the waves for the XT to write
struct ProjectWaveTaking {
    juce::File waves;
    ProjectSaved& report;
    int reserved = 0;                       // the highest slot a wave not yet written holds
    std::vector<ProjectWaveWrite> writes;
};

// The slot `w`'s wave takes in `t`'s folder, as above; false (and why) for a wave still encoding (no encode yet), one
// that won't copy, or one the plugin plays nothing of to convert
bool takeWave(VSynthEmuProcessor& p, const PluginPlayedWave& w, ProjectWaveTaking& t, std::optional<int>& slot,
              std::string* why);
// One write, on any thread: the XT's file of it into its place; false (and why) as xtFwWaveFile, or the file unwritten
bool writeProjectWave(const ProjectWaveWrite& w, std::string* why);
// `writes` on the encode pool, in turn; the status line then says how many the XT wrote, or the first it didn't and why
void writeTakenWaves(VSynthEmuProcessor& p, std::vector<ProjectWaveWrite> writes);
