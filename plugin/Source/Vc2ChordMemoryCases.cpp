// xt_vc2chord <rom.4> [cases] [seed] (v808): the VC-2's Multi Chord Memory against rom.4's own (Vc2ChordMemoryCheck.h).
// Each case a patch and a system both sides read, the patch's by rom.4's loaders: first the disk image's own patches,
// then stores whose arpeggio, pattern and category are drawn; Hold, the Grid and the chords drawn, a note OFF now and
// then.  Then keys played, a key at a time and over one another, the same key again while it's down, the pedal, and the
// patch or the system moved while they sound, on the ticks of a drawn tempo or at no steady rate.  Every message, its
// source and the tick it comes at, and after each hand on it and each step the object's fields and lists.
// XT_VC2CHORD_FIRST=1 says what differs, XT_VC2CHORD_STOP=1 stops at the first case that does.  XT_VC2CHORD_MAIN only.
#ifdef XT_VC2CHORD_MAIN
#include "Vc2ChordMemoryCheck.h"
#include "Vc2ChordStore.h"
#include "Vc2Params.h"
#include "Vc2PatchFile.h"
#include "Vc2PatchStore.h"
#include "XtFiles.h"
#include <algorithm>
#include <cstdio>
#include <random>

namespace {
constexpr int kMs = 1600, kTailMs = 400, kTicksPerQuarter = 480;
constexpr int kArpFirst = 0x4ab, kArpLast = 0x4b2, kCategory = 0x12c, kStep1 = 0x4b7, kSteps = 32;
constexpr int kTie = 1;

struct Hands {
    Vc2ChordCheck& c;
    std::mt19937 rng;
    std::vector<int> down;
    int pick(int lo, int hi) { return lo + static_cast<int>(rng() % static_cast<unsigned>(hi - lo + 1)); }
    bool oneIn(int n) { return rng() % static_cast<unsigned>(n) == 0; }

