// A project's file names, by number and by the XT's rules: see XtProject.h (v604, v605; out of XtProject.cpp in v607
// with the save's file name).
#include "XtProject.h"
#include <algorithm>
#include <cctype>
#include <charconv>
#include <filesystem>

namespace fs = std::filesystem;

namespace {
bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
} // namespace

// [FW] three digits, then a ' ' or a '_': the project load's number (0x894937c0 a wave's, 0x8948f8c0 and 0x8948fa60 a
// patch's; v607, where v604 took the ' ' alone), which reads back the "NNN_" the save names a nameless one
std::optional<int> xtSlotOfName(const std::string& fileName) {
    const std::string stem = fs::path(fileName).stem().string();
    const auto digits = static_cast<size_t>(kXtSlotDigits);
    if (stem.size() <= digits || (stem[digits] != ' ' && stem[digits] != '_')) return std::nullopt;
    if (!std::all_of(stem.begin(), stem.begin() + kXtSlotDigits, isDigit)) return std::nullopt;
    int slot = 0;
    std::from_chars(stem.data(), stem.data() + kXtSlotDigits, slot);
    return slot;
}

std::string xtNameOfFile(const std::string& fileName) {
    const std::string stem = fs::path(fileName).stem().string();
    return xtSlotOfName(fileName) ? stem.substr(kXtSlotDigits + 1) : stem;
}

std::string xtSlotFileName(int slot, const std::string& name, const std::string& extension) {
    std::string digits = std::to_string(slot);
    if (digits.size() < static_cast<size_t>(kXtSlotDigits))
        digits.insert(0, static_cast<size_t>(kXtSlotDigits) - digits.size(), '0');
    return digits + " " + name + extension;
}

std::string xtSavedFileName(int slot, const std::string& name, const std::string& extension) {
    std::string kept = name;
    while (!kept.empty() && kept.back() == ' ') kept.pop_back();
    const std::string numbered = xtSlotFileName(slot, "", "");
    return kept.empty() ? numbered.substr(0, kXtSlotDigits) + "_." + extension : numbered + kept + "." + extension;
}
