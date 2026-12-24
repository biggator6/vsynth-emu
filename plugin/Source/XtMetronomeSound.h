#pragma once
// What the metronome plays (v723; XtMetronome.h, HARDWARE_FIRMWARE.md {#sampler-metronome}), from the user's image: its
// two clicks, and each Metronome Level's gain by the firmware's own routine.  Read once, off the audio thread.
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

struct XtMetronomeSound {
    static constexpr int kLevels = 128;
    static constexpr int kAccentFrames = 0x4000, kBeatFrames = 0x10c0;   // [FW 0x894dafb0] [FW 0x894daff2]
    std::vector<int16_t> accent, beat;
    std::array<float, kLevels> gains {};
    static std::shared_ptr<const XtMetronomeSound> load(const std::string& rom);   // none where the image hasn't it
};
