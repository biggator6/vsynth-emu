#pragma once
// The SAMPLING screen's levels as rom.2 has them (v722; HARDWARE_FIRMWARE.md {#sampler-triggers}): the 128 int32 words
// at 0x897a7fe0, the loudest first, that Trigger Level (0x4fb) picks its threshold from and the screen's meters count
// their steps by.  Read from the user's image at run time.  Not for the audio thread.
#include <array>
#include <cstdint>
#include <string>

class XtSamplerLevels {
public:
    static constexpr int kLevels = 128;
    bool load(const std::string& rom);   // false, and none, from a file that is no such image
    bool loaded() const { return loaded_; }
    // [FW 0x894a71d8] Trigger Level's threshold: the entry as many from the last as the level; before a load, none a
    // word can reach
    int32_t threshold(int level) const;
    float decibels(int level) const;     // that word's, of full scale
    // [FW 0x89850b9c] What the screen shows for it ("-12.0"; "-oo" at 0): its own list, a step under the word's
    const std::string& text(int level) const;

private:
    std::array<int32_t, kLevels> words_ {};
    std::array<std::string, kLevels> texts_;
    bool loaded_ = false;
};
