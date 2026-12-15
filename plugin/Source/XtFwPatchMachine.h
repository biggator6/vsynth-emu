#pragma once
// What the patch routines run in the interpreter share (v605, out of XtFwPatchFile.cpp for its second user,
// XtFwImport.cpp; their bodies stay there): a machine on the image with a patch's store at kXtFwPatchStore, and a
// routine's failure with the interpreter's own word on it.  Not for the audio thread.
#include "XtFwMachine.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

inline constexpr uint32_t kXtFwPatchStore = xtfw::kSamp;

// [FW] the patches' bank (0x89478680 reads it): +0 its stores' base, +4 their count (a halfword); and where the harness
// lays its stores (v607, out of XtFwClean.cpp for its second user, XtFwSave.cpp)
inline constexpr uint32_t kXtFwBankWords = 0x89c32668, kXtFwBankCount = kXtFwBankWords + 4;
inline constexpr uint32_t kXtFwBank = xtfw::kSamp + 0x10000;

// A machine on the image with `store` at kXtFwPatchStore; none (and why) for a store not a patch's size, or no image
std::unique_ptr<xtfw::Machine> xtFwPatchMachine(const std::vector<uint8_t>& store, std::string* why);
// `stores` laid out on `c` as the bank, its words set; false (and why) for a store not a patch's size
bool xtFwPutBank(Sh4& c, const std::vector<std::vector<uint8_t>>& stores, std::string* why);
// The bank's first `count` stores as `c` holds them
std::vector<std::vector<uint8_t>> xtFwBankStores(Sh4& c, size_t count);
// False, and why: `what` and the interpreter's error
bool xtFwCallFailed(std::string* why, const char* what, const Sh4& c);
