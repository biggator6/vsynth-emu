#pragma once
// The wave files xt_files' Import Wave check imports (v610, XT_FILES_MAIN; XtProjectImportWaveCheck.cpp): files it
// makes, a .wav of each kind rom.2's .wav loader reads or refuses ({#wave-import-read}: its channels, widths, rates,
// formats, a file cut short, an empty one), AIFFs of the same kinds, a file of another extension; then the files found:
// at the top of each project beside the ROM (the user's raw WAVs), the first few in its Wave folder (XT waves), and the
// first few .vpw waves of each V-Synth project among the Roland software beside analysis/ (<repo>/Vsynth_Software).
#if defined(XT_FILES_MAIN) || defined(XT_VC2WAVES_MAIN) || defined(XT_VC2SYNTH_MAIN)
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// A file to import: its name, its bytes, the loader's answer {#wave-import-read} reads for it (none where unread: an
// .aif's, a file found), and the name its record has once imported, as the check's table says it (none for a file found
// or refused: the XT's own Import Files names one found, and a refused one has none)
struct XtImportTestWave {
    std::string name;
    std::shared_ptr<const std::vector<uint8_t>> bytes;
    std::optional<int> answer;
    std::optional<std::string> loaded;
    bool made = false;   // made by the check, not found
};
// The files the checks make (XtMadeWaves.cpp)
std::vector<XtImportTestWave> xtMadeTestWaves();
// They, then those found beside the ROM's projects, in their names' order
std::vector<XtImportTestWave> xtImportTestWaves(const std::string& rom);
#endif
