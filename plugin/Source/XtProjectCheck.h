#pragma once
// What xt_files' project checks share (XT_FILES_MAIN only; v605, out of XtProjectCheck.cpp for its second user,
// XtProjectImportCheck.cpp): the disk image's Internal.prj as a project's source, and the projects beside the ROM.
#ifdef XT_FILES_MAIN
#include "XtFiles.h"
#include "XtProject.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <unistd.h>
#include <string>
#include <string_view>
#include <vector>

inline constexpr std::string_view kXtImageProject = "Internal.prj";

// A check line's failures, named while few, and a hash of the names it was given (v608, out of
// XtProjectCleanFilesCheck.cpp's FilesTally for its second user, XtProjectLoadCheck.cpp)
struct XtCheckTally {
    static constexpr int kShown = 4;   // the failures and differences a line names, at most
    int failed = 0;
    uint64_t hash = 0xcbf29ce484222325ull;
    void named(const std::string& name) { hash = xtfile::fnv(name.data(), name.size(), hash); }
    void failure(const char* what, const std::string& name, const std::string& why) {
        if (failed++ < kShown) std::printf("  %s %s: %s\n", what, name.c_str(), why.c_str());
    }
};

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

// A project's source with the files of one of its folders that `leaveOut` names left out (v608, out of v607's
// XtWithGaps for its second user, XtProjectLoadCheck.cpp's empty waves)
class XtLeavingOut final : public XtProjectSource {
public:
    using LeaveOut = bool (*)(const XtProjectEntry&);
    XtLeavingOut(const XtProjectSource& source, std::string folder, LeaveOut leaveOut)
        : s(source), f(std::move(folder)), out(leaveOut) {}
    std::vector<XtProjectEntry> list(const std::string& folder) const override {
        std::vector<XtProjectEntry> entries = s.list(folder);
        if (folder == f) std::erase_if(entries, out);
        return entries;
    }
    std::vector<uint8_t> read(const std::string& folder, const std::string& file) const override {
        return s.read(folder, file);
    }
private:
    const XtProjectSource& s;
    std::string f;
    LeaveOut out;
};

// A project's source with every fifth patch number's file left out, so the renumbering has gaps to close: in 1 … 492,
// and in Rhythm mode's 493 … 512, which it leaves (v607, out of XtProjectCleanCheck.cpp for its second user,
// XtProjectCleanFilesCheck.cpp)
inline XtLeavingOut xtWithGaps(const XtProjectSource& source) {
    return XtLeavingOut(source, "Patch", [](const XtProjectEntry& e) {
        constexpr int kEvery = 5;
        return xtSlotOfName(e.name).value_or(1) % kEvery == 0;
    });
}

// One wave file alone in a project's Wave folder, `bytes` named `file`, or an empty project for no bytes (v607's, out
// of XtProjectCleanFilesCheck.cpp in v610 for its second user, XtProjectImportWaveCheck.cpp).  `bytes` must outlive it
class XtOneWave final : public XtProjectSource {
public:
    XtOneWave(std::string file, const std::vector<uint8_t>* bytes) : f(std::move(file)), b(bytes) {}
    std::vector<XtProjectEntry> list(const std::string& folder) const override {
        if (folder != "Wave" || !b) return {};
        return { { f, b->size() } };
    }
    std::vector<uint8_t> read(const std::string& folder, const std::string& file) const override {
        return folder == "Wave" && b && file == f ? *b : std::vector<uint8_t> {};
    }
private:
    std::string f;
    const std::vector<uint8_t>* b;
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

// A fresh folder of the system's temporary one for what a check writes, gone with all it holds when the check is done
// (v609, the project edits' saves): a check writes nowhere else, the user's projects least of all
class XtTempFolder {
public:
    XtTempFolder() {
        std::string name = (std::filesystem::temp_directory_path() / "xt_files.XXXXXX").string();
        if (mkdtemp(name.data())) p = name;
    }
    ~XtTempFolder() {
        std::error_code e;
        if (!p.empty()) std::filesystem::remove_all(p, e);
    }
    XtTempFolder(const XtTempFolder&) = delete;
    XtTempFolder& operator=(const XtTempFolder&) = delete;
    // Empty if none could be made
    const std::filesystem::path& path() const { return p; }
private:
    std::filesystem::path p;
};

// A hash of every file under `folder`, its path there and its bytes, in name order: the same before and after a check
// that must leave it as it was (v609)
inline uint64_t xtFolderHash(const std::filesystem::path& folder) {
    std::vector<std::filesystem::path> files;
    std::error_code e;
    for (std::filesystem::recursive_directory_iterator it(folder, e), end; !e && it != end; it.increment(e))
        if (it->is_regular_file()) files.push_back(it->path());
    std::ranges::sort(files);
    uint64_t hash = 0xcbf29ce484222325ull;
    const XtProjectFolder reader(folder);
    for (const auto& file : files) {
        const std::string name = std::filesystem::relative(file, folder, e).string();
        const std::vector<uint8_t> bytes = reader.read("", name);
        hash = xtfile::fnv(bytes.data(), bytes.size(), xtfile::fnv(name.data(), name.size(), hash));
    }
    return hash;
}
#endif
