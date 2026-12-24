#pragma once
// A wave saved as the XT saves one (v482): rom.2's writer (0x89496590) run in the interpreter on the wave as the XT's
// own .wav loader put it in its store (v488, XtFwWaveLoad.h: an XT file's blocks, a plain file imported LITE; a band
// wave's bands made by rom.2's rebuild in the load's finish), its samples through rom.2's own data device, the OS's
// file calls hooked (XtFwFileOut.h).  What it writes is the XT's .wav: RIFF, fmt, then vpfl (the reader's own, built
// from the other blocks' sizes), vmdl, vpsc, vpno, vplp, vpdt, LIST, rdmd and data, each the wave has.
// HARDWARE_FIRMWARE.md {#wave-writer-read}, {#wave-writer}, {#wave-writer-bands}, {#wave-loader}.
#include "XtFiles.h"
#include "XtFwEvents.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// [FW] whether a wave of this type plays through its bands (3 to 5: BACKING and ENSEMBLE), its samples given to the
// writer by their device (0x894a45c0) and not from its data block
inline bool xtWaveHasBands(int type) {
    return type >= 3 && type <= 5;
}

// A wave's loop points as its vplp keeps them, in frames, named as XtWaveFile names them: +4 the forward loop's start,
// +8 its end, +0xc the backward loop's end (its upper point), +0x10 its start (v486)
struct XtWaveLoops {
    long loopStart = 0, loopEnd = 0, bwdEnd = 0, bwdStart = 0;
};
// A Truncate's Edit Start and End, in frames, both kept (v487)
struct XtWaveCut {
    long from = 0, to = 0;
};
// An Encode EXECUTE on the saved wave (v490): its type (1 SOLO, 3 BACKING, 5 ENSEMBLE), the depth its detection runs at,
// and the event edits made on it, in order (XtFwEvents.h)
struct XtWaveEncode {
    int type = 1, depth = 64;
    std::vector<XtFwEventEdit> events;
};
// The SAMPLE Information screen's settings of a wave (v730, [MAN] p. 112): its Original Pitch (a key, 0 … 127), its
// Original Fine Tune in cents (-50 … +50), its Original Tempo (BPM x 10000) and its two Loop Modes (0 One Shot, 1 One
// Way, 2 Alternate), named and kept as XtWaveFile has them.  HARDWARE_FIRMWARE.md {#wave-info}
struct XtWaveInfo {
    int originalKey = 60, headerCents = 0, tempo = 1200000, fwdMode = 1, bwdMode = 1;
    bool operator==(const XtWaveInfo&) const = default;
};
// What the session changes of a wave before it's saved, each set on the store's entry as the XT's own screens set it:
// Truncate by rom.2's edit engine (the edit screen's, v487), then the loops by its loop setter (0x894a4e30, the Loop
// FWD and BWD screens', v486), as the XT's screen sets them after a Truncate, then the encode (the Encode screen's,
// v490), which takes the loops as they are when it opens
struct XtWaveEdits {
    std::optional<XtWaveCut> cut;
    std::optional<XtWaveLoops> loops;
    std::optional<XtWaveEncode> encode;
    std::optional<XtWaveInfo> info;
};

// The .wav `wave` (an XT file, or a plain one the loader imports) loaded as the XT loads it, `edits` set on it, then
// written as the XT writes a wave.  False, and why, with no image, a file the loader refuses (its answer), a Truncate
// refused or a band wave's (open), a setter that fails, or a write the writer gives up.  v703: loaded by the loader
// `fileName`'s extension picks (xtfw::loaderFor: ".wav", ".aif", ".vpw", ".w00"), a .wav's unless given; none for
// another extension
bool xtFwWaveFile(const std::vector<uint8_t>& wave, std::vector<uint8_t>& file, std::string* why = nullptr,
                  const XtWaveEdits& edits = {}, const std::string& fileName = "wave.wav");

// A file put in the store as rom.2's Import Files puts one (0x8948dff0, {#wave-import-read}): the loader its name's
// extension picks (xtfw::kLoaders), given the file's path, and, when `file` is given, the wave written by the XT's
// writer (v610, d-24: what a project's load of the same file must hold).  False, and why, for an extension no loader
// takes, or the loader's refusal (its answer)
bool xtFwImportWave(const std::vector<uint8_t>& bytes, const std::string& fileName, std::vector<uint8_t>* file,
                    std::string* why = nullptr);
class Sh4;
// The store's wave `key` (xtfw::waveKey) written by rom.2's writer on `c`, the machine that holds it (v610: after a
// project's load, XtFwLoad.h, whose save watches the writer, unhooked here); false, and why, as xtfw::runWriter
bool xtFwWriteWaveOn(Sh4& c, uint32_t key, std::vector<uint8_t>& file, std::string* why);
