// A part of a patch's sound moved towards another patch's: see XtPatchBlend.h (v740).
#include "XtPatchBlend.h"
#include "XtFiles.h"
#include <algorithm>
#include <array>
#include <cctype>

namespace {
// Consecutive IDs of the first bank
struct BlendRun {
    int first = 0, last = -1;
};
constexpr size_t kMostRuns = 8;

// [FW] the IDs, by their names (0x89790338): an envelope's 13 from here, an LFO's 8, the arpeggio pattern's of a line
constexpr int kEnvelopes = 0x315, kEnvelopeIds = 13, kEnvelopeCurve = 6;
constexpr int kLfos = 0x3be, kLfoIds = 8, kLfoCount = 5, kLfosEnd = kLfos + kLfoCount * kLfoIds;
constexpr int kPatternFirst = 0x44a, kPatternLast = 0x48c, kPatternLines = 16;
constexpr int kFirstNote = 128;   // [FW 0x89542134] an envelope's time or an LFO's rate from here is a note length
constexpr int kOscEnvelopes = 4, kCosmEnvelopes = 2, kTvaEnvelope = 12;
constexpr int kNone = 0;   // no switch, no Type: no ID is 0 here

struct BlendUnitOf {
    XtBlendPart part;
    int on, type;
    int slots;   // a typed block's first slot (kXtMfxSlots and its like), 0 for none
    int block;   // and its place in xtEffectTypeIds
    int cosm;
    std::array<BlendRun, kMostRuns> runs;
};

constexpr BlendRun blendEnvelopes(int first, int count) {
    return { kEnvelopes + kEnvelopeIds * first, kEnvelopes + kEnvelopeIds * (first + count) - 1 };
}

// An OSC's own: Switch and Type; the LFO's and the Envelope's depth of its pitch; Fine to its analog values; Time to
// Formant; Robot and Playback Mode; Vari to Beat Keep; the analog extras
constexpr BlendUnitOf blendOsc(XtBlendPart part, int osc) {
    const auto run = [osc](int first, int last) { return BlendRun { xtOscId(osc, first), xtOscId(osc, last) }; };
    constexpr int kExtras = 0x30d, kExtraIds = 3;
    const int extras = kExtras + kExtraIds * osc;
    return { part, xtOscId(osc, 0), xtOscId(osc, kXtOscTypeAt), 0, 0, 0,
             { run(0x00, 0x01), run(0x05, 0x06), run(0x08, 0x16), run(0x23, 0x2b), run(0x2d, 0x2e), run(0x30, 0x33),
               BlendRun { extras, extras + kExtraIds - 1 }, blendEnvelopes(kOscEnvelopes * osc, kOscEnvelopes) } };
}
constexpr BlendUnitOf blendCosm(XtBlendPart part, int cosm) {
    constexpr int kFirstEnvelope = 2 * kOscEnvelopes, kBlock = 3;
    return { part, 0x3e7, 0x3e8, kXtCosmSlots, kBlock, cosm,
             { BlendRun { 0x3e7, 0x3e8 }, blendEnvelopes(kFirstEnvelope + kCosmEnvelopes * cosm, kCosmEnvelopes) } };
}
// An effect's block: its Switch, its Type and the levels after it
constexpr BlendUnitOf blendEffect(int block, int on, const BlendRun& levels, int slots) {
    return { XtBlendPart::effects, on, levels.first, slots, block, 0, { BlendRun { on, on }, levels } };
}

constexpr std::array kUnits {
    blendOsc(XtBlendPart::osc1, 0),
    blendOsc(XtBlendPart::osc2, 1),
    BlendUnitOf { XtBlendPart::mod, 0x294, 0x295, 0, 0, 0, { BlendRun { 0x293, 0x298 } } },   // and the Structure
    blendCosm(XtBlendPart::cosm1, 0),
    blendCosm(XtBlendPart::cosm2, 1),
    BlendUnitOf { XtBlendPart::tva, 0x299, kNone, 0, 0, 0,
                  { BlendRun { 0x299, 0x2a2 }, blendEnvelopes(kTvaEnvelope, 1) } },
    BlendUnitOf { XtBlendPart::lfos, kNone, kNone, 0, 0, 0, { BlendRun { kLfos, kLfosEnd - 1 } } },
    blendEffect(0, 0x120, { 0x177, 0x17a }, kXtMfxSlots),
    blendEffect(1, 0x121, { 0x1fc, 0x1fe }, kXtChorusSlots),
    blendEffect(2, 0x122, { 0x230, 0x231 }, kXtReverbSlots),
    BlendUnitOf { XtBlendPart::arpeggio, 0x42e, kNone, 0, 0, 0,
                  { BlendRun { 0x42e, 0x42e }, BlendRun { 0x430, 0x437 }, BlendRun { kPatternFirst, kPatternLast } } },
};

const BlendUnitOf& blendUnitAt(XtBlendUnit unit) { return kUnits[static_cast<size_t>(unit)]; }
// [FW] a time's or a rate's high half, an ID of its own before it: the value's own ID reads and writes both
bool blendHighHalf(int id) {
    constexpr std::array kOfEnvelope { 1, 4, kEnvelopeIds - 1 };
    const int envelope = id - kEnvelopes, lfo = id - kLfos;
    if (lfo >= 0) return id < kLfosEnd && lfo % kLfoIds == 1;
    return envelope >= 0 && std::ranges::find(kOfEnvelope, envelope % kEnvelopeIds) != kOfEnvelope.end();
}
bool ofPattern(int id) { return id >= kPatternFirst && id <= kPatternLast; }

int blendValue(const XtBlendPlace& at, const BlendUnitOf& u, int id) {
    return xtPatchValue(at.store, id, at.zone, u.cosm);
}

XtBlendPlace blendPlaced(const BlendUnitOf& u, const XtBlendPlace& at) {
    return { at.store, xtBlendOfZone(u.part) ? at.zone : 0 };
}

// Each slot of a typed block, by its ID of the first bank: to the last its section has
std::vector<int> blendSlots(const BlendUnitOf& u) {
    std::vector<int> ids;
    if (u.slots == 0) return ids;
    const auto section = std::ranges::find_if(xtPatchSections(), [&u](const XtPatchSectionDef& s) {
        return u.slots >= s.first && u.slots <= s.last;
    });
    for (int id = u.slots; id <= section->last; ++id) ids.push_back(id);
    return ids;
}

// A list longer than the switches and short lists the ranges tell: the waveforms, the velocity curves, the Arpeggio's
// Motif, its Keyboard Velocity (0 is the key's own) and its End Point with the pattern it ends; of the typed, the
// effects' amplifier, speaker and microphone, the two Modes of seven, the Delay's Pan Type, and the COSM's filters and
// speaker
bool blendLongList(int id) {
    constexpr int kOscWave = 0x0d;
    constexpr std::array kLong { xtOscId(0, kOscWave), xtOscId(1, kOscWave), 0x430, 0x434, 0x437,
                                 0x597, 0x5a1, 0x5a2, 0x5d1, 0x64c, 0x626, 0x8ea, 0x920, 0x928 };
    const int envelope = id - kEnvelopes, lfo = id - kLfos;
    const bool curve = envelope >= 0 && envelope < (kTvaEnvelope + 1) * kEnvelopeIds
                       && envelope % kEnvelopeIds == kEnvelopeCurve;
    const bool wave = lfo >= 0 && id < kLfosEnd && lfo % kLfoIds == 0;
    return curve || wave || ofPattern(id) || std::ranges::find(kLong, id) != kLong.end();
}

// `to`'s where the amount reaches it, on the way from `was`; whole steps, a half away from where it starts
int blendToward(int was, int to, int amount) {
    constexpr int kWhole = 100;
    const int gone = (to - was) * amount, half = gone < 0 ? -kWhole / 2 : kWhole / 2;
    return was + (gone + half) / kWhole;
}

void blendPut(std::vector<uint8_t>& store, const BlendUnitOf& u, const XtBlendId& at, int zone, int raw) {
    const int line = ofPattern(at.id) ? at.line : zone;
    xtStoreRawPut(xtVSynthStore(), store, at.id, line, u.cosm, static_cast<uint32_t>(raw));
}
int blendRaw(const XtBlendPlace& from, const BlendUnitOf& u, const XtBlendId& at) {
    return xtPatchRaw(from.store, at.id, ofPattern(at.id) ? at.line : from.zone, u.cosm);
}
void blendPutValue(std::vector<uint8_t>& store, const BlendUnitOf& u, int id, int zone, int value) {
    blendPut(store, u, { id }, zone, value + xtParamDesc(id)->centre);
}

void blendFirst(std::vector<uint8_t>& store, const XtBlendPlace& at, const XtBlendPlace& to, XtBlendUnit unit,
                const XtBlendBy& by) {
    const BlendUnitOf& u = blendUnitAt(unit);
    for (const XtBlendId& i : xtBlendIds(unit)) {
        if (xtBlendIsList(i.id)) {
            if (by.types) blendPut(store, u, i, at.zone, blendRaw(to, u, i));
            continue;
        }
        const int was = blendValue(at, u, i.id), its = blendValue(to, u, i.id);
        const bool timed = i.id >= kEnvelopes && i.id < kLfosEnd;
        const bool notes = timed && std::max(was, its) >= kFirstNote;
        if (notes && !by.types) continue;
        blendPutValue(store, u, i.id, at.zone, notes ? its : blendToward(was, its, by.amount));
    }
}

void blendTyped(std::vector<uint8_t>& store, const XtBlendPlace& at, const XtBlendPlace& to, XtBlendUnit unit,
                const XtBlendBy& by) {
    const BlendUnitOf& u = blendUnitAt(unit);
    int first = 0, last = -1;
    if (u.slots == 0 || !xtEffectTypeIds(u.block, blendValue(at, u, u.type), first, last)) return;
    for (int id = first; id <= last; ++id) {
        const XtTypedDesc* d = xtTypedDesc(id);
        if (d == nullptr || d->min == d->max) continue;
        const int was = xtPatchTyped(at.store, u.slots, id, at.zone, u.cosm);
        const int its = xtPatchTyped(to.store, u.slots, id, to.zone, u.cosm);
        const bool notes = by.isNote && (by.isNote(id, was) || by.isNote(id, its));
        const bool whole = notes || xtBlendIsList(id);
        if (whole && !by.types) continue;
        blendPutValue(store, u, u.slots + d->slot, at.zone, whole ? its : blendToward(was, its, by.amount));
    }
}
} // namespace

