// xt_files' blend of two patches (v740; XtPatchBlend.h), XT_FILES_MAIN only, on the disk image's patches, their zones
// and the amounts drawn afresh each time.  What the XT itself says of it:
// - a unit whole is what rom.2's own PATCH Copy brings of it (XtFwPatchCopy.h), but for what a blend leaves alone, each
//   ID of that named here;
// - a blend's store is the patch before with rom.2's setter given each value it reads (xtFwPatchSet), byte for byte: so
//   every value is one rom.2 takes, and nothing but the unit moved;
// - what is a list and what a number is told by the text rom.2 shows of each value: a word is no number, and a note
//   length no time.
// And of the blend's own: a number lies between the two patches', at the amount's share of the way to the nearest step;
// a list is the one's or the other's as Change types says; at 0 the patch, at 100 the other's part.
#ifdef XT_FILES_MAIN
#include "XtFiles.h"
#include "XtFirmware.h"
#include "XtFwPatchCopy.h"
#include "XtFwPatchFile.h"
#include "XtFxValueText.h"
#include "XtPatchBlend.h"
#include "XtSynthControls.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <random>
#include <set>

namespace {
using Store = std::vector<uint8_t>;
constexpr int kWholeAmount = 100;

struct BlendTally {
    long cases = 0, moved = 0, whole = 0, setter = 0, numbers = 0, lists = 0, ends = 0, kept = 0, texts = 0, typed = 0;
    long wrong() const { return whole + setter + numbers + lists + ends + kept + texts; }
};

// [FW] an OSC's IDs a blend leaves alone, from its first: Wave Gain, OSC Pitch and its Keyfollow, Coarse; the wave's
// number and those round it to Start Offset; Tempo Sync, Loop
constexpr std::array<std::pair<int, int>, 5> kOscKept { { { 0x02, 0x04 }, { 0x07, 0x07 }, { 0x17, 0x22 },
                                                          { 0x2c, 0x2c }, { 0x2f, 0x2f } } };
constexpr int kOutputAssign = 0x2a3, kCommonFirst = 0x103, kCommonLast = 0x175, kArpHold = 0x42f, kMsmFirst = 0x48d;
constexpr int kFxFirst = 0x120, kFxLast = 0x122;   // the effects' three switches

// Every ID no part may move, of the zone's or the whole patch's: the common but the effects' switches, each OSC's
// above, Output Assign, the Arpeggio's Hold, and the Step Modulator's
std::vector<int> neverBlended() {
    constexpr int kMsmLast = 0x4ef;
    std::vector<int> ids { kOutputAssign, kArpHold };
    for (int id = kCommonFirst; id <= kCommonLast; ++id)
        if (id < kFxFirst || id > kFxLast) ids.push_back(id);
    for (int id = kMsmFirst; id <= kMsmLast; ++id) ids.push_back(id);
    for (int osc = 0; osc < kXtOscs; ++osc)
        for (const auto& [first, last] : kOscKept)
            for (int at = first; at <= last; ++at) ids.push_back(xtOscId(osc, at));
    return ids;
}

struct BlendDraw {
    std::mt19937 gen;
    const std::vector<Store>& image;
    int below(int n) { return static_cast<int>(gen() % static_cast<unsigned>(n)); }
    const Store& any() { return image[static_cast<size_t>(below(static_cast<int>(image.size())))]; }
};

// A unit whole against rom.2's copy of that part: the copy, with what the blend leaves alone put back
struct CopiedPart {
    XtBlendPart part;
    size_t unit;
    XtCopyPart copy;
    int which;
};
constexpr std::array<CopiedPart, 8> kCopied { { { XtBlendPart::osc1, 0, XtCopyPart::osc, 0 },
                                                { XtBlendPart::osc2, 0, XtCopyPart::osc, 1 },
                                                { XtBlendPart::cosm1, 0, XtCopyPart::cosm, 0 },
                                                { XtBlendPart::cosm2, 0, XtCopyPart::cosm, 1 },
                                                { XtBlendPart::tva, 0, XtCopyPart::tva, 0 },
                                                { XtBlendPart::effects, 0, XtCopyPart::mfx, 0 },
                                                { XtBlendPart::effects, 1, XtCopyPart::chorus, 0 },
                                                { XtBlendPart::effects, 2, XtCopyPart::reverb, 0 } } };

void sayIdsApart(const std::string& what, const Store& a, const Store& b, int zone) {
    std::printf("blend: %s:", what.c_str());
    for (const XtPatchSectionDef& s : xtPatchSections())
        for (int id = s.first; id <= s.last; ++id)
            for (int cosm = 0; cosm < (xtPatchIsCosm(id) ? 2 : 1); ++cosm)
                if (xtPatchRaw(a, id, zone, cosm) != xtPatchRaw(b, id, zone, cosm)) std::printf(" %x/%d", id, cosm);
    std::printf("\n");
}

void wholeUnits(BlendDraw& draw, BlendTally& t, bool first) {
    constexpr int kTurns = 12, kLfoFirst = 0x3be, kLfoIds = 8, kFirstCosmLfo = 2, kTvaLfo = 4;
    for (int i = 0; i < kTurns * static_cast<int>(kCopied.size()); ++i) {
        const CopiedPart& c = kCopied[static_cast<size_t>(i) % kCopied.size()];
        const Store was = draw.any(), other = draw.any();
        const int zone = draw.below(kXtZones), from = draw.below(kXtZones);
        Store mine = was, its = was;
        xtBlendCopy(mine, zone, { other, from }, xtBlendUnits(c.part)[c.unit]);
        t.whole += !xtFwPatchCopy(its, other, { c.copy, from, zone, c.which, c.which });
        std::vector<int> back = neverBlended();   // and the part's LFO, which is the LFOs' here
        const bool cosm = c.copy == XtCopyPart::cosm, tva = c.copy == XtCopyPart::tva;
        const int lfo = tva ? kTvaLfo : (cosm ? kFirstCosmLfo : 0) + c.which;
        for (int id = 0; id < kLfoIds; ++id) back.push_back(kLfoFirst + kLfoIds * lfo + id);
        for (int id = kFxFirst; id <= kFxLast; ++id)   // rom.2 copies an effect without its switch
            xtStoreRawPut(xtVSynthStore(), its, id, 0, 0, static_cast<uint32_t>(xtPatchRaw(mine, id, 0)));
        for (const int id : back)
            xtStoreRawPut(xtVSynthStore(), its, id, zone, 0, static_cast<uint32_t>(xtPatchRaw(was, id, zone)));
        t.whole += mine != its;
        if (first && mine != its) sayIdsApart("unit " + std::to_string(i % 8), mine, its, zone);
    }
}

// The place `at` with the value `store` has there
XtPatchSet readFrom(const Store& store, const XtPatchSet& at) {
    XtPatchSet s = at;
    s.value = s.base != 0 ? xtPatchTyped(store, s.base, s.id, s.zone, s.cosm)
                          : xtPatchValue(store, s.id, s.zone, s.cosm);
    return s;
}

// Every value the unit has in `store`, by where rom.2's setter puts it: the first bank's, then its Type's
std::vector<XtPatchSet> unitValues(const Store& store, int zone, XtBlendUnit unit, XtBlendPart part) {
    constexpr std::array<int, 4> kSlots { kXtMfxSlots, kXtChorusSlots, kXtReverbSlots, kXtCosmSlots };
    const int cosm = part == XtBlendPart::cosm2 ? 1 : 0, own = xtBlendOfZone(part) ? zone : 0;
    std::vector<XtPatchSet> values;
    for (const XtBlendId& i : xtBlendIds(unit)) {
        const int line = part == XtBlendPart::arpeggio ? i.line : own;
        const XtPatchSet at { i.id, 0, line, xtPatchIsCosm(i.id) ? cosm : 0 };
        if (xtParamDesc(i.id) != nullptr) values.push_back(readFrom(store, at));
    }
    const auto effects = xtBlendUnits(XtBlendPart::effects);
    const auto effect = std::ranges::find(effects, unit);
    const bool ofCosm = part == XtBlendPart::cosm1 || part == XtBlendPart::cosm2;
    if (!ofCosm && effect == effects.end()) return values;
    const int block = ofCosm ? 3 : static_cast<int>(effect - effects.begin());
    int low = 0, high = -1;
    if (!xtEffectTypeIds(block, xtBlendType({ store, zone }, unit), low, high)) return values;
    const int base = kSlots[static_cast<size_t>(block)];
    for (int id = low; id <= high; ++id) values.push_back(readFrom(store, { id, 0, own, cosm, base }));
    return values;
}

// Whether there is a number in the image's text for a value
bool saysNumber(const std::string& text) {
    return std::ranges::any_of(text, [](unsigned char c) { return std::isdigit(c) != 0; });
}

struct OneBlend {
    const Store &was, &to, &made;
    int zone, from;
    const XtBlendBy& by;
};

// Each value of a blend between two units of one Type: a number on its way, a list or a note one's or the other's
void eachBlended(const OneBlend& b, XtBlendUnit unit, XtBlendPart part, BlendTally& t, bool first) {
    constexpr int kFirstNoteValue = 128, kTimesFirst = 0x315, kTimesLast = 0x3e5;
    constexpr double kHalfStep = 0.5;
    for (const XtPatchSet& s : unitValues(b.made, b.zone, unit, part)) {
        XtPatchSet from = s;
        if (xtBlendOfZone(part)) from.zone = b.from;
        const int was = readFrom(b.was, s).value, its = readFrom(b.to, from).value;
        const bool timed = s.base == 0 && s.id >= kTimesFirst && s.id <= kTimesLast;
        const bool note = s.base != 0 ? b.by.isNote(s.id, was) || b.by.isNote(s.id, its)
                                      : timed && std::max(was, its) >= kFirstNoteValue;
        const bool whole = xtBlendIsList(s.id) || note;
        const double exact = was + (its - was) * static_cast<double>(b.by.amount) / kWholeAmount;
        const bool right = whole ? s.value == (b.by.types && b.by.amount > 0 ? its : was)
                                 : std::abs(s.value - exact) <= kHalfStep;
        (whole ? t.lists : t.numbers) += !right;
        if (first && !right)
            std::printf("blend: %s %x is %d of %d to %d at %d\n", whole ? "list" : "ID", s.id, s.value, was, its,
                        b.by.amount);
    }
}

void blendsDrawn(BlendDraw& draw, const std::function<bool(int, int)>& isNote, BlendTally& t, bool first) {
    constexpr int kTurns = 90, kTries = 200, kUnlikeEach = 4;
    const std::vector<int> kept = neverBlended();
    for (int i = 0; i < kTurns * static_cast<int>(kXtBlendParts); ++i) {
        const auto part = static_cast<XtBlendPart>(i % static_cast<int>(kXtBlendParts));
        const auto units = xtBlendUnits(part);
        const XtBlendUnit unit = units[static_cast<size_t>(draw.below(static_cast<int>(units.size())))];
        const Store was = draw.any();
        const int zone = draw.below(kXtZones), from = draw.below(kXtZones);
        const XtBlendBy by { draw.below(kWholeAmount), draw.below(2) != 0, isNote };
        const auto alikeIn = [&](const Store& s) {
            return xtBlendType({ s, from }, unit) == xtBlendType({ was, zone }, unit)
                   && xtBlendOn({ s, from }, unit) == xtBlendOn({ was, zone }, unit);
        };
        // Sought among those of its Type and switch, so that most blend, and one turn in four with either other
        const bool alike = draw.below(kUnlikeEach) != 0;
        const bool switched = draw.below(2) != 0;
        const auto fits = [&](const Store& s) {
            if (alike) return alikeIn(s);
            return !alikeIn(s) && (!switched || xtBlendType({ s, from }, unit) == xtBlendType({ was, zone }, unit));
        };
        Store to = draw.any();
        for (int tries = 0; tries < kTries && !fits(to); ++tries) to = draw.any();
        Store made = was, set = was;
        xtPatchBlend(made, zone, { to, from }, unit, by);
        ++t.cases;
        t.moved += made != was;
        for (const int id : kept) t.kept += xtPatchRaw(made, id, zone) != xtPatchRaw(was, id, zone);
        if (alikeIn(to)) {
            const bool same = xtFwPatchSet(set, unitValues(made, zone, unit, part)) && set == made;
            t.setter += !same;
            if (first && !same) sayIdsApart("rom.2's setter", made, set, zone);
            eachBlended({ was, to, made, zone, from, by }, unit, part, t, first);
        } else {
            const bool copies = by.types && by.amount > 0;
            t.lists += copies ? !xtBlendSame({ made, zone }, { to, from }, unit) : made != was;
        }
        Store none = was, all = was, copied = was;
        xtPatchBlend(none, zone, { to, from }, unit, { 0, true, isNote });
        xtPatchBlend(all, zone, { to, from }, unit, { kWholeAmount, true, isNote });
        xtBlendCopy(copied, zone, { to, from }, unit);
        t.ends += none != was || all != copied;
    }
}

// An ID's values as rom.2 words them: one with words among them is no number, but for a lone word on a scale of numbers
// ("THRU", "OFF", a pan's middle)
void worded(XtFxValueText& texts, int id, int low, int high, BlendTally& t, bool first) {
    int words = 0;
    for (int v = low; v <= high; ++v) words += !saysNumber(texts.text(id, v));
    ++t.typed;
    const bool bad = words > 1 && !xtBlendIsList(id);
    t.texts += bad;
    if (first && bad)
        std::printf("blend: ID %x has %d words of %d: %s, %s\n", id, words, high - low + 1,
                    texts.text(id, low).c_str(), texts.text(id, high).c_str());
}

// Every value of the units' own, and every Type's
void wordedLists(XtFxValueText& texts, BlendTally& t, bool first) {
    constexpr int kBlocks = 4;
    std::set<int> seen;
    for (size_t part = 0; part < kXtBlendParts; ++part)
        for (const XtBlendUnit u : xtBlendUnits(static_cast<XtBlendPart>(part)))
            for (const XtBlendId& i : xtBlendIds(u)) {
                const XtParamDesc* d = xtParamDesc(i.id);
                if (d == nullptr || d->min == d->max || !seen.insert(i.id).second) continue;
                worded(texts, i.id, d->min - d->centre, d->max - d->centre, t, first);
            }
    for (int block = 0; block < kBlocks; ++block)
        for (int type = 0, low = 0, high = 0; xtEffectTypeIds(block, type, low, high); ++type)
            for (int id = low; id <= high; ++id) {
                const XtTypedDesc* d = xtTypedDesc(id);
                if (d == nullptr || d->min == d->max || !seen.insert(id).second) continue;
                worded(texts, id, d->min, d->max, t, first);
            }
}
} // namespace

int xtPatchBlendCheck(const XtDiskImage& disk, bool first) {
    constexpr unsigned kSeed = 740;
    std::vector<Store> image;
    for (const XtDiskImage::Entry& e : disk.list("Internal.prj/Patch")) image.push_back(xtPatchStoreOf(disk.read(e)));
    if (image.empty()) return 1;
    BlendDraw draw { std::mt19937(kSeed), image };
    XtFxValueText texts(xtFwRomPath().c_str());
    BlendTally t;
    wholeUnits(draw, t, first);
    blendsDrawn(draw, [&texts](int id, int value) { return xtBlendNoteText(texts.text(id, value)); }, t, first);
    wordedLists(texts, t, first);
    std::printf("patch blend: %ld units whole other than rom.2's copy; %ld blends, %ld of which moved a patch: "
                "%ld other than rom.2's setter makes, %ld numbers and %ld lists wrong, %ld wrong at 0 or 100, "
                "%ld moved that never should; %ld kinds of value, %ld worded that count as numbers\n",
                t.whole, t.cases, t.moved, t.setter, t.numbers, t.lists, t.ends, t.kept, t.typed, t.texts);
    return t.wrong() != 0;
}
#endif
