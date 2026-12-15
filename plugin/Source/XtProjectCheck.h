#pragma once
// What xt_files' project checks share (XT_FILES_MAIN only; v605, out of XtProjectCheck.cpp for its second user,
// XtProjectImportCheck.cpp): the disk image's Internal.prj as a project's source, and the projects beside the ROM.
#ifdef XT_FILES_MAIN
#include "XtFiles.h"
#include "XtProject.h"
#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

inline constexpr std::string_view kXtImageProject = "Internal.prj";

// The disk image's Internal.prj as a project's source, through its FAT
class XtImageProject final : public XtProjectSource {
public:
    explicit XtImageProject(const XtDiskImage& disk) : d(disk) {}
    std::vector<XtProjectEntry> list(const std::string& folder) const override {
        std::vector<XtProjectEntry> out;
        for (const XtDiskImage::Entry& e : d.list(path(folder)))
            if (!e.isDir) out.push_back({ e.name, e.size });
        return out;
    }
    std::vector<uint8_t> read(const std::string& folder, const std::string& file) const override {
        const std::vector<XtDiskImage::Entry> entries = d.list(path(folder));
        const auto at = std::ranges::find(entries, file, &XtDiskImage::Entry::name);
        return at != entries.end() ? d.read(*at) : std::vector<uint8_t> {};
    }
private:
    static std::string path(const std::string& folder) {
        return folder.empty() ? std::string(kXtImageProject) : std::string(kXtImageProject) + "/" + folder;
    }
    const XtDiskImage& d;
};

// A store renumbered by a rewrite (the import's 0x894814e0, the clean's 0x89481470) against the store it came from:
// each OSC's Wave Number as the rewrite gives it (a PCM OSC's wave's new number, 0 where it has none; any other OSC's
// 0), each not so added to `wavesWrong`; then every other byte, those apart added to `bytesMoved` (v605's comparePatch,
// shared with the clean's check in v606)
inline void xtCheckRenumbered(const std::vector<uint8_t>& was, const std::vector<uint8_t>& now,
                              const std::vector<int>& newNumber, int& wavesWrong, long& bytesMoved) {
    std::vector<uint8_t> after = now, before = was;
    if (after.size() != before.size()) {
        ++wavesWrong;
        return;
    }
    for (int zone = 0; zone < kXtStoreZones; ++zone)
        for (int osc = 0; osc < kXtOscs; ++osc) {
            const int old = xtPatchWaveNumber(was, zone, osc);
            const bool pcm = xtPatchOscType(was, zone, osc) == kXtOscPcm;
            const int expected = pcm && old > 0 ? newNumber[static_cast<size_t>(old)] : 0;
            wavesWrong += xtPatchWaveNumber(after, zone, osc) != expected;
            for (std::vector<uint8_t>* s : { &before, &after })
                xtStoreRawPut(xtVSynthStore(), *s, xtOscId(osc, kXtOscWaveAt), zone, 0, 0);
        }
    bytesMoved += xtfile::storeBytesApart(before, after);
}

// A project's source with every fifth patch number's file left out, so the renumbering has gaps to close: in 1 … 492,
// and in Rhythm mode's 493 … 512, which it leaves (v607, out of XtProjectCleanCheck.cpp for its second user,
// XtProjectCleanFilesCheck.cpp)
class XtWithGaps final : public XtProjectSource {
public:
    explicit XtWithGaps(const XtProjectSource& source) : s(source) {}
    std::vector<XtProjectEntry> list(const std::string& folder) const override {
        std::vector<XtProjectEntry> out = s.list(folder);
        if (folder == "Patch")
            std::erase_if(out, [](const XtProjectEntry& e) { return xtSlotOfName(e.name).value_or(1) % kEvery == 0; });
        return out;
    }
    std::vector<uint8_t> read(const std::string& folder, const std::string& file) const override {
        return s.read(folder, file);
    }
private:
    static constexpr int kEvery = 5;
    const XtProjectSource& s;
};

// The .prj folders beside the ROM (xtProjectsFolder's), sorted
inline std::vector<std::filesystem::path> xtProjectFoldersBeside(const std::string& rom) {
    std::vector<std::filesystem::path> out;
    std::error_code e;
    for (std::filesystem::directory_iterator it(xtProjectsFolder(rom), e), end; !e && it != end; it.increment(e))
        if (it->path().extension() == ".prj") out.push_back(it->path());
    std::ranges::sort(out);
    return out;
}
#endif
