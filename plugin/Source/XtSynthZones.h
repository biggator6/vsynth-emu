#pragma once
// A patch's zones, which XtSynth plays: moved from XtSynth.h as they stood (v193); XtSynth::Zones names them.
#include <cstdint>
#include <memory>
#include <optional>
#include "XtEncoded.h"
#include "XtSynthControls.h"

// A patch's zones (v154, the user's decision of 2026-11-05: a loaded patch plays all of them, kits too).  The panel, the zone
// the plugin's parameters are (zone 1 until v682, then the one the user picks, the patch's Current Zone, ID 0x123), is
// setControls' and setSample's; every other zone is a patch's data, its controls and its two waves.  Only a zone's own
// blocks are read from it (the tone block, envelopes, LFOs and COSMs: zoneControls); the patch's common and the system's
// are the panel's, as on the XT, where they aren't in a zone.  The upper keys (IDs 0x124…0x133) that pick a note's zone
// are the common's too: Controls::zoneUpper (v195).
struct XtZoneSet {
    XtControls ctl[kXtZones];                                // [panel] unused: it is setControls'
    std::shared_ptr<const XtEncoded> wave[kXtZones][2];      // the same
    int number[kXtZones][2] = {};                            // their Wave Numbers, as setSample's; 0 a new wave
};

// A Rhythm Kit (v731; HARDWARE_FIRMWARE.md, {#rhythm-kit}): five patches at once, each an octave of the keys, C2 to C7,
// each a part of the tone generator with its own key state.  XtSynth numbers their zones on: slot × 16 + zone.  The tempo,
// the Multi Step Modulator and the arpeggio are the first patch's alone
inline constexpr int kXtKitSlots = 5;   // [FW 0x897a0f7a]: the parts 0, 12, 13, 14 and 15
struct XtKitParts {
    XtZoneSet part[kXtKitSlots - 1];                         // slots 1…4's, each its patch's common in ctl[0]
};
// The slot of a key as played, before any Octave Shift; none for a key outside the kit, which is silent
std::optional<int> xtKitSlot(int key);

struct XtZones : XtZoneSet {
    std::shared_ptr<const XtKitParts> kit;                   // with one, this set is slot 0's; nullptr: a patch (v731)
    int panel = 0;                                           // the zone the parameters are (v682), in a kit slot × 16 + zone
    // The panel moved and nothing else did: ctl[panel] and wave[panel] are what the parameters and setSample now give,
    // the zone it left holds what they gave, and the voices play on (pickUpSample)
    bool move = false;
    const XtZoneSet& set(int slot) const { return slot > 0 && kit ? kit->part[slot - 1] : *this; }
    uint32_t gen = 0;                                        // the sender's count, which XtSynth::zonesTaken says back
};

// Zone controls `c`'s own blocks with the rest `common`'s: the patch's common and the system's, which no zone has (XtSynth's
// zoneControls; the panel a zone's own blocks are put onto when it moves there, v682)
XtControls xtZoneOnCommon(XtControls c, const XtControls& common);

// The settings of the whole tone generator, no patch's: `from`'s onto c (v731)
void xtSystemOn(XtControls& c, const XtControls& from);

// What a kit's patches share, its first patch's [MAN p. 102] [FW: part 0's alone, {#rhythm-kit}]: the tempo, the
// arpeggio with its pattern and the Multi Step Modulator, `from`'s onto c (v733).  The panel holds them whichever patch
// it is on, so the knobs, the transport and the Modulator's page always move the kit's own
void xtSharedOn(XtControls& c, const XtControls& from);

// The keys zone `zone` (0…15) plays, lo…hi, on the part's table as XtSynth::xtZoneOf picks by it (0x894794f0: each entry
// the larger of its upper key and the one before, the last 127): lo > hi for a zone no key reaches (v195, the Zones tab)
struct XtZoneKeys { int lo, hi; };
XtZoneKeys xtZoneKeys(const int (&upper)[kXtZones], int zone);
