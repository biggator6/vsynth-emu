// xt_vc2chord's part for the chords in a project's system file (v809; Vc2ChordStore.h): the disk image's own "VC-2
// System.s00" and `cases` drawn chords put in it, the Grid and every note as vc2ChordsRead has them against rom.4's own
// reads of the record (0x89320790 aims a read object at the system's block, 0x89324350 reads an ID on it); the file put
// back as it was read, byte for byte, a drawn one leaving its head and the rest of the record alone; and files that
// aren't one, refused.  XT_VC2CHORD_MAIN only.
#ifdef XT_VC2CHORD_MAIN
#include "Vc2ChordMemoryCheck.h"
#include "Vc2ChordStore.h"
#include "Vc2Params.h"
#include <algorithm>
#include <cstdio>
#include <random>

namespace {
constexpr uint32_t kAimSystem = 0x89320790, kReadId = 0x89324350, kReader = 0x8C0F0000;
constexpr size_t kRecordFrom = 0x20;   // [FW] the file's bytes before the record
constexpr size_t kGridFrom = kRecordFrom + 24 + 0x1e;   // [FW] the Grid's byte, the system's block at the record's +24
constexpr int kGridBits = 0xe0, kMostGrid = 5;

using File = std::vector<uint8_t>;

struct FileTally {
    Vc2Fw& fw;
    bool first;
    long compared = 0, different = 0;
    void same(const std::string& what, int mine, int theirs) {
        ++compared;
        if (mine == theirs) return;
        ++different;
        if (first) std::printf("  %s: %d, rom.4's %d\n", what.c_str(), mine, theirs);
    }
    void holds(const std::string& what, bool is) { same(what, is ? 1 : 0, 1); }
    // An ID of the system's block as rom.4 reads it from the file's record
    int read(const File& file, int id) {
        fw.cpu.write(Vc2System::kRecordAt, file.data() + kRecordFrom, Vc2System::kRecordBytes);
        uint32_t value = 0;
        const bool aimed = fw.call(kAimSystem, { kReader });
        const uint32_t at = fw.cpu.rd32(kReader + 4);
        const bool got = aimed && fw.call(kReadId, { at, static_cast<uint32_t>(id) }, &value);
        return got ? static_cast<int>(value) : INT32_MIN;
    }
    void againstRom(const File& file, const std::string& which) {
        Vc2ChordsKept kept;
        holds(which + " read", vc2ChordsRead(file, kept));
        same(which + ", the Grid", kept.grid, read(file, kVc2ChordGrid));
        for (size_t name = 0; name < Vc2Chords::kNames; ++name)
            for (size_t n = 0; n < Vc2Chords::kNotes; ++n) {
                const int id = vc2ChordId(name, n);
                same(which + ", ID " + std::to_string(id), kept.chords.note[name][n], read(file, id));
            }
    }
};

Vc2ChordsKept drawnChords(std::mt19937& rng) {
    const auto below = [&rng](int n) { return static_cast<int>(rng() % static_cast<unsigned>(n)); };
    Vc2ChordsKept kept;
    kept.grid = below(kMostGrid + 1);
    for (auto& chord : kept.chords.note)
        std::ranges::generate(chord, [&] { return static_cast<uint8_t>(below(Vc2Chords::kOff + 1)); });
    return kept;
}

void refusals(const File& file, FileTally& t) {
    File shortened = file, model = file, chunk = file, bytes = file;
    shortened.pop_back();
    model[2] ^= 1;
    chunk[0x10] ^= 1;
    bytes[0x1f] ^= 1;
    for (File bad : { File(), shortened, model, chunk, bytes }) {
        const File as = bad;
        Vc2ChordsKept kept;
        const bool read = vc2ChordsRead(bad, kept), put = vc2ChordsPut(kept, bad);
        t.holds("a file that isn't one, refused", !read && !put && bad == as && kept == Vc2ChordsKept());
    }
}
} // namespace

long vc2ChordFileCheck(Vc2ChordCheck& c, const std::vector<uint8_t>& file, int cases, int seed) {
    FileTally t { c.fw, c.first };
    t.againstRom(file, "the image's");
    Vc2ChordsKept kept;
    File back = file;
    t.holds("the image's put back", vc2ChordsRead(file, kept) && vc2ChordsPut(kept, back) && back == file);
    std::mt19937 rng(static_cast<unsigned>(seed));
    for (int k = 0; k < cases; ++k) {
        const Vc2ChordsKept drawn = drawnChords(rng);
        const std::string which = "drawn chords " + std::to_string(k);
        File into = file;
        t.holds(which + " put", vc2ChordsPut(drawn, into) && vc2ChordsRead(into, kept) && kept == drawn);
        t.holds(which + ", the head", std::equal(file.begin(), file.begin() + kRecordFrom, into.begin()));
        t.againstRom(into, which);
        t.holds(which + ", what's before them", std::equal(file.begin(), file.begin() + kGridFrom, into.begin()));
        t.holds(which + ", what's after them", file.back() == into.back());
        t.same(which + ", the rest of the Grid's byte", into[kGridFrom] & ~kGridBits, file[kGridFrom] & ~kGridBits);
    }
    refusals(file, t);
    std::printf("chords' file: the image's and %d drawn, %ld compared, %ld different\n", cases, t.compared,
                t.different);
    return t.different;
}
#endif
