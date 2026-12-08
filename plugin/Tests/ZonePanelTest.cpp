// XtSynth's panel (v682): the zone the controls and setSample are, any of the sixteen (XtZones::panel).  Directly on
// XtSynth, a note on every zone, each zone its own sound (its kind, pitch, level, pan, OSC 2, COSM), two waves made here:
// - the same zones with the panel on each zone: the render the panel on zone 1 gives, bit for bit, and after a change of
//   the patch's common under the sounding notes;
// - a move under a held chord (XtZones::move), to a zone and back, a note after each on the zone it went to: the voices
//   play on and the render is the one with no move, the controls held from the move until the synth says it took the
//   set (zonesTaken), as the processor holds them;
// - what the editor is shown (XtSynthView): the panel's zone's notes alone;
// - a sound edited under its note on another zone with the panel there, as on zone 1.
// Run by VSynthEmuArpPluginTest after the zones' plugin side.
#include "ZonePanelTest.h"
#include "TestChecks.h"
#include "../Source/XtSynth.h"
#include "../Source/XtSynthView.h"
#include <array>
#include <cmath>
#include <memory>
#include <numbers>
#include <string>
#include <vector>

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 480;                   // 10 ms
constexpr int kBlocks = 120;
constexpr int kCommonAt = 90;                 // the block the patch's common changes at
constexpr int kNoteAfterMove = 5;             // the blocks from a move to a note on the zone it went to
constexpr int kVelocity = 100;
constexpr int kKeysFrom = 22, kKeysApart = 5; // zone z's note: kKeysFrom + kKeysApart × z, inside its split (commonOf)
constexpr int kWaveFrames = 22050;            // half a second at 44.1 kHz
constexpr int kLite = 0, kSolo = 1;           // the Encode Types of the two waves (xtSynthEncode)

using Waves = std::array<std::shared_ptr<const XtEncoded>, 2>;

// A sine, and two sines a fifth apart, each encoded as its kind
Waves makeWaves() {
    std::vector<std::vector<float>> one(1, std::vector<float>(kWaveFrames)), two = one;
    for (int i = 0; i < kWaveFrames; ++i) {
        const double t = 2.0 * std::numbers::pi * 220.0 * i / 44100.0;
        one[0][(size_t)i] = (float)(0.5 * std::sin(t));
        two[0][(size_t)i] = (float)(0.3 * std::sin(t) + 0.3 * std::sin(1.5 * t));
    }
    return { xtSynthEncode(one, 44100.0, kSolo, 64), xtSynthEncode(two, 44100.0, kLite, 64) };
}

// Zone z's own blocks: every zone a sound of its own
XtControls ownOf(int zone) {
    XtControls c;
    c.oscType = zone % 3 == 0 ? 0 : 1;        // analog on every third, a wave on the rest
    c.oscCoarse = zone % 5 - 2;
    c.oscLevel = 127 - 4 * zone;
    c.tvaPan = 64 + 20 * (zone % 3 - 1);
    c.osc2.on = zone % 4 == 1;
    c.osc2.oscCoarse = 7;
    c.cosm[0].on = zone % 4 == 2;
    c.cosm[0].cutoff = 60 + zone;
    return c;
}

// The patch's common: the splits, each zone's note in it; the release short; `semis` of tuning
XtControls commonOf(float semis) {
    XtControls c;
    for (int z = 0; z < kXtZones; ++z) c.zoneUpper[z] = kKeysFrom + kKeysApart * z + 2;
    c.release = 16;
    c.pitchSemis = semis;
    return c;
}

int keyOf(int zone) { return kKeysFrom + kKeysApart * zone; }

// The zones as the panel on `panel` has them: every zone's own blocks on the common, its wave and number in the set;
// the panel's to setSample and the knobs
struct Rig {
    std::unique_ptr<XtSynth> s = std::make_unique<XtSynth>();
    std::shared_ptr<XtSynth::Zones> set = std::make_shared<XtSynth::Zones>();
    std::vector<float> out;
    void block() {
        std::vector<float> l(kBlock), r(kBlock);
        s->render(l.data(), r.data(), kBlock);
        out.insert(out.end(), l.begin(), l.end());
        out.insert(out.end(), r.begin(), r.end());
    }
};

using Owns = std::array<XtControls, kXtZones>;   // each zone's own blocks, by zone

Owns ownsOf() {
    Owns o;
    for (int z = 0; z < kXtZones; ++z) o[(size_t)z] = ownOf(z);
    return o;
}

Rig rigOn(int panel, const Waves& w, const XtControls& common, const Owns& own = ownsOf()) {
    Rig g;
    g.s->prepare(kRate);
    for (int z = 0; z < kXtZones; ++z) {
        g.set->ctl[z] = xtZoneOnCommon(own[(size_t)z], common);
        g.set->wave[z][0] = w[(size_t)(z % 2)];
        for (int k = 0; k < 2; ++k) g.set->number[z][k] = 1 + 2 * z + k;
    }
    g.set->panel = panel;
    g.s->setZones(g.set);
    for (int k = 0; k < 2; ++k) g.s->setSample(g.set->wave[panel][k], k, g.set->number[panel][k]);
    g.block();                                // the set and the waves taken, before the knobs
    g.s->setControls(g.set->ctl[panel]);
    return g;
}

// The same, a note on every zone
Rig chordOn(int panel, const Waves& w, const XtControls& common) {
    Rig g = rigOn(panel, w, common);
    for (int z = 0; z < kXtZones; ++z) g.s->noteOn(keyOf(z), kVelocity / 127.0f);
    return g;
}

