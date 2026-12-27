#pragma once
// rom.2's project save as Clean Project runs it after the clean (v607; HARDWARE_FIRMWARE.md {#clean-files}), in the
// interpreter: the task (0x8948de90) empties the project's folder (0x89484cd0) and saves it again (0x8948db30), its
// three .s00 files (0x89477ce0, 0x89477ee0, 0x89477b90), its waves (0x89497750) and its patches (0x8948ff90).  Each
// part run here on what the model gives it, its folder and file calls answered and the files it writes caught: what
// the XT leaves in the project's folder, to check the model's plan by (XtProjectCleanFilesCheck.cpp).  Not for the
// audio thread.  Needs xtFwOpen.
#include "Sh4Interp.h"
#include "XtFwWaveLoad.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// A file the save wrote: its name in its folder, and its bytes
struct XtFwSavedFile {
    std::string name;
    std::vector<uint8_t> bytes;
};

// The project's folder as the save and a project's load (XtFwLoad.h, v608) are given it: the project object's path
inline constexpr char kXtFwProjectPath[] = "A:\\SAVE.PRJ\\";
// The project object and the calls every part of the save makes answered on `c` (v608: a project's load's too)
void xtFwAnswerProject(Sh4& c);
// The patches' save run on `c`, whose bank is laid out, its writer run: each file it writes in Patch, in its order;
// none (and why) if it fails.  xtFwSavePatches' part after its machine (v608: a project's load's)
std::optional<std::vector<XtFwSavedFile>> xtFwSavePatchesOn(Sh4& c, std::string* why);
// The waves' save run on `c`, whose store holds the waves, its two writers watched: the name of each file it writes in
// Wave, in its order; none (and why) if it fails.  xtFwSaveWave's part after its load (v608: a project's load's)
std::optional<std::vector<std::string>> xtFwSaveWavesOn(Sh4& c, std::string* why);

// The patches' save (0x8948ff90) on `stores`, the bank's 512 as the clean leaves them, its writer (0x8948fc30) run:
// each file it writes in Patch, in its order; none (and why) if it fails
std::optional<std::vector<XtFwSavedFile>> xtFwSavePatches(const std::vector<std::vector<uint8_t>>& stores,
                                                          std::string* why);
// The waves' save (0x89497750) with one wave held, `file` (named `fileName`) loaded at number `slot` by the loader the
// project's load gives its extension (0x89496e30): the name it writes for it in Wave, by a user wave's writer
// (0x89496590) or a link's (0x89496a30), each watched, not run, as the name's own extension says (one branch of the
// save picks both); none (and why) for an extension no loader takes, a loader's refusal, or a save that writes other
// than one file
std::optional<std::string> xtFwSaveWave(const std::vector<uint8_t>& file, const std::string& fileName, int slot,
                                        std::string* why);
// rom.2's three .s00 files, in the save's order; `object` is where each one's reader leaves it and its writer takes it
enum class XtFwSystemFile : size_t { palette, templates, system };
uint32_t xtFwSystemObject(XtFwSystemFile f);
// `bytes` as `f`'s reader is given them on `c`: it must outlive `c`'s calls
xtfw::WaveIn xtFwSystemIn(Sh4& c, XtFwSystemFile f, const std::vector<uint8_t>& bytes);
// `in` read by `f`'s reader into its object; false (and why) if it is refused
bool xtFwSystemRead(Sh4& c, XtFwSystemFile f, xtfw::WaveIn& in, std::string* why);
// `f`'s object as its writer writes it; none (and why) if it fails, or writes another file
std::optional<std::vector<uint8_t>> xtFwSystemWritten(Sh4& c, XtFwSystemFile f, std::string* why);
// The three .s00 files' names, in the save's order, as rom.2 has them (0x897a7da0 Palette, 0x897a7d00 Template,
// 0x897a7d6c System)
std::vector<std::string> xtFwSystemNames();
// The .s00 file `name` (one of the three), its `bytes` read by its reader into its object and written again by its
// writer: what the save writes; none (and why) for another name, a reader or writer that fails, or a writer that writes
// another file
std::optional<std::vector<uint8_t>> xtFwSaveSystem(const std::string& name, const std::vector<uint8_t>& bytes,
                                                   std::string* why);
