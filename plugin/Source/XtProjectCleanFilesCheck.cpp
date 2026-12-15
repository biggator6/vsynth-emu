// xt_files' cleaned projects' files (v607, XT_FILES_MAIN; its main is XtFilesCheck.cpp's): a project cleaned by rom.2's
// Clean Project (XtProjectClean.h), the files its plan gives against what rom.2's save writes after the clean, each
// part of the save run in the interpreter on what the clean leaves (XtFwSave.h; HARDWARE_FIRMWARE.md {#clean-files}):
//   - the patches: the save (0x8948ff90) on the bank, its writer run: each file it writes, its name and bytes, against
//     the plan's patches in their order, each one's new file and its store as rom.2's writer writes it (xtFwPatchFile);
//   - the waves: the save (0x89497750) with each kept wave alone loaded at its new number by its extension's loader:
//     the name it writes, against the plan's new file;
//   - the .s00 files: each of rom.2's three the project has, read by its reader and written by its writer, against the
//     file the plan keeps as it is; and the plan keeps those, no other;
//   - the names, past what the projects' own files reach: the plan's first wave saved again under each of kNameCases,
//     the name rom.2's loader and save give it against the model's (its read of that file alone, xtSavedFileName).
// Each project as it is, keeping both options, and with every fifth patch out, keeping neither: numbers vacated and
// patches closed up, unused waves deleted and the rest numbered again.
#ifdef XT_FILES_MAIN
#include "XtProjectCheck.h"
#include "XtProjectClean.h"
#include "XtFiles.h"
#include "XtFwPatchFile.h"
#include "XtFwSave.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <string_view>

