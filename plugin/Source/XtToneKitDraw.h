#pragma once
// A drawn case of xt_kit (XtToneKit.cpp, XT_TONE_MAIN only, v731): five patches with zones of their own (in one case in
// eight a single patch), the panel's zone, the notes, the controllers' moves, an edit and a move of the panel.
#include <algorithm>
#include <cstring>
#include <iterator>
#include <memory>
#include <vector>
#include "XtToneCases.h"
#include "XtToneFirmware.h"

struct KitKey {
    int raw = 0;
    int vel = 0;
    int on = 0;
    int off = 0;
    bool down = false;
};
struct KitMove {
    int at = 0;
    int number = 0;
    int value = 0;
};

struct KitDraw {
    static constexpr int kLowest = 24, kHighest = 108;   // an octave past the kit's keys on each side
    static constexpr int kHoldCc = 64, kSostenutoCc = 66;   // [MIDI] the two pedals
    static constexpr int kSoundOffCc = 120, kNotesOffCc = 123;   // [MIDI] two of the mode messages
    static constexpr int kBender = 128, kBendCentre = 8192;   // the bender, which has no controller's number; 14 bits

    Rng r { 0 };
    int slots = kXtKitSlots;
    int panel = 0;                      // slot × 16 + zone
    int editAt = -1;
    int moveAt = -1;
    bool movesLast = false;             // in a block, after its keys
    int blocks = 0;
    XtZoneSet set[kXtKitSlots];         // each patch, its common in ctl[0]
    std::vector<KitKey> keys;
    std::vector<KitMove> moves;

    int slotOfPanel() const { return panel / kXtZones; }
    Ctl& zoneOfPanel() { return set[slotOfPanel()].ctl[panel % kXtZones]; }
    Ctl& commonOfPanel() { return set[slotOfPanel()].ctl[0]; }

