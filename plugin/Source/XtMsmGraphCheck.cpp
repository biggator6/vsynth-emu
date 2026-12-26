// xt_msm's graphs section (XT_MSM_MAIN; v742; HARDWARE_FIRMWARE.md {#msm-graph}): the Multi Step
// Modulator's menu run in the interpreter on part 0's store against XtMsmGraph: its handler's five
// operations, "Preset Graph Pattern"'s sixteen, and Copy Graph from a track of the patch and of a stored
// one.  Every setting drawn at random, the End Points and Directions too, and after each press all 98
// compared, so a press that reached another track or setting is seen.
#ifdef XT_MSM_MAIN
#include "XtFirmware.h"
#include "XtFwPart0.h"
#include "XtMsmCheck.h"
#include "XtMsmGraph.h"
#include "XtSwitches.h"
#include <algorithm>
#include <cstdio>

namespace {
constexpr uint32_t kMenu = 0x893f1480, kItemChosen = 0x80;      // the screen's handler, and its message
constexpr uint32_t kTrackAt = 0x8996cac8;                       // the ID of the shown track's step 1
constexpr uint32_t kPreset = 0x893f7b60, kWindowTrack = 0x20;   // the preset window's choice, and its track
constexpr uint32_t kCopy = 0x8947ed20, kCopyStored = 0x8947fba0, kStoredAt = 0x89478680;
constexpr uint32_t kRedraw = 0x89372480;                        // the preset window's, after its writes
constexpr uint32_t kObject = xtfw::kSamp + 0x8000, kOther = xtfw::kSamp + 0x10000;
constexpr uint32_t kFrom = xtfw::kL, kTo = xtfw::kInfo;         // a copy's source and where it goes
constexpr int kItems[kXtMsmGraphEdits] = { 0, 2, 3, 4, 5 };     // the menu's, less its rules
constexpr int kFirstStep = 8;                                   // of a track's 24 IDs
constexpr int kPressesACase = 40, kSaid = 20;

class Fw : public xtfw::Part0 {
public:
    explicit Fw(const std::string& rom) : Part0(rom) {
        if (!m.ok) return;
        answerNothing(kRedraw);
        m.cpu.hook(kStoredAt, [](Sh4& c) { c.ret(kOther); });
    }
    // The store as it is becomes the stored patch's too
    void keepOther() {
        const std::vector<uint8_t> s = store();
        m.cpu.write(kOther, s.data(), s.size());
    }
    void menu(int track, int item) {
        m.cpu.wr16(kTrackAt, (uint16_t)(kXtMsmFirstId + 2 + kXtMsmTrackIds * track + kFirstStep));
        call(kMenu, { kObject, kItemChosen, (uint32_t)item });
    }
    void preset(int track, int n) {
        m.cpu.wr16(kObject + kWindowTrack, (uint16_t)track);
        call(kPreset, { kObject, (uint32_t)n });
    }
    void copy(int from, int to, bool stored) {
        m.cpu.wr8(kTo, 0);
        m.cpu.wr32(kFrom, 0);
        if (stored) {
            m.cpu.wr16(kFrom + 4, 1);   // a patch of the project's, its number
            m.cpu.wr16(kFrom + 6, 1);
        }
        m.cpu.wr8(kFrom + (stored ? 8 : 1), (uint8_t)from);
        call(stored ? kCopyStored : kCopy, { kTo, kFrom, (uint32_t)to });
    }
};

struct Case {
    Fw& fw;
    std::mt19937& r;
    XtMsmSettings port, other;
    int pick(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(r); }

    // Every setting drawn, by the firmware's setter, which clamps each to its range
    XtMsmSettings drawn(const std::vector<uint8_t>& blank) {
        fw.load(blank);
        for (int id = kXtMsmFirstId; id <= kXtMsmLastId; ++id) {
            const int of = (id - (kXtMsmFirstId + 2) + kXtMsmTrackIds) % kXtMsmTrackIds;
            fw.set(id, -1, of >= kFirstStep ? pick(-63, 63) : pick(0, 15));
        }
        return xtMsmSettingsOf(fw.store());
    }
    // One press on both sides; its name, for what's said
    const char* press() {
        const int track = pick(0, XtMsm::kTracks - 1), from = pick(0, XtMsm::kTracks - 1);
        const int kind = pick(0, kXtMsmGraphEdits + 2);
        int* const steps = port.track[track].steps;
        XtMsmGraph g {};
        std::copy_n(steps, g.size(), g.begin());
        const char* name = "Preset";
        if (kind < kXtMsmGraphEdits) {
            const XtMsmGraphEdit& e = kXtMsmGraphMenu[(size_t)kind];
            fw.menu(track, kItems[kind]);
            e.run(g);
            name = e.name;
        } else if (kind == kXtMsmGraphEdits) {
            const int n = pick(0, kXtMsmPresetGraphs - 1);
            fw.preset(track, n);
            g = xtMsmPresetGraph(n);
        } else {
            const bool stored = kind > kXtMsmGraphEdits + 1;
            fw.copy(from, track, stored);
            std::copy_n((stored ? other : port).track[from].steps, g.size(), g.begin());
            name = stored ? "Copy Graph, stored" : "Copy Graph";
        }
        std::ranges::copy(g, steps);
        return name;
    }
};
} // namespace

long xtMsmGraphCheck(const std::string& rom, long cases, unsigned seed, bool first) {
    Fw fw(rom);
    std::mt19937 r(seed + 742);   // its own draws, so no other section's cases move
    const uint8_t none = 0;
    std::vector<uint8_t> blank;
    if (!fw.ok() || !xtFwPatchStore(&none, 0, blank)) return 1;
    const bool stop = xtSwitchIs("XT_MSM_STOP", "1");
    long presses = 0, values = 0, different = 0, done = 0;
    for (; done < cases && fw.ok() && !(stop && different); ++done) {
        Case c { fw, r, {}, {} };
        c.other = c.drawn(blank);
        fw.keepOther();
        c.port = c.drawn(blank);
        for (int p = 0; p < kPressesACase && fw.ok(); ++p, ++presses) {
            const char* name = c.press();
            const XtMsmSettings got = xtMsmSettingsOf(fw.store());
            for (int id = kXtMsmFirstId; id <= kXtMsmLastId; ++id, ++values) {
                const int a = xtMsmValue(got, id), b = xtMsmValue(c.port, id);
                if (a != b && ++different <= kSaid && first)
                    std::printf("graphs case %ld, %s: ID 0x%x: firmware %d, port %d\n", done, name, id, a, b);
            }
        }
    }
    if (!fw.ok()) std::printf("graphs: a routine failed: %s\n", fw.failed.c_str());
    std::printf("graphs: %ld cases, %ld presses, %ld values: %ld different\n", done, presses, values, different);
    return different + (fw.ok() ? 0 : 1);
}
#endif
