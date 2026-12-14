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

// A machine on the image with `store` at kXtFwPatchStore; none (and why) for a store not a patch's size, or no image
std::unique_ptr<xtfw::Machine> xtFwPatchMachine(const std::vector<uint8_t>& store, std::string* why);
// False, and why: `what` and the interpreter's error
bool xtFwCallFailed(std::string* why, const char* what, const Sh4& c);
