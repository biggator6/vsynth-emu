// rom.4's Breath: see Vc2Breath.h (v813).  Every address is rom.4's.
#include "Vc2Breath.h"

namespace {
constexpr int kLevelShift = 24, kThirds = 3, kOld = 2;   // [FW] the peak's top seven bits; a third new, two old
constexpr int8_t kNone = 32;                             // [FW] Bank Select's low byte: no controller, as 0
}

void Vc2Breath::block(const int32_t* frames, int stride) {
    for (int i = 0; i < kBlock; ++i) {
        const int32_t v = frames[stride * i + kWord];
        const auto size = v < 0 ? static_cast<int32_t>(0u - static_cast<uint32_t>(v)) : v;   // the lowest stays below 0
        if (size > peak) peak = size;
    }
}

std::optional<uint8_t> Vc2Breath::tick(int number) {
    level = ((peak >> kLevelShift) + kOld * level) / kThirds;
    peak = 0;
    if (level == last) return std::nullopt;
    last = level;
    const auto controller = static_cast<int8_t>(number);
    if (controller == 0 || controller == kNone) return std::nullopt;
    return static_cast<uint8_t>(level);
}
