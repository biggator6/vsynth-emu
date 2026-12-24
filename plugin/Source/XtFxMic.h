#pragma once
// What rom.4's set-up asks its effect driver for the mic's pre-effect (v805; HARDWARE_FIRMWARE.md {#vc2-mic-driver}): the
// Pre Gain, the type (0 OFF, 1 COMP, 2 LIMIT, 3 NS) and twenty bytes in the driver's order (Vc2MicSetting.h has them by
// their parameters)
#include <array>
#include <cstddef>
#include <cstdint>

struct XtFxMic {
    static constexpr size_t kBytes = 20;   // [FW 0x8938ea20] what the driver copies
    int gain = 0, type = 0;
    std::array<uint8_t, kBytes> bytes {};
    bool operator==(const XtFxMic&) const = default;
};
