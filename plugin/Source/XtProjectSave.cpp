// A project written to a folder: see XtProjectSave.h (v609).
#include "XtProjectSave.h"
#include "XtFiles.h"
#include <array>
#include <fstream>
#include <set>
#include <system_error>

namespace fs = std::filesystem;
using xtfile::fail;

namespace {
// [FW] a project's folders: its own files, then Patch's and Wave's (the project load's walks, 0x8948d310)
constexpr std::array<const char*, 3> kFolders { "", "Patch", "Wave" };
// Where a project is written before it is put in its place, and where Save keeps the folder as it was ([d-28])
constexpr char kMaking[] = ".saving", kBefore[] = ".before";

fs::path beside(const fs::path& folder, const char* suffix) {
    const fs::path named = folder.has_filename() ? folder : folder.parent_path();
    return named.parent_path() / (named.filename().string() + suffix);
}

bool writeFile(const fs::path& path, const std::vector<uint8_t>& bytes, std::string* why) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    out.close();
    if (!out) return fail(why, ("can't write " + path.string()).c_str());
    return true;
}

// Every file of every folder of `project` into `to`, a folder made for it
bool writeEveryFolder(const XtProjectSource& project, const fs::path& to, std::string* why) {
    std::error_code e;
    for (const char* folder : kFolders) {
        const fs::path into = to / folder;
        if (!fs::create_directories(into, e) && e) return fail(why, ("can't make " + into.string()).c_str());
        std::set<std::string, decltype(&xtCaselessBefore)> names(&xtCaselessBefore);
        for (const XtProjectEntry& entry : project.list(folder)) {
            const std::string alike = std::string(folder) + "/" + entry.name + ": another file's name but for case";
            if (!names.insert(entry.name).second) return fail(why, alike.c_str());
            if (!writeFile(into / entry.name, project.read(folder, entry.name), why)) return false;
        }
    }
    return true;
}

// `project` written into `making` (a save that stopped there before cleared first): false, `making` then gone, if a
// write fails
bool writeBeside(const XtProjectSource& project, const fs::path& making, std::string* why) {
    std::error_code e;
    fs::remove_all(making, e);
    if (writeEveryFolder(project, making, why)) return true;
    fs::remove_all(making, e);
    return false;
}
} // namespace

bool xtProjectSaveAs(const XtProjectSource& project, const fs::path& folder, std::string* why) {
    std::error_code e;
    if (fs::exists(folder, e)) return fail(why, "a folder of that name is there");
    const fs::path making = beside(folder, kMaking);
    if (!writeBeside(project, making, why)) return false;
    fs::rename(making, folder, e);
    if (!e) return true;
    fs::remove_all(making, e);
    return fail(why, ("can't name the project " + folder.string()).c_str());
}

bool xtProjectSave(const XtProjectSource& project, const fs::path& folder, std::string* why) {
    std::error_code e;
    const fs::path making = beside(folder, kMaking), before = beside(folder, kBefore);
    if (!writeBeside(project, making, why)) return false;
    fs::remove_all(before, e);
    fs::rename(folder, before, e);
    if (e) {
        fs::remove_all(making, e);
        return fail(why, "can't move the project aside");
    }
    fs::rename(making, folder, e);
    if (!e) return true;
    fs::rename(before, folder, e);
    return fail(why, "can't put the saved project in its place");
}