std::vector<XtBlendUnit> xtBlendUnits(XtBlendPart part) {
    std::vector<XtBlendUnit> units;
    for (size_t i = 0; i < kUnits.size(); ++i)
        if (kUnits[i].part == part) units.push_back(static_cast<XtBlendUnit>(i));
    return units;
}

std::vector<XtBlendId> xtBlendIds(XtBlendUnit unit) {
    std::vector<XtBlendId> ids;
    for (const BlendRun& r : blendUnitAt(unit).runs)
        for (int line = 0; line < (ofPattern(r.first) ? kPatternLines : 1); ++line)
            for (int id = r.first; id <= r.last; ++id)
                if (!blendHighHalf(id)) ids.push_back({ id, line });
    return ids;
}

bool xtBlendIsList(int id) {
    constexpr int kLongestShort = 5;   // a range no longer than this is a switch, a Type or a few choices
    if (blendLongList(id)) return true;
    if (id < kXtDescIds) {
        const XtParamDesc* d = xtParamDesc(id);
        return d == nullptr || d->max - d->min <= kLongestShort;
    }
    const XtTypedDesc* t = xtTypedDesc(id);
    return t == nullptr || t->max - t->min <= kLongestShort;
}

bool xtBlendNoteText(const std::string& text) {
    return text.size() > 2 && text[1] == '/' && std::isdigit(static_cast<unsigned char>(text[2])) != 0;
}

