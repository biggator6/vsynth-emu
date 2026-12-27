#include "XtFiles.h"
#include "XtFirmware.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// A patch file into the store, and xt_files' check: its preset waves here, a wave's own chunks in XtWaveFileCheck.cpp,
// its patches in XtPatchStoreCheck.cpp.  The store's layout and the descriptors' reads are XtPatchStore.cpp's (v187), a wave's
// chunks XtWaveFile.cpp's (v169).
namespace {
using xtfile::le32;
using xtfile::be32;
using xtfile::fail;
} // namespace

// ── A patch ──────────────────────────────────────────────────────────────────

namespace {
// What 0x89490430 checks: 0x1e, SVD0 at +2, PATaKATE at +0x10; the offset of the data at +0x18 and its length at +0x1c, big-endian.
bool patchData(const uint8_t* file, size_t size, const uint8_t*& data, size_t& bytes) {
    if (size < 0x20 || file[0] != 0 || file[1] != 0x1e || std::memcmp(file + 2, "SVD", 3) || std::memcmp(file + 0x10, "PATaKATE", 8)) return false;
    const size_t at = be32(file + 0x18);
    if (at > size) return false;
    data = file + at;
    bytes = std::min<size_t>({ (size_t)be32(file + 0x1c), size - at, (size_t)kXtPatchBytes });
    return true;
}
} // namespace

bool xtPatchRead(const uint8_t* file, size_t size, XtPatchFile& out, std::string* why) {
    out = {};
    const uint8_t* data = nullptr; size_t bytes = 0;
    if (!patchData(file, size, data, bytes)) return fail(why, "not a V-Synth patch");
    if (!xtFwPatchStore(data, bytes, out.store)) return fail(why, "the firmware's patch routines failed");
    out.name = xtPatchStoreName(out.store);
    return true;
}

std::vector<uint8_t> xtPatchFileBytes(const uint8_t* file, size_t size) {
    const uint8_t* data = nullptr;
    size_t bytes = 0;
    if (!patchData(file, size, data, bytes)) return {};
    std::vector<uint8_t> store(static_cast<size_t>(kXtPatchBytes));
    std::copy_n(data, bytes, store.begin());
    return store;
}

std::vector<uint8_t> xtPatchStoreOf(const std::vector<uint8_t>& file) {
    XtPatchFile read;
    return xtPatchRead(file.data(), file.size(), read) ? read.store : std::vector<uint8_t> {};
}

std::string xtPatchStoreName(const std::vector<uint8_t>& store) {
    std::string name;
    for (int k = 0; k < 12; ++k) name += (char)xtPatchRaw(store, 0x103 + k);
    while (!name.empty() && name.back() == ' ') name.pop_back();
    return name;
}

std::string xtPatchName(const uint8_t* file, size_t size) {
    const uint8_t* data = nullptr; size_t bytes = 0;
    if (!patchData(file, size, data, bytes) || bytes < 12) return {};
    std::string name;
    for (int k = 0; k < 12; ++k) {   // 7 bits each from bit 8: the same place in the file's layout as in the store's
        const int bit = 8 + 7 * k, at = bit / 8, shift = bit % 8;
        name += (char)((((data[at] << 8 | data[at + 1]) >> (9 - shift)) & 0x7f));
    }
    while (!name.empty() && name.back() == ' ') name.pop_back();
    return name;
}

// ── The check ────────────────────────────────────────────────────────────────
// xt_files <rom>: on the firmware's disk image, beside the ROM: every preset wave against the firmware's whole-wave routines
// (0x89529c20, 0x89529ce0), every patch's values against the firmware's reads (0x894817b0, 0x89484310), and (v600) every
// link file of Internal.prj against the preset wave it reaches.
//   xt_files <rom> wave <file.vpw> [out.raw]    what a wave holds, and its audio
//   xt_files <rom> patch <file.p00> [lo hi]     a patch's name, and the parameters lo..hi (hex) that aren't their defaults
//   xt_files <rom> extract <n> <out.vpw>        the disk image's nth preset wave as a file
// The check itself is XtFilesCheck.cpp (XT_FILES_MAIN; its own file from v671).
