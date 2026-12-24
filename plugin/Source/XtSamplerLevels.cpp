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
constexpr uint32_t kTexts = 0x89850b9c, kMostText = 8;   // the screen's: addresses of texts, spaces before them
constexpr double kFullScale = 2147483648.0;

void readAt(std::ifstream& file, uint32_t address, void* to, size_t bytes) {
    file.seekg(static_cast<std::streamoff>(address - kImageBase));
    file.read(static_cast<char*>(to), static_cast<std::streamsize>(bytes));
}
}

bool XtSamplerLevels::load(const std::string& rom) {
    std::array<int32_t, kLevels> words {};   // the image is little-endian, as every host the plugin is built for
    std::ifstream file(rom, std::ios::binary);
    readAt(file, kTable, words.data(), sizeof words);
    if (!file || !std::ranges::is_sorted(words, std::greater<>()) || words.back() <= 0) return false;
    std::array<uint32_t, kLevels> texts {};
    readAt(file, kTexts, texts.data(), sizeof texts);
    for (size_t level = 0; level < texts.size(); ++level) {
        std::array<char, kMostText> text {};
        readAt(file, texts[level], text.data(), text.size() - 1);
        if (!file) return false;
        const std::string shown = text.data();
        texts_[level] = shown.substr(std::min(shown.size(), shown.find_first_not_of(' ')));
    }
    words_ = words;
    loaded_ = true;
    return true;
}

int32_t XtSamplerLevels::threshold(int level) const {
    if (!loaded_) return INT32_MAX;
    return words_[static_cast<size_t>(kLevels - 1 - std::clamp(level, 0, kLevels - 1))];
}

const std::string& XtSamplerLevels::text(int level) const {
    return texts_[static_cast<size_t>(std::clamp(level, 0, kLevels - 1))];
}

float XtSamplerLevels::decibels(int level) const {
    return static_cast<float>(20.0 * std::log10(threshold(level) / kFullScale));
}
