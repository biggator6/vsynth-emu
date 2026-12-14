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