    void put(int id) {
        const XtParamDesc* d = vc2ParamDesc(id);
        if (d != nullptr) vc2StorePut(c.store, id, pick(d->min, d->max) - d->centre);
    }
    void put(Vc2SystemArea area, int id, int v) { vc2SystemPut(c.system, area, id, v); }
    // A cell of the pattern's first line: empty, a velocity, or in its first half often a tie, so never all ties
    int cell(int step) {
        if (step > 0 && step < kSteps / 2 && oneIn(2)) return kTie;
        return oneIn(4) ? 0 : pick(2, 128);
    }
    void drawPatch(bool whole) {
        for (int id = kArpFirst; id <= kArpLast; ++id)
            if (whole || oneIn(3)) put(id);
        if (whole || oneIn(3)) vc2StorePut(c.store, kCategory, oneIn(6) ? pick(10, 11) : pick(0, 9));
        for (int s = 0; s < kSteps; ++s) vc2StorePut(c.store, kStep1 + 2 * s, cell(s));
    }
    void drawSystem(bool whole) {
        if (whole || oneIn(3)) put(Vc2SystemArea::kD, kVc2ChordHold, oneIn(3) ? 1 : 0);
        if (whole || oneIn(3)) put(Vc2SystemArea::kSystem, kVc2ChordGrid, pick(0, 5));
        put(Vc2SystemArea::kD, kVc2ChordSwitch, whole || !oneIn(3) ? 1 : 0);
        for (size_t name = 0; name < Vc2Chords::kNames; ++name)
            for (size_t n = 0; n < Vc2Chords::kNotes; ++n) {
                const int v = oneIn(8) ? Vc2Chords::kOff : pick(0, 127);
                if (whole || oneIn(8)) put(Vc2SystemArea::kSystem, vc2ChordId(name, n), v);
            }
    }
    void press(int key) {
        c.press(key, oneIn(20) ? 0 : pick(1, 127));
        if (std::ranges::find(down, key) == down.end()) down.push_back(key);
    }
    void release() {
        const auto at = down.begin() + pick(0, static_cast<int>(down.size()) - 1);
        c.release(*at);
        down.erase(at);
    }
    // Mostly the middle of the keyboard, sometimes its ends, where a chord's notes fold back into 0…127
    void keys(bool playing) {
        if (playing && down.size() < 4 && oneIn(120)) press(oneIn(5) ? pick(0, 127) : pick(36, 84));
        if (playing && !down.empty() && oneIn(400)) press(down.front());
        if (!down.empty() && oneIn(200)) release();
        if (oneIn(400)) c.pedal(oneIn(3) ? 64 : oneIn(2) ? 63 : pick(0, 127));
    }
    void moves() {
        if (oneIn(1500)) {
            drawPatch(false);
            c.patchGiven();
        }
        if (oneIn(700)) {
            drawSystem(false);
            c.systemGiven();
        }
    }
    void play() {
        const int quarterMs = pick(240, 1500);   // 250 to 40 BPM
        const bool steady = !oneIn(6);
        int part = 0;
        for (int t = 0; t < kMs + kTailMs; ++t) {
            part += kTicksPerQuarter;
            const int ticks = part / quarterMs;
            part %= quarterMs;
            keys(t < kMs);
            if (t < kMs) moves();
            c.tick(steady ? ticks : oneIn(200) ? pick(50, 2000) : pick(0, 4));
        }
        while (!down.empty()) release();
    }
};

std::string imageBeside(const std::string& rom) {
    return rom.substr(0, rom.find_last_of('/') + 1) + "V-SynthXTDiskImage.bin.0.bin";
}

// The disk image's patches beside the ROM, each a store
std::vector<std::vector<uint8_t>> presets(const std::string& rom) {
    std::vector<std::vector<uint8_t>> out;
    XtDiskImage disk;
    if (!disk.open(imageBeside(rom))) return out;
    for (const auto& entry : disk.list("Internal.vc2/Patch")) {
        const std::vector<uint8_t> file = disk.read(entry);
        Vc2PatchFile p;
        if (vc2PatchRead(file.data(), file.size(), p)) out.push_back(p.store);
    }
    return out;
}

// The image's own "VC-2 System.s00" (v809), empty with none
std::vector<uint8_t> systemFile(const std::string& rom) {
    XtDiskImage disk;
    if (!disk.open(imageBeside(rom))) return {};
    const auto files = disk.list("Internal.vc2");
    const auto mine = std::ranges::find(files, std::string(kVc2SystemFile), &XtDiskImage::Entry::name);
    return mine != files.end() ? disk.read(*mine) : std::vector<uint8_t>();
}

bool loud(const std::vector<uint8_t>& store) { return xtStoreValue(vc2Store(), store, kStep1) == 0; }
} // namespace

int main(int argc, char** argv) {
    Vc2ChordCheck c;
    const auto run =
        vc2Start(argc, argv, c.fw, "xt_vc2chord", vc2LoadAll<vc2LoadParams, vc2LoadSystem, vc2LoadPatchFiles>);
    if (!run) return 2;
    c.first = xtSwitchIs("XT_VC2CHORD_FIRST", "1");
    const bool stop = xtSwitchIs("XT_VC2CHORD_STOP", "1");
    c.hooks();
    const auto stores = presets(argv[1]);
    if (stores.empty()) {
        std::fprintf(stderr, "xt_vc2chord: no VC-2 patches in the disk image beside %s\n", argv[1]);
        return 2;
    }
    int done = 0;
    for (; done < run->cases && !(stop && c.different != 0); ++done) {
        Hands h { c, std::mt19937(static_cast<unsigned>(run->seed + done)), {} };
        c.where = "case " + std::to_string(done);
        c.store = stores[static_cast<size_t>(done) % stores.size()];
        c.system = *vc2SystemDefaults();
        if (done % 2 != 0) h.drawPatch(true);
        h.drawSystem(true);
        c.begin(h.pick(0, 15));
        h.play();
    }
    std::printf("presets: %zu patches, %ld with their pattern's first cell empty\n", stores.size(),
                static_cast<long>(std::ranges::count_if(stores, loud)));
    std::printf("chords: %d cases, %ld operations, %ld messages, %ld values, %ld different\n", done, c.ops, c.messages,
                c.values, c.different);
    if (!(stop && c.different != 0)) c.different += vc2ChordFileCheck(c, systemFile(argv[1]), run->cases, run->seed);
    std::printf("xt_vc2chord: %ld different\n", c.different);
    return c.different == 0 ? 0 : 1;
}
#endif
