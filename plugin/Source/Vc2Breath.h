#pragma once
// rom.4's Breath (v813): the mic's volume as a controller of the part's own, by the number Breath's Voice Assign (ID
// 0xba) names, OFF as rom.4's defaults leave it.  Two routines, bit for bit under xt_vc2in: the peak each block (0x8935ae70, of the
// received frame's word 3, the mic past its Pre Gain alone), and every 50 ms (the screen's task's alarm) the peak's top
// seven bits, averaged a third at a time, sent when they move (0x8935a180).  HARDWARE_FIRMWARE.md {#vc2-breath}.
// Real-time.
#include <cstdint>
#include <optional>

class Vc2Breath {
public:
    static constexpr int kAssign = 0xba;      // [FW] Breath's Voice Assign ("Pedal $ Assign" in the names' table)
    static constexpr int kWord = 3;           // [FW] the received frame's word it follows
    static constexpr int kBlock = 32;
    static constexpr int kEveryMs = 50;       // [FW 0x893f4fce] the task's alarm
    static constexpr uint8_t kSource = 3;     // [FW 0x8935a1e8] its messages' source
    // 0x8935ae70: a block's frames, `stride` words each, their word 3 followed
    void block(const int32_t* frames, int stride);
    // 0x8935a180: the 50 ms' value, when it has moved and `number` is a controller's: 0 and 32 none
    std::optional<uint8_t> tick(int number);

    int32_t peak = 0;    // +0x148 of 0x8997f630
    int32_t level = 0;   // 0x8993452c: the average
    int32_t last = 0;    // 0x89934528: as of the last time it moved
};