bool xtBlendOn(const XtBlendPlace& at, XtBlendUnit unit) {
    const BlendUnitOf& u = blendUnitAt(unit);
    const XtBlendPlace own = blendPlaced(u, at);
    const bool through = u.slots != 0 && blendValue(own, u, u.type) == 0;
    return !through && (u.on == kNone || blendValue(own, u, u.on) != 0);
}

int xtBlendType(const XtBlendPlace& at, XtBlendUnit unit) {
    const BlendUnitOf& u = blendUnitAt(unit);
    return u.type == kNone ? 0 : blendValue(blendPlaced(u, at), u, u.type);
}

bool xtBlendSame(const XtBlendPlace& a, const XtBlendPlace& b, XtBlendUnit unit) {
    std::vector<uint8_t> copied = a.store;
    xtBlendCopy(copied, a.zone, b, unit);
    return copied == a.store;
}

void xtBlendCopy(std::vector<uint8_t>& store, int zone, const XtBlendPlace& from, XtBlendUnit unit) {
    const BlendUnitOf& u = blendUnitAt(unit);
    const XtBlendPlace source = blendPlaced(u, from);
    const int to = blendPlaced(u, { store, zone }).zone;
    std::vector<XtBlendId> ids = xtBlendIds(unit);
    for (const int slot : blendSlots(u)) ids.push_back({ slot });
    for (const XtBlendId& i : ids) blendPut(store, u, i, to, blendRaw(source, u, i));
}

void xtPatchBlend(std::vector<uint8_t>& store, int zone, const XtBlendPlace& to, XtBlendUnit unit,
                  const XtBlendBy& by) {
    constexpr int kWhole = 100;
    if (by.amount <= 0) return;
    const BlendUnitOf& u = blendUnitAt(unit);
    const std::vector<uint8_t> was = store;
    const XtBlendPlace at = blendPlaced(u, { was, zone }), its = blendPlaced(u, to);
    const bool alike = xtBlendType(at, unit) == xtBlendType(its, unit) && xtBlendOn(at, unit) == xtBlendOn(its, unit);
    if (by.types && (!alike || by.amount >= kWhole)) return xtBlendCopy(store, zone, to, unit);
    if (!alike) return;
    blendFirst(store, at, its, unit, by);
    blendTyped(store, at, its, unit, by);
}
