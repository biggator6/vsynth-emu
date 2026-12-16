// A project as the librarian edits it: Import Wave, a wave file from outside put at a number as it is (XtProjectEdit.h,
// v610; research/LIBRARIAN_PLAN.md d-24)
#include "XtProjectEdit.h"
#include "XtFiles.h"
#include "XtFwWaveFile.h"
#include <filesystem>
#include <string_view>

using xtfile::fail;

namespace {
// [FW] the extensions the waves' walk (0x89496e30) takes a file by, without case ([gap]: the kernel's compares'
// case), and the one an imported file is given: ".wav" and ".aif" by their first three letters, ".vpw" whole
// (HARDWARE_FIRMWARE.md {#project-load})
struct ImportExtension {
    std::string_view from, to;
};
constexpr std::array<ImportExtension, 4> kImportExtensions { {
    { ".wav", "wav" }, { ".aif", "aif" }, { ".aiff", "aif" }, { ".vpw", "vpw" } } };
constexpr char kNotSayable = '_';
} // namespace

std::optional<std::string> xtImportedWaveFile(int number, const std::string& fileName) {
    const std::filesystem::path path(fileName);
    const std::string extension = path.extension().string();
    const auto taken = std::ranges::find_if(kImportExtensions, [&extension](const ImportExtension& e) {
        return xtCaselessSame(extension, std::string(e.from));
    });
    if (taken == kImportExtensions.end()) return std::nullopt;
    return xtSavedFileName(number, xtImportedWaveName(path.filename().string()), std::string(taken->to));
}

std::string xtImportedWaveName(const std::string& fileName) {
    std::string name = xtLoadedName(fileName);
    std::ranges::replace_if(name, [](char c) { return !xtEditSayable(c); }, kNotSayable);
    return name;
}

bool XtProjectEdit::importWave(const std::vector<uint8_t>& bytes, const std::string& fileName, int to,
                               XtEditPlace place, std::string* why) {
    const auto named = xtImportedWaveFile(to, fileName);
    if (!named) return fail(why, "an extension no loader of the XT's takes");
    if (!xtFwImportWave(bytes, *named, nullptr, why)) return false;
    XtEditFile file { named->substr(kXtSlotDigits), xtEditBytes(bytes), {}, false, newId() };
    return land(now, XtEditKind::wave, { std::move(file), to, place, {} }, why);
}
