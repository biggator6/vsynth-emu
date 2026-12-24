#pragma once
// The direct part's Breath (v813; Vc2PlayDirect.h), the rule of HARDWARE_FIRMWARE.md {#vc2-breath} written again apart
// from Vc2Breath: the loudest of the input frames' word 3 since the last 50 ms, its top seven bits a third of the new
// level, two thirds the old, sent by the number of Breath's Voice Assign when it isn't the last's.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <vector>

class Vc2PlayDirectBreath {
public:
    static constexpr int kWord = 3;
    // A block about to be given: true when 50 ms (2205 frames) have gone and the level moved under a number that is a
    // controller's, `value` then the message's
    bool due(int number, uint8_t& value) {
        if (frames_ < kEvery) return false;
        frames_ -= kEvery;
        const int was = level_;
        level_ = (int)((loudest_ / (1 << 24) + 2 * level_) / 3);
        loudest_ = 0;
        value = (uint8_t)level_;
        return level_ != was && number != 0;
    }
    void heard(const std::vector<int32_t>& frames, int words) {
        for (size_t i = kWord; i < frames.size(); i += (size_t)words)
            loudest_ = std::max(loudest_, std::llabs((long long)frames[i]));
        frames_ += (int)frames.size() / words;
    }

private:
    static constexpr int kEvery = 2205;
    int frames_ = 0, level_ = 0;
    long long loudest_ = 0;
};
