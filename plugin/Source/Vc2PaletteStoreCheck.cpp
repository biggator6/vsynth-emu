// xt_vc2patch's part for the Patch Palette (v814; Vc2PaletteStore.h): the disk image's "VC-2 Palette.s00" and `cases`
// drawn palettes put in it, each entry against rom.4's own read of its record (0x89320ed0 aims a read object at an entry,
// 0x89320ef0 reads its four values) and its own patch for them (0x89318a20, its count of patches drawn); every patch's
// call called back; the file put back as it was read, byte for byte, a drawn one leaving all but the entries alone; and
// files that aren't one, refused.  XT_VC2PATCH_MAIN only.
#ifdef XT_VC2PATCH_MAIN
#include "Vc2PaletteStore.h"
#include "Vc2PatchCheck.h"
#include <array>
#include <random>

namespace {
// [FW] The aim (obj, 1 to 64), the read (obj, out) and the patch (in, out); the store object, its maker, where the
// entries are in memory, and the word that counts the user's patches
constexpr uint32_t kAimEntry = 0x89320ed0, kReadEntry = 0x89320ef0, kPatchOf = 0x89318a20;
constexpr uint32_t kStore = 0x89961250, kMakeStore = 0x8931a640, kEntriesAt = 0x89adda10, kCount = 0x899613e8 + 4;
constexpr uint32_t kRead = kVc2Object + 0x100, kPatch = kVc2Object + 0x200;
constexpr size_t kHead = 0x30, kEntry = 4;   // [FW] the file's bytes before the entries, and an entry's
constexpr int kMostPatches = 512, kMics = 8;
constexpr uint8_t kOwnBits[kEntry] = { 0x7f, 0xff, 0xff, 0xc0 };   // [FW] an entry's four values: the Switch over them

using File = std::vector<uint8_t>;

struct RomEntry {
    bool ran = false;
    int patch = 0, mic = 0;
};

// Entry `n` as rom.4 reads it, among `patches` of the user's
RomEntry romEntry(Vc2Fw& fw, size_t n, int patches) {
    const uint8_t count[] = { (uint8_t)(patches & 0xff), (uint8_t)(patches >> 8) };
    fw.cpu.write(kCount, count, sizeof count);
    RomEntry e;
    e.ran = fw.call(kAimEntry, { kVc2Object, (uint32_t)n + 1 }) && fw.call(kReadEntry, { kVc2Object, kRead })
            && fw.call(kPatchOf, { kRead, kPatch });
    std::array<uint8_t, 4> read {}, patch {};
    fw.cpu.read(kRead, read.data(), read.size());
    fw.cpu.read(kPatch, patch.data(), patch.size());
    e.patch = patch[2] | patch[3] << 8;
    e.mic = read[3];
    return e;
}

void entriesAgainstRom(Vc2Fw& fw, const File& file, const std::string& which, int patches, Vc2PatchTally& t) {
    Vc2PaletteKept kept;
    if (!vc2PaletteRead(file, kept)) return t.differs(which + " didn't read");
    fw.cpu.write(kEntriesAt, file.data() + kHead, file.size() - kHead);
    for (size_t n = 0; n < kept.size(); ++n, ++t.compared) {
        const RomEntry e = romEntry(fw, n, patches);
        const int mine = kept[n].patch <= patches ? kept[n].patch : 0;   // of a project with that many
        if (!e.ran || e.patch != mine || e.mic != kept[n].mic)
            t.differs(which + ", entry " + std::to_string(n + 1) + ": patch " + std::to_string(mine) + ", mic "
                      + std::to_string(kept[n].mic) + "; rom.4's " + std::to_string(e.patch) + ", "
                      + std::to_string(e.mic));
    }
}

Vc2PaletteKept drawnEntries(std::mt19937& rng) {
    Vc2PaletteKept kept;
    for (Vc2PaletteEntry& e : kept)
        e = { (int)(rng() % (unsigned)(kMostPatches + 1)), 1 + (int)(rng() % (unsigned)kMics) };
    return kept;
}

// Entries whose calls are drawn whole: a Bank Select of the user's seven times in eight, any LSB and Program Change
File drawnCalls(const File& like, std::mt19937& rng) {
    constexpr uint8_t kUserBank = 0xd7;   // [FW] the Switch on, over MSB 87
    File f = like;
    Vc2PaletteKept mics = drawnEntries(rng);
    if (!vc2PalettePut(mics, f)) return {};
    for (size_t n = kHead; n < kHead + kEntry * kVc2PaletteEntries; n += kEntry) {
        f[n] = rng() % 8 != 0 ? kUserBank : (uint8_t)rng();
        f[n + 1] = (uint8_t)(rng() % 14);                       // the LSB, 0 to 6 with the Program Change's top bit
        f[n + 2] = (uint8_t)((rng() & 0xfc) | (f[n + 2] & 3));   // its rest, over the mic setting's own bits
    }
    return f;
}

bool onlyEntriesMoved(const File& was, const File& is) {
    if (was.size() != is.size()) return false;
    for (size_t n = 0; n < was.size(); ++n) {
        const size_t in = n - kHead;   // past the end for the head
        const uint8_t own = n >= kHead && in < kEntry * kVc2PaletteEntries ? kOwnBits[in % kEntry] : 0;
        if (((was[n] ^ is[n]) & ~own & 0xff) != 0) return false;
    }
    return true;
}
} // namespace

long vc2PatchPalettes(Vc2Fw& fw, const File& file, int cases, int seed) {
    Vc2PatchTally t { "patch palettes" };
    if (!fw.call(kMakeStore, { kStore })) t.differs("rom.4's store wasn't made");
    entriesAgainstRom(fw, file, "the image's", kMostPatches, t);
    Vc2PaletteKept kept;
    File back = file;
    if (!vc2PaletteRead(file, kept) || !vc2PalettePut(kept, back) || back != file)
        t.differs("the image's palette put back moved bytes");
    for (int patch = 0; patch <= kMostPatches; ++patch, ++t.compared)
        if (vc2PatchCalled(vc2PatchCall(patch)) != patch) t.differs("patch " + std::to_string(patch) + "'s call");
    std::mt19937 rng((unsigned)seed);
    for (int k = 0; k < cases; ++k) {
        const std::string which = "drawn palette " + std::to_string(k);
        entriesAgainstRom(fw, drawnCalls(file, rng), which + "'s calls", 1 + (int)(rng() % kMostPatches), t);
        const Vc2PaletteKept drawn = drawnEntries(rng);
        File into = file;
        if (!vc2PalettePut(drawn, into) || !vc2PaletteRead(into, kept) || kept != drawn)
            t.differs(which + " isn't as put");
        if (!onlyEntriesMoved(file, into)) t.differs(which + " moved more than its entries");
        entriesAgainstRom(fw, into, which, kMostPatches, t);
    }
    vc2OthersRefused(file, t, [](File& bad) {
        Vc2PaletteKept any {};
        return vc2PaletteRead(bad, any) || vc2PalettePut(any, bad) || any != Vc2PaletteKept {};
    });
    return t.say("entries and calls, over the image's file and " + std::to_string(cases) + " drawn");
}
#endif
