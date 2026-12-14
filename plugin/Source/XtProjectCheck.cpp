// xt_files' projects (v604, XT_FILES_MAIN; its main is XtFilesCheck.cpp's): the librarian's model of a project
// (XtProject.h) read from each project beside the ROM (<repo>/analysis/projects/*.prj) and from the disk image's
// Internal.prj, each patch's references against the firmware's own reads of its store (0x894817b0, the bits;
// 0x89484310, the value): its zones' Range Upper till the first at 127, and each OSC's Type and Wave Number in them.
// And each patch's name against its store's, and the project's counts, which the baseline holds.
//   xt_files <rom> project <folder>    the same line for any folder, and the time its read took
#ifdef XT_FILES_MAIN
#include "XtProject.h"
#include "XtFiles.h"
#include "XtFirmware.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <optional>
#include <string_view>

namespace fs = std::filesystem;

namespace {
using xtfile::fnv;
constexpr std::string_view kImageProject = "Internal.prj";
constexpr int kZones = 16, kRangeUpper = 0x124, kTopKey = 127;   // [FW] a patch's zones and their Range Upper IDs

// The disk image's Internal.prj as a project's source, through its FAT
class ImageProject final : public XtProjectSource {
public:
    explicit ImageProject(const XtDiskImage& disk) : d(disk) {}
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
    std::string path(const std::string& folder) const {
        return folder.empty() ? std::string(kImageProject) : std::string(kImageProject) + "/" + folder;
    }
    const XtDiskImage& d;
};

// One value of zone `zone` by the firmware's reads of the store `fw` holds; none if they fail
std::optional<int> firmwareValue(XtFwPatchReader& fw, int id, int zone) {
    int raw = 0, value = 0;
    if (!fw.read(xtPatchSection(id, zone), id, raw, value)) return std::nullopt;
    return value;
}

// The store's references by the firmware's reads, as xtPatchWaveRefs gives them by the port's; none if a read fails.
// Each value read counted in `values`.
std::optional<std::vector<XtWaveRef>> firmwareRefs(XtFwPatchReader& fw, long& values) {
    int zones = kZones;
    for (int zone = 0; zone < kZones; ++zone) {
        const auto upper = firmwareValue(fw, kRangeUpper + zone, 0);
        ++values;
        if (!upper) return std::nullopt;
        if (*upper < kTopKey) continue;
        zones = zone + 1;
        break;
    }
    std::vector<XtWaveRef> refs;
    for (int zone = 0; zone < zones; ++zone)
        for (int osc = 0; osc < kXtOscs; ++osc) {
            const auto type = firmwareValue(fw, xtOscId(osc, kXtOscTypeAt), zone);
            const auto wave = firmwareValue(fw, xtOscId(osc, kXtOscWaveAt), zone);
            values += 2;
            if (!type || !wave) return std::nullopt;
            if (*type == kXtOscPcm && *wave > 0) refs.push_back({ zone, osc, *wave });
        }
    return refs;
}

// What one project's line counts
struct ProjectTally {
    int unread = 0, named = 0, twice = 0, toEmpty = 0, unplayed = 0, refsDifferent = 0, refs = 0;
    std::array<int, 4> kinds {};   // by XtWaveKind
    long values = 0;
    uint64_t hash = 0xcbf29ce484222325ull;
};

// How many files hold a number another file holds already: the lists are by number
template <typename T> int heldTwice(const std::vector<T>& items) {
    int n = 0;
    for (size_t i = 1; i < items.size(); ++i) n += items[i].slot == items[i - 1].slot;
    return n;
}

// Each patch's references against the firmware's, and its name against its store's
void comparePatches(const XtProjectSource& source, const XtProject& p, ProjectTally& t, bool first) {
    XtFwPatchReader fw;
    for (const XtProjectPatch& patch : p.patches) {
        const std::vector<uint8_t> bytes = source.read("Patch", patch.file);
        XtPatchFile read;
        if (!xtPatchRead(bytes.data(), bytes.size(), read)) continue;
        t.named += xtPatchStoreName(read.store) == patch.name;
        fw.load(read.store);
        const auto refs = firmwareRefs(fw, t.values);
        t.refs += static_cast<int>(patch.refs.size());
        for (const XtWaveRef& r : patch.refs) {
            t.hash = fnv(&r, sizeof r, t.hash);
            t.toEmpty += xtProjectWaveAt(p, r.wave) == nullptr;
        }
        if (refs && *refs == patch.refs) continue;
        ++t.refsDifferent;
        if (first && t.refsDifferent < 20)
            std::printf("patch %s: %zu references, the firmware's %s\n", patch.file.c_str(), patch.refs.size(),
                        refs ? std::to_string(refs->size()).c_str() : "unread");
    }
}

// One project read by the model and checked; prints its line, gives how many came out wrong
int checkProject(std::string_view name, const XtProjectSource& source, bool first) {
    XtProject p = xtProjectRead(source);
    ProjectTally t;
    t.unread = xtProjectReadAllRefs(source, p);
    t.twice = heldTwice(p.patches) + heldTwice(p.waves);
    for (const XtProjectWave& w : p.waves) {
        ++t.kinds[static_cast<size_t>(w.kind)];
        t.unplayed += xtProjectPlayers(p, w.slot).empty();
        t.hash = fnv(w.file.data(), w.file.size(), fnv(&w.linkTo, sizeof w.linkTo, t.hash));
    }
    for (const XtProjectPatch& patch : p.patches) t.hash = fnv(patch.name.data(), patch.name.size(), t.hash);
    comparePatches(source, p, t, first);
    std::printf("project %.*s: %zu patches (%d not patches, %d named as their stores), %zu waves (%d XT, %d links, "
                "%d .vpw, %d plain), %zu system, %zu others, %d numbers held twice; %d references (%d to an empty "
                "number), %d waves played by none; %ld values against the firmware's reads, %d patches different; "
                "%ju bytes of waves; hash %016llx\n",
                static_cast<int>(name.size()), name.data(), p.patches.size(), t.unread, t.named, p.waves.size(),
                t.kinds[0], t.kinds[1], t.kinds[2], t.kinds[3], p.system.size(), p.others.size(), t.twice, t.refs,
                t.toEmpty, t.unplayed, t.values, t.refsDifferent, xtProjectWaveBytes(p),
                static_cast<unsigned long long>(t.hash));
    return t.refsDifferent;
}
} // namespace

