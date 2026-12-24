#pragma once
// The VC-2's Patch Controller Copy (v804; HARDWARE_FIRMWARE.md {#vc2-patch-manage}; the manual's p. 23): rom.4's own
// Execute (0x8944faa0, event 16) run in the interpreter on a bank of the patches copied to.  It writes each Matrix
// Control's Source, Sens 1 and Sens 2, and leaves its two destinations, which hang on the patch; which of the eight
// controls go is by the source's Patch Category.  Its check is xt_vc2patch's (Vc2ControllerCopyCheck.cpp).  Not for the
// audio thread.
#include <cstdint>
#include <string>
#include <vector>

// `source`'s controller settings into each store of `into` (kVc2StoreBytes each).  False (and why) before the image is
// kept (vc2LoadPatchFiles), for a store not a patch's size, or a routine that faults; `into` is then as it was
bool vc2ControllerCopy(const std::vector<uint8_t>& source, std::vector<std::vector<uint8_t>>& into,
                       std::string* why = nullptr);
