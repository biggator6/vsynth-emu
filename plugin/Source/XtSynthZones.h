#pragma once
// A patch's zones, which XtSynth plays: moved from XtSynth.h as they stood (v193); XtSynth::Zones names them.
#include <cstdint>
#include <memory>
#include "XtEncoded.h"
#include "XtSynthControls.h"

// A patch's zones (v154, the user's decision of 2026-11-05: a loaded patch plays all of them, kits too).  The panel, the zone
// the plugin's parameters are (zone 1 until v682, then the one the user picks, the patch's Current Zone, ID 0x123), is
// setControls' and setSample's; every other zone is a patch's data, its controls and its two waves.  Only a zone's own
// blocks are read from it (the tone block, envelopes, LFOs and COSMs: zoneControls); the patch's common and the system's
// are the panel's, as on the XT, where they aren't in a zone.  The upper keys (IDs 0x124…0x133) that pick a note's zone
// are the common's too: Controls::zoneUpper (v195).
struct XtZones {
    XtControls ctl[kXtZones];                                // [panel] unused: it is setControls'
    std::shared_ptr<const XtEncoded> wave[kXtZones][2];      // the same
    int number[kXtZones][2] = {};                            // their Wave Numbers, as setSample's; 0 a new wave
    int panel = 0;                                           // the zone the parameters are (v682)
    // The panel moved and nothing else did: ctl[panel] and wave[panel] are what the parameters and setSample now give,
    // the zone it left holds what they gave, and the voices play on (pickUpSample)
    bool move = false;
    uint32_t gen = 0;                                        // the sender's count, which XtSynth::zonesTaken says back
};

// Zone controls `c`'s own blocks with the rest `common`'s: the patch's common and the system's, which no zone has (XtSynth's
// zoneControls; the panel a zone's own blocks are put onto when it moves there, v682)
XtControls xtZoneOnCommon(XtControls c, const XtControls& common);

// The keys zone `zone` (0…15) plays, lo…hi, on the part's table as XtSynth::xtZoneOf picks by it (0x894794f0: each entry
// the larger of its upper key and the one before, the last 127): lo > hi for a zone no key reaches (v195, the Zones tab)
struct XtZoneKeys { int lo, hi; };
XtZoneKeys xtZoneKeys(const int (&upper)[kXtZones], int zone);
