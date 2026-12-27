// xt_files' PATCH Copy and RHYTHM Copy (v736; XtFwPatchCopy.h), XT_FILES_MAIN only.  The two windows' own EXECUTEs
// (0x893c7570, 0x893c7e90) run on image patches, the buttons and the numbers of the window answered by hooks: every part
// from the patch playing and from a stored one, between zones (in a kit, keys) and units drawn afresh each time.  The
// part copied to must be xtFwPatchCopy's byte for byte, the other fifteen as they were, the change asked for that part
// alone and the stored patch asked for by its number.  From the patch playing the effects, the arpeggio and the steps
// move nothing: the windows copy them from a stored patch alone.  Three things of the firmware's own are counted, not
// passed over: the arpeggio's copy runs on past the patch into the next part's; RHYTHM Copy takes a key over all fifteen
// splits for zone 1's, where the key plays zone 16; and from the kit playing it finds the source key's zone in that key's
// patch but reads it from the patch of the key it goes to (0x8947eb90 and its like never read the source's part).
#ifdef XT_FILES_MAIN
#include "XtFwPatchCopy.h"
#include "XtFwPatchFile.h"
#include "XtInitWindow.h"
#include "XtSynthZones.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <random>

namespace {
constexpr uint32_t kOnPatchCopy = 0x893c7570, kOnKitCopy = 0x893c7e90;   // [FW] the windows' EXECUTEs
// [FW] what they ask of the window: a number by its ID, (the values, the ID), and whether a button is lit
constexpr uint32_t kNumberOf = 0x8937ce90, kLit = 0x89376930;
constexpr uint32_t kSourcePatch = 0x13fc, kSourceAt = 0x13fa;   // [FW] and 0x13fb, where it goes
constexpr uint32_t kFirstPartButton = 0xc;
// [FW] the buttons of the first OSC and the first COSM, as the source and where it goes
constexpr uint32_t kFromOsc1 = 0x15, kFromCosm1 = 0x17, kToOsc1 = 0x19, kToCosm1 = 0x1b;
constexpr uint32_t kSaid = 0x8934cd10, kWaits = 0x89310b30, kScreenBack = 0x89372440;   // "Completed!", its wait
constexpr uint32_t kStoredPatch = 0x89478680;     // [FW] the stored patch of a number
constexpr uint32_t kStoredAt = xtfw::kSamp + 0x8000;
constexpr std::array<int, kXtKitSlots> kKitParts { 0, 12, 13, 14, 15 };   // [FW 0x897a0f7a]
constexpr int kKitFirst = 36, kKitKeys = 60, kOctaveKeys = 12, kKitNumber = 493, kKits = 4;
constexpr int kStoredNumbers = 512;
constexpr int kShiftId = 0x112, kShifts = 7, kLowestShift = -3;   // [FW] a patch's Octave Shift
// [FW 0x8947fad0] the arpeggio's copy: 34 lines of 34 bytes from the pattern's first on, of the 16 there are
constexpr int kPattern = 0x128c, kLinesCopied = 34, kLine = 34;
constexpr int kPastPatch = kPattern + kLinesCopied * kLine - kXtPatchBytes;

// One EXECUTE's choices: the part, the stored patch or kit it is from (0 the one playing), and each end's zone or key
struct Choice {
    XtPatchCopy copy;
    int from = 0, fromAt = 0, toAt = 0;
};

void answerNothing(Sh4& s) { s.ret(0); }

struct CopyWindow {
    XtInitWindow w;
    Choice choice;
    std::vector<int> asked;   // the stored patches', by number
    CopyWindow(uint32_t execute, const std::vector<uint8_t>& over) : w(execute, over) {
        Sh4& c = w.m.cpu;
        c.hook(kNumberOf, [this](Sh4& s) {
            s.ret(static_cast<uint32_t>(numberOf(s.r[5])));
        });
        c.hook(kLit, [this](Sh4& s) {
            s.ret(lit(s.r[4]) ? 1 : 0);
        });
        for (const uint32_t silent : { kSaid, kWaits, kScreenBack }) c.hook(silent, answerNothing);
        c.hook(kStoredPatch, [this](Sh4& s) {
            asked.push_back(static_cast<int>(s.r[5]));
            s.ret(kStoredAt);
        });
    }
    int numberOf(uint32_t id) const {
        if (id == kSourcePatch) return choice.from;
        return id == kSourceAt ? choice.fromAt : choice.toAt;
    }
    bool lit(uint32_t button) const {
        const XtPatchCopy& c = choice.copy;
        if (button == kFromOsc1 || button == kFromCosm1) return c.fromUnit == 0;
        if (button == kToOsc1 || button == kToCosm1) return c.toUnit == 0;
        return button == kFirstPartButton + static_cast<uint32_t>(c.part);
    }
    bool copies() const { return choice.from > 0 || xtCopyOfZone(choice.copy.part); }
};

struct Tally {
    long cases = 0, bytes = 0, others = 0, nothing = 0, changes = 0, numbers = 0, past = 0, last = 0, crossed = 0;
    long wrong() const { return bytes + others + changes + numbers; }
};

using Stores = std::vector<std::vector<uint8_t>>;

// The parts' patches put in, EXECUTE pressed, and what it left against `expected`, part `to`'s
void executeAgainst(CopyWindow& window, const Stores& parts, const std::vector<uint8_t>& stored, int to,
                    const std::vector<uint8_t>& expected, Tally& t) {
    XtInitWindow& w = window.w;
    for (int part = 0; part < XtInitWindow::kParts; ++part) w.put(part, parts[static_cast<size_t>(part)]);
    w.m.cpu.write(kStoredAt, stored.data(), stored.size());
    w.asked = {};
    window.asked.clear();
    const bool ran = w.press(XtInitWindow::kExecute);
    ++t.cases;
    if (!ran) std::printf("copy: %s\n", w.m.cpu.error().c_str());
    t.bytes += ran ? xtfile::storeBytesApart(w.store(to), expected) : kXtPatchBytes;
    const bool runsOn = ran && window.copies() && window.choice.copy.part == XtCopyPart::arpeggio;
    if (runsOn) {   // the next part's start, as the copy left it: the bytes after the stored patch, none here
        std::vector<uint8_t> next = parts[static_cast<size_t>(to) + 1];
        std::fill_n(next.begin(), kPastPatch, uint8_t { 0 });
        t.others += xtfile::storeBytesApart(w.store(to + 1), next);
        ++t.past;
    }
    for (int part = 0; ran && part < XtInitWindow::kParts; ++part)
        if (part != to && !(runsOn && part == to + 1))
            t.others += xtfile::storeBytesApart(w.store(part), parts[static_cast<size_t>(part)]);
    const std::vector<int> changed = window.copies() ? std::vector<int> { to } : std::vector<int> {};
    t.nothing += !window.copies();
    t.changes += w.asked.changed != changed;
}

// Whether the stored patch `number` was asked for, each time by it, and none with the patch playing the source
bool askedFor(const CopyWindow& window, int number) {
    if (window.choice.from == 0) return window.asked.empty();
    return !window.asked.empty() && std::ranges::all_of(window.asked, [number](int n) { return n == number; });
}

struct Draw {
    std::mt19937 gen;
    const Stores& image;
    int upTo(int n) { return static_cast<int>(gen() % static_cast<unsigned>(n)); }
    const std::vector<uint8_t>& patch() { return image[static_cast<size_t>(upTo(static_cast<int>(image.size())))]; }
    Stores parts() {
        Stores made;
        for (int part = 0; part < XtInitWindow::kParts; ++part) made.push_back(patch());
        return made;
    }
};

Tally patchCopies(Draw& draw, int cases) {
    CopyWindow window(kOnPatchCopy, draw.patch());
    Tally t;
    for (int i = 0; window.w.ok && i < cases; ++i) {
        Choice& c = window.choice;
        c.copy = { static_cast<XtCopyPart>(i % static_cast<int>(kXtCopyParts)), draw.upTo(kXtZones),
                   draw.upTo(kXtZones), draw.upTo(2), draw.upTo(2) };
        c.from = draw.upTo(2) * (1 + draw.upTo(kStoredNumbers));
        c.fromAt = c.copy.fromZone;
        c.toAt = c.copy.toZone;
        const Stores parts = draw.parts();
        const std::vector<uint8_t>& stored = draw.patch();
        std::vector<uint8_t> expected = parts[0];
        if (window.copies()) xtFwPatchCopy(expected, c.from > 0 ? stored : parts[0], c.copy);
        executeAgainst(window, parts, stored, 0, expected, t);
        t.numbers += !askedFor(window, c.from);
    }
    return t;
}

int octaveSlotOf(int key) { return (key - kKitFirst) / kOctaveKeys; }
int kitPartOf(int key) { return kKitParts[static_cast<size_t>(octaveSlotOf(key))]; }

// The zone RHYTHM Copy takes for `key` of a patch: the one it plays, but zone 1 for one over all fifteen splits
// [FW 0x89461250, 0x894611f0]
int windowZoneOf(const std::vector<uint8_t>& store, int key, Tally& t) {
    const int zone = xtStoreZoneOf(store, key);
    t.last += zone == kXtZones - 1;
    return zone == kXtZones - 1 ? 0 : zone;
}

Tally kitCopies(Draw& draw, int cases) {
    CopyWindow window(kOnKitCopy, draw.patch());
    Tally t;
    for (int i = 0; window.w.ok && i < cases; ++i) {
        Choice& c = window.choice;
        c.fromAt = kKitFirst + draw.upTo(kKitKeys);
        c.toAt = kKitFirst + draw.upTo(kKitKeys);
        c.from = draw.upTo(2) * (1 + draw.upTo(kKits));
        const Stores parts = draw.parts();
        const std::vector<uint8_t>& stored = draw.patch();
        const auto part = static_cast<XtCopyPart>(i % static_cast<int>(kXtCopyParts));
        const bool zones = xtCopyOfZone(part);
        const std::vector<uint8_t>& source = c.from > 0 ? stored : parts[static_cast<size_t>(kitPartOf(c.fromAt))];
        const std::vector<uint8_t>& there = parts[static_cast<size_t>(kitPartOf(c.toAt))];
        const int fromZone = windowZoneOf(source, c.fromAt, t), toZone = windowZoneOf(there, c.toAt, t);
        c.copy = { part, fromZone, toZone, draw.upTo(2), draw.upTo(2) };
        const int to = zones ? kitPartOf(c.toAt) : 0;   // the effects, the arpeggio and the steps: the first patch's
        std::vector<uint8_t> expected = parts[static_cast<size_t>(to)];
        const bool crosses = c.from == 0 && window.copies() && &source != &there;
        t.crossed += crosses;
        if (window.copies()) xtFwPatchCopy(expected, crosses ? there : source, c.copy);
        executeAgainst(window, parts, stored, to, expected, t);
        const int first = kKitNumber + (c.from - 1) * kXtKitSlots;
        const bool ofFirst = c.from > 0 && !zones;   // the key's zone looked up in its own patch, the part in the first
        const bool right = ofFirst ? !window.asked.empty() && window.asked.back() == first
                                   : askedFor(window, first + octaveSlotOf(c.fromAt));
        t.numbers += !right;
    }
    return t;
}

long sayCopies(const char* what, const Tally& t) {
    std::printf("%s: %ld copies, %ld bytes different from xtFwPatchCopy's, the other parts' %ld moved, %ld changes and "
                "%ld stored patches asked for wrongly; %ld copy nothing, %ld run on into the "
                "next part, %ld keys over every split, %ld read from the wrong octave\n",
                what, t.cases, t.bytes, t.others, t.changes, t.numbers, t.nothing, t.past, t.last,
                t.crossed);
    return t.wrong() + (t.cases == 0);
}
} // namespace

int xtPatchCopyCheck(const XtDiskImage& disk) {
    constexpr int kCases = 360;
    constexpr size_t kImagePatches = 64;
    constexpr unsigned kSeed = 2025;
    Stores image;
    for (const XtDiskImage::Entry& e : disk.list("Internal.prj/Patch")) {
        const std::vector<uint8_t> bytes = disk.read(e);
        XtPatchFile p;
        if (image.size() < kImagePatches && xtPatchRead(bytes.data(), bytes.size(), p)) image.push_back(p.store);
    }
    if (image.empty()) return 1;
    Draw draw { std::mt19937(kSeed), image };
    const Tally patch = patchCopies(draw, kCases);
    int next = 0;   // the image's have no shift, so a key's zone is looked up with one of each, -3 to +3
    for (std::vector<uint8_t>& store : image)
        if (!xtFwPatchSet(store, { { kShiftId, kLowestShift + next++ % kShifts } })) return 1;
    const Tally kit = kitCopies(draw, kCases);
    const long wrong = sayCopies("patch copy: EXECUTE (0x893c7570)", patch)
                       + sayCopies("kit copy: EXECUTE (0x893c7e90)", kit);
    return wrong != 0;
}
#endif
