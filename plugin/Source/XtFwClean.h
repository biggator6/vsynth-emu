#pragma once
// A project cleaned as rom.2's DISK Clean Project cleans it (v606; HARDWARE_FIRMWARE.md {#clean-project}): the task's
// clean (0x89480a20) run whole in the interpreter on a bank of the project's 512 patch stores, the wave store's
// queries, deletes and moves answered by hooks from the project's waves.  Load-time firmware, so run, not ported (the
// user's rule, 2026-10-28).  Needs xtFwOpen.  Not for the audio thread.
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// What the wave store holds at a number, as a project's load leaves it: nothing, a user wave held loaded (0x8949e5c0's
// yes) or a link to a preset set (0x8949ee20's index, 0 or more)
enum class XtCleanHeld : uint8_t { none, user, link };

// The screen's two options (0x8985cf55, 0x8985cf57), both off when the XT starts
struct XtCleanOptions {
    bool keepUnusedWaves = false;
    bool keepPatchNumbering = false;
};

// One of the store's moves (0x8949f6d0), or of the renumbering's copies (0x894801c0): a wave's or a patch's number
// before and after
struct XtCleanMove {
    int to = 0, from = 0;
};

// What the clean did.  `number`: each old wave number's new one, 0 … 999 (0 for none, or one deleted), rom.2's table
// after its numbering.  `deleted`: the numbers whose records it deleted (0x8949fc70), in order.  `moved`: the store's
// moves, in order; `held` what the store holds after them, by number 0 … 999.  `copied`: the patches the renumbering
// moved, in order.  `stores`: the bank's 512 stores after, number 1 first.
struct XtFwCleaned {
    std::vector<int> number, deleted;
    std::vector<XtCleanMove> moved, copied;
    std::vector<XtCleanHeld> held;
    std::vector<std::vector<uint8_t>> stores;
};

// The clean of a project whose bank holds `stores` (512 of them, number 1 first, each a patch's store; an empty
// number's state, its first byte, 2) and whose wave store holds `held` (by number, 0 … 999).  None (and why) for a
// bank not 512 stores of a patch's size, a list not 1000 numbers, a routine that fails or a clean that gives up (a
// move the store refuses).
std::optional<XtFwCleaned> xtFwClean(const std::vector<std::vector<uint8_t>>& stores,
                                     const std::vector<XtCleanHeld>& held, const XtCleanOptions& options,
                                     std::string* why = nullptr);