// What the editor is shown of the synth (XtSynthView): the panel's zone's notes alone, its knobs and wave being theirs
void viewOfPanel(TestChecks& check, const Waves& w) {
    constexpr int kPanel = 5, kOther = 0;     // seen in: any panel and any other zone
    Rig g = rigOn(kPanel, w, commonOf(0.0f));
    XtSynthView view;
    g.s->noteOn(keyOf(kOther), kVelocity / 127.0f);
    g.block();
    view.take(*g.s);
    check(!view.sounding(), "a note on another zone than the panel's: none shown");
    g.s->noteOn(keyOf(kPanel), kVelocity / 127.0f);
    g.block();
    view.take(*g.s);
    check(view.sounding(), "a note on the panel's zone: shown");
}

// A sound with both OSCs through RING, COSM 1 on; `moved`, its knobs as an edit leaves them under the note
XtControls ringSound(bool moved) {
    constexpr int kRing = 1;                  // the MOD's Type 1 RING (XtToneMod.h)
    XtControls c;
    c.oscType = 0;
    c.oscCoarse = moved ? 2 : 0;
    c.osc2.on = true;
    c.osc2.oscType = 0;
    c.osc2.oscCoarse = 7;
    c.mod.on = true;
    c.mod.type = kRing;
    c.mod.level = moved ? 30 : 100;
    c.cosm[0].on = true;
    c.cosm[0].cutoff = moved ? 40 : 90;
    return c;
}

// The same sound on zone 1 with the panel there, and on another zone with the panel there: its note, and the same edit
// of its knobs under the note (the MOD's among them, which only a sounding note's update shows), sound the same
void relabelled(TestChecks& check, const Waves& w) {
    constexpr int kOther = 9, kKey = 60, kEditAt = 40;   // seen in: any zone but zone 1, any key
    std::vector<float> out[2];
    for (const int panel : { 0, kOther }) {
        XtControls common = commonOf(0.0f);
        for (int z = 0; z < kXtZones; ++z) common.zoneUpper[z] = z < panel ? z : 127;   // the key in the panel's zone
        Owns own = ownsOf();
        own[(size_t)panel] = ringSound(false);
        Rig g = rigOn(panel, w, common, own);
        g.s->noteOn(kKey, kVelocity / 127.0f);
        for (int b = 0; b < kBlocks; ++b) {
            if (b == kEditAt) g.s->setControls(xtZoneOnCommon(ringSound(true), common));
            g.block();
        }
        out[panel ? 1 : 0] = g.out;
    }
    const std::string other = std::to_string(kOther + 1);
    check(out[1] == out[0], "the panel's sound on zone " + other + ", edited under its note: zone 1's");
}

// The panel on each zone: the render of the panel on zone 1, the common changed under the notes too
void panelAnywhere(TestChecks& check, const Waves& w) {
    const XtControls common = commonOf(0.0f), later = commonOf(0.5f);
    std::vector<float> want;
    for (int panel = 0; panel < kXtZones; ++panel) {
        Rig g = chordOn(panel, w, common);
        for (int b = 0; b < kBlocks; ++b) {
            if (b == kCommonAt) g.s->setControls(xtZoneOnCommon(ownOf(panel), later));
            g.block();
        }
        if (want.empty()) want = g.out;
        const std::string zone = std::to_string(panel + 1);
        check(g.out == want, "the panel on zone " + zone + ": the render the panel on zone 1 gives");
    }
}

// Moves under the held chord, to a zone and back, against the same chord with none
void movesUnderNotes(TestChecks& check, const Waves& w) {
    const XtControls common = commonOf(0.0f), later = commonOf(0.5f);
    struct Move { int at, to; };
    static constexpr Move kMoves[] = { { 30, 5 }, { 60, 0 } };
    Rig still = chordOn(0, w, common), moving = chordOn(0, w, common);
    uint32_t gen = 0;
    for (int b = 0; b < kBlocks; ++b) {
        for (const Move& m : kMoves) {
            if (b != m.at) continue;
            auto next = std::make_shared<XtSynth::Zones>(*moving.set);
            next->move = true;
            next->panel = m.to;
            next->gen = ++gen;
            moving.set = next;
            moving.s->setZones(next);
        }
        for (const Move& m : kMoves)          // a note started after the move on the zone it went to: its wave the set's
            if (b == m.at + kNoteAfterMove)
                for (Rig* g : { &still, &moving }) g->s->noteOn(keyOf(m.to) + 1, kVelocity / 127.0f);
        const XtControls& c = b < kCommonAt ? common : later;
        still.s->setControls(xtZoneOnCommon(ownOf(0), c));
        if (moving.s->zonesTaken() == gen)    // held from a move until it is taken
            moving.s->setControls(xtZoneOnCommon(ownOf(moving.set->panel), c));
        still.block();
        moving.block();
    }
    check(moving.s->zonesTaken() == gen, "each move taken");
    check(moving.out == still.out, "moves under the held chord: the render with none");
}

} // namespace

int zonePanelTest(const juce::File& rom, const juce::File&) {
    TestChecks check{ "zone panel" };
    if (!xtSynthSetRom(rom.getFullPathName().toStdString())) {
        check(false, "the image should load");
        return check.summary();
    }
    const Waves w = makeWaves();
    check(w[0] && w[1], "both waves should encode");
    if (!w[0] || !w[1]) return check.summary();
    panelAnywhere(check, w);
    movesUnderNotes(check, w);
    viewOfPanel(check, w);
    relabelled(check, w);
    return check.summary();
}
