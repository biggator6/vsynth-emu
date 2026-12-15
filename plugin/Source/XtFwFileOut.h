#pragma once
// A firmware writer run in the interpreter, the OS's file calls it makes answered by hooks (v482, out of v602's
// XtFwPatchFile.cpp): the open gives a handle, each write is kept whole, the close succeeds, and the remove a writer
// calls when a write comes up short is noted.  The .p00 writer's (XtFwPatchFile.cpp) and the wave writer's
// (XtFwWaveFile.cpp): rom.2's own open, write, close and remove, the same four for both.
#include "Sh4Interp.h"
#include <cstdint>
#include <string>
#include <vector>

namespace xtfw {

// A writer and what it is given: its address, called with (path, arg), the path put at `pathAt` first
struct Writer {
    uint32_t at = 0, pathAt = 0;
    const char* path = "";
    uint32_t arg = 0;
};

// The text at `at` in `c`'s memory, to its NUL (v607: a path a writer opens)
std::string machineText(Sh4& c, uint32_t at);
// What a writer's file calls did to one file: the path it opened, the bytes it wrote, in order, and whether it removed
// the file
struct Written {
    std::string path;
    std::vector<uint8_t> bytes;
    bool removed = false;
};
// The four calls hooked on `c` into `files`, a file each open, which must outlive the calls (v607, out of runWriter
// for the project save's, which open a file each: XtFwSave.cpp)
void captureWrites(Sh4& c, std::vector<Written>& files);
// The writer run on `c`: the bytes it wrote, in order, every file's.  False, and why, if the call faults, or the writer
// removed a file or didn't answer 1 (all of it written).
bool runWriter(Sh4& c, const Writer& w, std::vector<uint8_t>& file, std::string* why);

} // namespace xtfw
