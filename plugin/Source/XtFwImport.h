#pragma once
// Patches brought into a project as rom.2's Import Files brings them (v605; HARDWARE_FIRMWARE.md {#import-files}): the
// routines of its patch task (0x8948e330) run in the interpreter, the wave store's and the work area's queries answered
// by hooks from the project the patches go into.  Load-time firmware, so run, not ported (the user's rule,
// 2026-10-28).  Needs xtFwOpen.  Not for the audio thread.
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// Whether the project the patches go into holds a wave, or a patch, at a number
using XtImportTaken = std::function<bool(int number)>;

// The new number of each wave the patches play, by its old number 0 … 999 (0 where none plays it): rom.2's table
// cleared (0x89481270), each store's file layout (0x8947de90) marked (0x89481360: in each of its 16 zones each PCM
// OSC's Wave Number), then numbered (0x894815a0): each marked number, the lowest first, given the lowest number past
// the last one given that `taken` leaves free.  `room` false where too few are free: the task then brings in nothing.
struct XtImportNumbers {
    bool room = false;
    std::vector<int> number;
};
std::optional<XtImportNumbers> xtFwImportWaves(const std::vector<std::vector<uint8_t>>& stores,
                                               const XtImportTaken& taken, std::string* why = nullptr);

// The numbers `count` patches take, in order: `room` false where fewer than `count` are free (0x8948ce70), else each
// the lowest free number from the one after the last given (0x8948cdd0); free where `taken` says no patch holds it, as
// 0x894808e0's state 2 (an empty slot) says.  None (and why) for a routine that fails.
struct XtImportSlots {
    bool room = false;
    std::vector<int> slot;
};
std::optional<XtImportSlots> xtFwImportSlots(int count, const XtImportTaken& taken, std::string* why = nullptr);

// A patch's store with its waves renumbered by rom.2's rewrite (0x894814e0) on its file layout: in each of its 16
// zones a PCM OSC's Wave Number made `numbers`' entry for it (and its OSC Type PCM again where that isn't 0), any other
// OSC's made 0; read back into a store as the firmware loads one (0x8947dae0).  False (and why) for a store not a
// patch's size or a routine that fails; `store` is then as it was.
bool xtFwImportRewrite(std::vector<uint8_t>& store, const std::vector<int>& numbers, std::string* why = nullptr);