int xtProjectCheck(const std::string& rom, const XtDiskImage& disk, bool first) {
    std::vector<fs::path> projects;
    std::error_code e;
    for (fs::directory_iterator it(xtProjectsFolder(rom), e), end; !e && it != end; it.increment(e))
        if (it->path().extension() == ".prj") projects.push_back(it->path());
    std::ranges::sort(projects);
    int wrong = checkProject("image " + std::string(kImageProject), ImageProject(disk), first);
    for (const fs::path& folder : projects)
        wrong += checkProject(folder.filename().string(), XtProjectFolder(folder), first);
    return wrong;
}

int xtProjectShow(std::string_view folder) {
    fs::path path(folder);
    if (!path.has_filename()) path = path.parent_path();   // "Name.prj/" as a shell completes it
    const XtProjectFolder source { path };
    const auto start = std::chrono::steady_clock::now();
    XtProject p = xtProjectRead(source);
    const auto listed = std::chrono::steady_clock::now();
    xtProjectReadAllRefs(source, p);
    const auto done = std::chrono::steady_clock::now();
    const std::chrono::duration<double> files = listed - start, refs = done - listed;
    std::printf("read in %.2f s: %.2f s for the files and names, %.2f s for %zu patches' references\n",
                files.count() + refs.count(), files.count(), refs.count(), p.patches.size());
    return checkProject(path.filename().string(), source, false) ? 1 : 0;
}
#endif