namespace {
using xtfile::fnv;

constexpr int kShown = 4;   // the failures and differences a line names, at most

// What one clean's files' line counts, and a hash of the names the plan gives
struct FilesTally {
    int patchNames = 0, patchBytes = 0, patchCount = 0, waveNames = 0, systemWrong = 0, recordNames = 0, failed = 0;
    uint64_t hash = 0xcbf29ce484222325ull;
    void named(const std::string& name) { hash = fnv(name.data(), name.size(), hash); }
    void failure(const char* what, const std::string& name, const std::string& why) {
        if (failed++ < kShown) std::printf("  %s %s: %s\n", what, name.c_str(), why.c_str());
    }
};

void tallyPatchFiles(const XtCleanPlan& plan, const XtFwCleaned& cleaned, FilesTally& t) {
    std::string why;
    const auto saved = xtFwSavePatches(cleaned.stores, &why);
    if (!saved) {
        t.failure("the patch save", "", why);
        return;
    }
    t.patchCount = std::abs(static_cast<int>(saved->size()) - static_cast<int>(plan.patches.size()));
    for (size_t k = 0; k < std::min(saved->size(), plan.patches.size()); ++k) {
        const XtCleanPatch& p = plan.patches[k];
        std::vector<uint8_t> file;
        if (!xtFwPatchFile(p.store, file, &why)) t.failure("patch", p.newFile, why);
        t.patchNames += (*saved)[k].name != p.newFile;
        t.patchBytes += (*saved)[k].bytes != file;
        t.named(p.newFile);
    }
}

void tallyWaveFiles(const XtProjectSource& source, const XtCleanPlan& plan, FilesTally& t) {
    for (const XtCleanWave& w : plan.waves) {
        std::string why;
        const auto saved = xtFwSaveWave(source.read("Wave", w.file), w.file, w.to, &why);
        if (!saved) {
            t.failure("wave", w.file, why);
            continue;
        }
        if (*saved != w.newFile && t.waveNames++ < kShown)
            std::printf("  wave %s: the XT writes %s, the plan %s\n", w.file.c_str(), saved->c_str(),
                        w.newFile.c_str());
        t.named(w.newFile);
    }
}

// The names to save a wave under, at the rules' edges, each a file a project holds (its number and a ' ' or '_'): the
// record's name past its number, its spaces as they are, 12 characters; the file's trailing spaces off, or none; and
// the number the save writes it at
struct NameCase {
    std::string_view name;
    int slot;
};
constexpr NameCase kNameCases[] = {
    { "001 Name", 1 },           { "007_Under score", 7 },     { "030   lead space", 30 }, { "010 trail   ", 10 },
    { "011 dot.name.x", 11 },    { "012 ", 12 },               { "015_", 15 },             { "999_last", 999 },
    { "005  two", 5 },           { "006 exactly12chr", 6 },    { "014 a b c d e f g h", 14 },
    { "016 long_name_past_twelve", 456 },
};

// One wave file alone in a project's Wave folder, for the model to read
class OneWave final : public XtProjectSource {
public:
    OneWave(std::string file, const std::vector<uint8_t>& bytes) : f(std::move(file)), b(bytes) {}
    std::vector<XtProjectEntry> list(const std::string& folder) const override {
        return folder == "Wave" ? std::vector<XtProjectEntry> { { f, b.size() } } : std::vector<XtProjectEntry> {};
    }
    std::vector<uint8_t> read(const std::string& folder, const std::string& file) const override {
        return folder == "Wave" && file == f ? b : std::vector<uint8_t> {};
    }
private:
    std::string f;
    const std::vector<uint8_t>& b;
};

// The plan's first wave saved by rom.2 under each name, against the name the model gives it: the file under that name
// read by the model alone (its record, XtProjectWave::record: a user wave's from its file's name, a link's its link's),
// then xtSavedFileName with the plan's extension
void tallyNames(const XtProjectSource& source, const XtCleanPlan& plan, FilesTally& t) {
    if (plan.waves.empty()) return;
    const XtCleanWave& w = plan.waves.front();
    const std::vector<uint8_t> bytes = source.read("Wave", w.file);
    const std::string from = std::filesystem::path(w.file).extension().string();
    const std::string to = std::filesystem::path(w.newFile).extension().string().substr(1);
    for (const NameCase& c : kNameCases) {
        const std::string file = std::string(c.name) + from;
        const XtProject alone = xtProjectRead(OneWave(file, bytes));
        std::string why;
        const auto saved = xtFwSaveWave(bytes, file, c.slot, &why);
        if (alone.waves.empty()) {
            t.failure("name", file, "the model holds no wave");
            continue;
        }
        const std::string planned = xtSavedFileName(c.slot, alone.waves.front().record, to);
        if (!saved) t.failure("name", file, why);
        else if (*saved != planned && t.recordNames++ < kShown)
            std::printf("  '%s': the XT writes '%s', the model '%s'\n", file.c_str(), saved->c_str(), planned.c_str());
        t.named(planned);
    }
}

void tallySystemFiles(const XtProjectSource& source, const XtProject& project, const XtCleanPlan& plan,
                      FilesTally& t) {
    const auto holds = [](const std::vector<std::string>& names, const std::string& name) {
        return std::ranges::find(names, name) != names.end();
    };
    for (const std::string& name : xtFwSystemNames()) {
        const bool has = holds(project.system, name);
        t.systemWrong += has != holds(plan.system, name);
        if (!has) continue;
        const std::vector<uint8_t> bytes = source.read("", name);
        std::string why;
        const auto saved = xtFwSaveSystem(name, bytes, &why);
        if (!saved) t.failure("system", name, why);
        else t.systemWrong += *saved != bytes;
    }
    t.systemWrong += static_cast<int>(std::ranges::count_if(plan.system, [&](const std::string& name) {
        return !holds(project.system, name);
    }));
}

int checkFiles(const std::string& name, const XtProjectSource& source, const XtCleanOptions& options,
               const char* setting, bool names) {
    XtProject project = xtProjectRead(source);
    xtProjectReadAllRefs(source, project);
    std::string why;
    const auto bank = xtCleanBank(source, project, &why);
    const auto cleaned = bank ? xtFwClean(*bank, xtCleanHeld(project), options, &why) : std::nullopt;
    if (!cleaned) {
        std::printf("clean files %s, %s: %s\n", name.c_str(), setting, why.c_str());
        return 1;
    }
    const XtCleanPlan plan = xtCleanPlanOf(project, *cleaned);
    FilesTally t;
    tallyPatchFiles(plan, *cleaned, t);
    tallyWaveFiles(source, plan, t);
    tallySystemFiles(source, project, plan, t);
    if (names) tallyNames(source, plan, t);
    std::printf("clean files %s, %s: %zu patch files (%d names, %d files unlike the plan's, %d too many or few), "
                "%zu wave files (%d names unlike the plan's), %zu .s00 files (%d unlike), %zu wave names (%d unlike "
                "the model's), %d failed; hash %016llx\n",
                name.c_str(), setting, plan.patches.size(), t.patchNames, t.patchBytes, t.patchCount,
                plan.waves.size(), t.waveNames, plan.system.size(), t.systemWrong,
                names ? std::size(kNameCases) : 0, t.recordNames, t.failed, static_cast<unsigned long long>(t.hash));
    return t.patchNames + t.patchBytes + t.patchCount + t.waveNames + t.systemWrong + t.recordNames + t.failed;
}

int checkProjectFiles(const std::string& name, const XtProjectSource& source) {
    const XtWithGaps gapped(source);
    return checkFiles(name, source, { true, true }, "keeping both", true)
           + checkFiles(name + " with every fifth patch out", gapped, { false, false }, "keeping neither", false);
}
} // namespace

int xtProjectCleanFilesCheck(const std::string& rom, const XtDiskImage& disk) {
    int wrong = checkProjectFiles("image Internal.prj", XtImageProject(disk));
    for (const auto& folder : xtProjectFoldersBeside(rom))
        wrong += checkProjectFiles(folder.filename().string(), XtProjectFolder(folder));
    return wrong;
}
#endif
