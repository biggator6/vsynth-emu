#pragma once
// The V-Synth's PATCH Copy and RHYTHM Copy (v736; HARDWARE_FIRMWARE.md {#patch-copy}): one part of a patch's sound into
// another's, by rom.2's own routines run in the interpreter (the user's rule for load-time firmware).  The windows'
// EXECUTEs (0x893c7570, 0x893c7e90) run one routine a part, given the source patch, its zone and which of its two OSCs or
// COSMs, and the same of where it goes; a key of a Rhythm Kit is its octave's patch and the zone it plays there.  Their
// check is xt_files' copy part (XtPatchCopyCheck.cpp).  The arpeggio's copy takes the pattern's 16 lines and, running on
// past them, the Multi Step Modulator's settings; the arpeggio's own settings stay, all as on the XT.
// Needs xtFwOpen.  Not for the audio thread.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// What is copied, in the windows' buttons' order [MAN p. 73].  A zone's own come first; from `mfx` on they are the
// patch's, which the XT copies from a stored patch alone
enum class XtCopyPart { zone, osc, cosm, tva, mfx, chorus, reverb, arpeggio, steps };
inline constexpr size_t kXtCopyParts = 9;
constexpr bool xtCopyOfZone(XtCopyPart part) { return part <= XtCopyPart::tva; }
constexpr bool xtCopyOfTwo(XtCopyPart part) { return part == XtCopyPart::osc || part == XtCopyPart::cosm; }

// A copy: its part, the zones (0 to 15) and, for an OSC or a COSM, which of the two (0 or 1)
struct XtPatchCopy {
    XtCopyPart part = XtCopyPart::zone;
    int fromZone = 0, toZone = 0, fromUnit = 0, toUnit = 0;
};

// `what` of the store `from` into `store`, which may hold the same patch.  False (and why, `store` as it was) with no
// image, a store that isn't a patch's, a zone or a unit there is none of, or if the routine fails
bool xtFwPatchCopy(std::vector<uint8_t>& store, const std::vector<uint8_t>& from, const XtPatchCopy& what,
                   std::string* why = nullptr);

// The zone of a store that key `key` plays, by its Octave Shift and splits, as the synth finds it.  RHYTHM Copy's own
// look (0x894613f0, 0x894614b0) gives zone 1 for a key over all fifteen splits, which plays zone 16
int xtStoreZoneOf(const std::vector<uint8_t>& store, int key);
