#pragma once
// A patch's Category (v738; HARDWARE_FIRMWARE.md {#patch-category}): one of the XT's sixteen, ID 0x10f in its store,
// which the PATCH Name and PATCH Write windows set and the PATCH List searches by.  Their names are the window's
// buttons', read from the user's rom.2.  No JUCE.  Needs xtFwOpen.  Not for the audio thread.
#include "XtFwPatchFile.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

inline constexpr int kXtPatchCategoryId = 0x10f;   // [FW] Patch Category, 0 ... 15
inline constexpr int kXtPatchCategories = 16;      // 0 is No Assign, a patch given none

// A store's; and a .p00 file's own, without the interpreter, for a list of hundreds: 0 for a file that isn't a patch
int xtPatchCategory(const std::vector<uint8_t>& store);
int xtPatchCategoryOfFile(const uint8_t* file, size_t size);
// The sixteen names, by category; none with no image
std::vector<std::string> xtPatchCategoryNames();
// What sets it in a store (xtFwPatchSet)
inline std::vector<XtPatchSet> xtPatchCategorySets(int category) {
    return { { kXtPatchCategoryId, category } };
}
