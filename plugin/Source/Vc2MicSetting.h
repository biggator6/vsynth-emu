#pragma once
// One of the VC-2's mic settings (v805; HARDWARE_FIRMWARE.md {#vc2-mic-driver}): the values of rom.4's parameters 0x4ff to
// 0x51f as they are read, and what rom.4's set-up (0x8935a450) hands its effect driver for them.  The pre-effect's own
// are 0x505 to 0x517 and the two levels 0x51e and 0x51f; between them the sampling screen's others, which the VC-2's
// screens don't show.
#include "XtFxMic.h"
#include <array>
#include <cstddef>
#include <cstdint>

struct Vc2MicSetting {
    static constexpr int kFirst = 0x4ff, kLast = 0x51f;   // [FW] Sampling Type; PreEffect Noise Gate Output Level
    std::array<int16_t, static_cast<size_t>(kLast - kFirst + 1)> values {};
    constexpr int16_t& at(int id) { return values[static_cast<size_t>(id - kFirst)]; }
    constexpr int at(int id) const { return values[static_cast<size_t>(id - kFirst)]; }
    bool operator==(const Vc2MicSetting&) const = default;
};

inline constexpr int kVc2MicGain = 0x504, kVc2MicType = 0x505;   // [FW] Pre Gain, PreEffect Type (OFF, COMP, LIMIT, NS)

XtFxMic vc2MicAsked(const Vc2MicSetting& s);   // XtFxMic.cpp
