#pragma once
// A wave loaded as the XT loads one (v488): the store made by rom.2's own heap, as its init makes it, and a file put
// in it by the XT's one .wav loader (0x894939d0), which both a project's load and a plain file's import call: an XT
// file's blocks as they are, a plain file's made as the import makes them (LITE, its default vpsc and vplp).  Its file
// calls answered from the file's bytes.  HARDWARE_FIRMWARE.md {#wave-import-read}, {#wave-loader}.
#include "Sh4Interp.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xtfw {

// [FW] two of the loaders a project's load calls by a file's extension (0x89496e30, research/LIBRARIAN_PLAN.md
// {#lib-xt}): a .wav's (an XT file, or a plain one it imports) and a .w00's, a link to a preset wave (v607)
inline constexpr uint32_t kWavLoader = 0x894939d0, kLinkLoader = 0x89494e00;
// [FW] the loader a project's load (0x89496e30) and Import Files (0x894970b0, {#wave-import-read}) give each extension
// (out of XtFwSave.cpp in v610, for the import's second user)
struct Loader {
    std::string_view extension;
    uint32_t at;
};
inline constexpr std::array<Loader, 4> kLoaders { { { ".wav", kWavLoader }, { ".aif", 0x89495580 },
                                                    { ".vpw", 0x89494620 }, { ".w00", kLinkLoader } } };
// The loader for `extension` (".wav", as the file's, its case as it is): none for one no loader takes
std::optional<uint32_t> loaderFor(std::string_view extension);
// [FW] the store's key for wave number `number` (001…999): number + 2999, wave 001's key 3000 (0x894a9d00, 0x8949f380)
constexpr uint32_t waveKey(int number) {
    return static_cast<uint32_t>(number) + 2999u;
}

// The file a loader reads, and where it is in it; it must outlive the machine it is given to (its calls stay hooked)
struct WaveIn {
    const std::vector<uint8_t>& bytes;
    std::string path;   // the path the loader is given: its name the wave's (less an "NNN " prefix, 12 characters)
    uint32_t at = 0;
    uint32_t loader = kWavLoader;
};

// rom.2's file calls a reader makes (open, stat, read, seek, close) answered from `in`'s bytes: the loaders', and the
// .s00 readers' (v607)
void answerReads(Sh4& c, WaveIn& in);
// The store's heap: what a wave of up to a minute and its edits take, and so what it has unless a wave needs more.  The
// XT's has 48 MB (0x894a0840)
inline constexpr uint32_t kStoreHeapBytes = 0xc00000;
// The heap for a store holding `wave` (a .wav file, as the loader would make it: 16 bits at 44.1 kHz), and `edited` bytes
// more: kStoreHeapBytes, and for a long wave three times it past that (it, its copy as a block is resized, its bands or
// its Undo; v726: v721's takes of more than a minute were refused, the store full).  At most kStoreHeapMost, where the
// XT's own refusal says a wave is too long
inline constexpr uint32_t kStoreHeapMost = 0x10000000;
uint32_t storeBytesFor(const std::vector<uint8_t>& wave, std::size_t edited = 0);
// The store made on `c`, empty, as the loaders find it: the low page they read and write, its heap of `heapBytes`, its
// lookups' override unset; false (and why) if the heap isn't made.  loadIntoStore's first part, and a project's load's
// (v608)
bool makeStore(Sh4& c, std::string* why, uint32_t heapBytes = kStoreHeapBytes);
// The store made on `c`, its heap of `heapBytes`, and `in` loaded into it by its loader as wave `key` (rom.2's: the
// wave's number + 3000); false, and why (the loader's answer), if it refuses
bool loadIntoStore(Sh4& c, WaveIn& in, uint32_t key, std::string* why, uint32_t heapBytes = kStoreHeapBytes);
// The same into the store `c` has already, beside its waves (v726)
bool loadBeside(Sh4& c, WaveIn& in, uint32_t key, std::string* why);
struct Machine;
// A machine whose store holds `in`'s file as wave `key`, its RAM and store of the size the wave and `edited` bytes more
// need; none (and why) with no image or a refusal.  `in` must outlive it (out of XtFwWaveFile.cpp in v726)
std::unique_ptr<Machine> machineHolding(WaveIn& in, uint32_t key, std::string* why, std::size_t edited = 0);
// The store's wave number `wave` (rom.2's, from 0) as the SAMPLE screen's Edit button leaves it before the edit screen
// opens (0x8944b460 → 0x8949f2e0, v726): a band wave's samples made again from its bands, any other as it is
bool openForEdit(Sh4& c, uint32_t wave, std::string* why);

} // namespace xtfw
