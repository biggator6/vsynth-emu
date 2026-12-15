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

// [FW] a file's name as rom.2's folder list keeps it to sort by (0x8949d3d0, v608): the part before its last '.',
// whole when 16 characters or fewer, else its first 7, "..", and its last 7; then the part after the '.', 4 characters
// at most
// ([gap] a longer one, and a name with no '.', are the 8.3 name's and another cut's, which no project's file reaches)
struct ListName {
    std::string stem, extension;
};
constexpr size_t kStemKept = 16, kStemEnds = 7, kExtensionKept = 4;
ListName listName(const std::string& fileName) {
    const size_t dot = fileName.rfind('.');
    std::string stem = fileName.substr(0, dot);
    if (stem.size() > kStemKept) stem = stem.substr(0, kStemEnds) + ".." + stem.substr(stem.size() - kStemEnds);
    return { stem, dot == std::string::npos ? "" : fileName.substr(dot + 1, kExtensionKept) };
}
} // namespace

bool xtCaselessBefore(const std::string& a, const std::string& b) {
    const auto lower = [](char c) { return std::tolower(static_cast<unsigned char>(c)); };
    return std::ranges::lexicographical_compare(a, b, {}, lower, lower);
}

bool xtCaselessSame(const std::string& a, const std::string& b) {
    return !xtCaselessBefore(a, b) && !xtCaselessBefore(b, a);
}

bool xtListsBefore(const std::string& a, const std::string& b) {
    const ListName x = listName(a), y = listName(b);
    if (xtCaselessBefore(x.stem, y.stem) || xtCaselessBefore(y.stem, x.stem)) return xtCaselessBefore(x.stem, y.stem);
    return xtCaselessBefore(x.extension, y.extension);
}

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

std::string xtLoadedName(const std::string& fileName) {
    const size_t past = xtSlotOfName(fileName) ? kXtSlotDigits + 1 : 0;
    std::string name = fileName.substr(past, kXtRecordChars);
    if (const size_t dot = name.rfind('.'); dot != std::string::npos) name.erase(dot);
    return name;
}

bool xtHiddenName(const std::string& fileName) { return fileName.empty() || fileName.front() == '.'; }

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