    // A patch: its zones and its key assign
    void drawPatch(XtZoneSet& patch) {
        const int zones = r.one(3) ? 1 : r.range(2, kXtZones);
        // every zone, since a key above the last split plays one past them
        for (Ctl& zone : patch.ctl) zone = drawControls(r, r.range(0, 59), false);
        Ctl& c = patch.ctl[0];
        if (zones > 1) drawSplits(r, zones, c.zoneUpper);
        c.mono = r.one(2);
        c.legato = r.one(2);
        c.clockSource = 0;
        if (zones == 1 && r.one(2)) drawChords(c);
    }
    // Several keys at once in one zone, each from the one before it: Playback Mode LEGATO, POLY
    void drawChords(Ctl& c) {
        c.mono = false;
        c.playbackMode = c.osc2.playbackMode = 1;
    }
    void drawPatches() {
        slots = r.one(8) ? 1 : kXtKitSlots;
        for (XtZoneSet& s : set) drawPatch(s);
        panel = r.range(0, slots * kXtZones - 1);
    }
    // The Modulators' settings, each drawn over its ID's own range (the parameter table: centre, default, least, most)
    void drawModulators(const std::vector<uint8_t>& rom) {
        for (XtZoneSet& p : set) {
            XtMsmSettings& s = p.ctl[0].msm;
            for (int id = kXtMsmFirstId; id <= kXtMsmLastId; ++id) {
                int16_t d[4] = {};
                std::memcpy(d, rom.data() + (kDescTab + 12u * (uint32_t)id + 4 - kRomBase), sizeof d);
                *xtMsmField(s, id) = r.range(d[2] - d[0], d[3] - d[0]);
            }
            s.master = !r.one(4);
            for (XtMsmTrackSettings& t : s.track)
                if (r.one(2)) t.zone = 0;
        }
    }
    void drawEvents() {
        blocks = r.range(500, 1200);
        editAt = r.one(2) ? r.range(0, blocks) : -1;
        moveAt = r.one(2) ? r.range(0, blocks) : -1;
        // in half the cases one octave has most of the keys, for its part's MONO, Legato and Portamento
        const int crowd = r.one(2) ? r.range(0, kXtKitSlots - 1) : -1;
        keys.resize((size_t)r.range(2, 12));
        for (KitKey& key : keys) {
            key.raw = crowd >= 0 && !r.one(3) ? 36 + 12 * crowd + r.range(0, 11) : r.range(kLowest, kHighest);
            key.vel = r.range(1, 127);
            key.on = r.range(0, blocks * 3 / 4);
            key.off = key.on + r.range(5, blocks / 2);
        }
        static constexpr int kNumbers[] = { 1,       7,       11,           80,           kBender,    kBender,
                                            kHoldCc, kHoldCc, kSostenutoCc, kSostenutoCc, kSoundOffCc, kNotesOffCc };
        movesLast = r.one(2);
        moves.resize((size_t)r.range(0, 6));
        for (KitMove& m : moves) {
            m.at = r.range(0, blocks);
            m.number = kNumbers[r.range(0, (int)std::size(kNumbers) - 1)];
            m.value = r.one(2) ? r.range(64, 127) : r.range(0, 63);
            // the bender where it already is, which is an update all the same (0x894d6ff0)
            if (m.number == kBender && r.one(2)) m.value = kBendCentre >> 7;
        }
        if (r.one(2)) drawPedal();
        if (r.one(3)) drawMeeting();
        // a key outside the kit held throughout: every part has a key down, so a MONO part's Legato takes up its tails
        if (r.one(3)) keys.push_back({ r.range(kLowest, 35), 100, 0, blocks });
    }
    // Keys and pedals that move in one block, a note truncated as it is let go; and one key pressed twice
    void drawMeeting() {
        for (size_t i = 1; i < keys.size(); ++i)
            if (r.one(2) && keys[i - 1].off > keys[i].on) keys[i - 1].off = keys[i].on;
        for (size_t i = 1; i < keys.size(); ++i)
            if (r.one(4)) keys[i].raw = keys[i - 1].raw;
        for (KitMove& m : moves)
            if (r.one(2)) m.at = keys[(size_t)r.range(0, (int)keys.size() - 1)].on;
    }
    // A pedal down over some of the keys, then up
    void drawPedal() {
        const int pedal = r.one(2) ? kHoldCc : kSostenutoCc;
        const int down = r.range(0, blocks / 2);
        moves.push_back({ down, pedal, 127 });
        moves.push_back({ r.range(down + 1, blocks), pedal, 0 });
    }
    // A knob of the panel's zone or of its patch's common, another value than it had; true for the Modulator's
    bool drawEdit() {
        Ctl& common = commonOfPanel();
        if (r.one(3)) {   // the first patch's, whichever the panel is on (v733)
            int& dest = set[0].ctl[0].msm.track[r.range(0, XtMsmSettings::kTracks - 1)].dest;
            dest = (dest + r.range(1, kXtMsmDests - 1)) % kXtMsmDests;
            return true;
        }
        int& knob = r.one(2) ? common.patchFine : zoneOfPanel().tvaLevel;
        knob = knob > 25 ? r.range(0, 25) : r.range(26, 50);
        return false;
    }

    // The panel's knobs: its zone's blocks on its patch's common, with the system's, and what a kit's patches share,
    // slot 0's as drawn
    Ctl knobs() {
        Ctl c = xtZoneOnCommon(zoneOfPanel(), commonOfPanel());
        xtSystemOn(c, set[0].ctl[0]);
        xtSharedOn(c, set[0].ctl[0]);
        return c;
    }
    // What XtSynth is given; for a move, the zone the panel goes to as the knobs will be
    std::shared_ptr<const XtZones> zones(bool move) {
        const Ctl kept = zoneOfPanel();
        if (move) zoneOfPanel() = knobs();
        auto z = std::make_shared<XtZones>();
        static_cast<XtZoneSet&>(*z) = set[0];
        if (slots > 1) {
            auto kit = std::make_shared<XtKitParts>();
            std::copy(set + 1, set + kXtKitSlots, kit->part);
            z->kit = kit;
        }
        z->panel = panel;
        z->move = move;
        zoneOfPanel() = kept;
        return z;
    }
};
