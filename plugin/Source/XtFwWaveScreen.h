#pragma once
// The values of rom.2's SAMPLE Edit and Loop screens, by ID, and the two routines those screens read and set them with:
// out of XtFwWaveEdit.cpp in v729 for the aids (XtFwWaveAids.cpp), each of which answers them for the screen it runs.
#include <cstdint>
#include <map>

namespace xtwavescreen {
// [FW] a value read (screen, ID, …) and set (…, the value on the stack), which holds it to its range (0x8937bdb0)
inline constexpr uint32_t kGet = 0x8937ce90, kSet = 0x8937ced0;
// [FW] Current, the four loop points in the loop setter's order (the forward loop's start and end, the backward's end and
// start: it starts at its later frame), Edit Start and End
inline constexpr int kCurrentId = 0x139c, kLoopIds = 0x139d, kLoops = 4, kFromId = 0x13a1, kToId = 0x13a2;
using Values = std::map<int, long>;
} // namespace xtwavescreen
