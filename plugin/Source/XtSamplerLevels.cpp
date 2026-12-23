// The SAMPLING screen's levels (XtSamplerLevels.h, v722)
#include "XtSamplerLevels.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <fstream>
#include <functional>
#include <ios>

namespace {
constexpr uint32_t kImageBase = 0x89300000;
constexpr uint32_t kTable = 0x897a7fe0;   // [FW 0x894a7390]
constexpr double kFullScale = 2147483648.0;
}

bool XtSamplerLevels::load(const std::string& rom) {
    std::array<int32_t, kLevels> words {};   // the image is little-endian, as every host the plugin is built for
    std::ifstream file(rom, std::ios::binary);
    file.seekg(static_cast<std::streamoff>(kTable - kImageBase));
    file.read(reinterpret_cast<char*>(words.data()), static_cast<std::streamsize>(sizeof words));
    if (!file || !std::ranges::is_sorted(words, std::greater<>()) || words.back() <= 0) return false;
    words_ = words;
    loaded_ = true;
    return true;
}

int32_t XtSamplerLevels::threshold(int level) const {
    if (!loaded_) return INT32_MAX;
    return words_[static_cast<size_t>(kLevels - 1 - std::clamp(level, 0, kLevels - 1))];
}

float XtSamplerLevels::decibels(int level) const {
    return static_cast<float>(20.0 * std::log10(threshold(level) / kFullScale));
}
