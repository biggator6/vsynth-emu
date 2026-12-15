// xt_files' projects loaded by rom.2 (v608, XT_FILES_MAIN; its main is XtFilesCheck.cpp's): each check project loaded
// by rom.2's own project load in the interpreter (XtFwLoad.h; HARDWARE_FIRMWARE.md {#project-load}), what the XT then
// holds, as its save writes it, against the model's read of the same files:
//   - each patch file, by its number: its name, the name the load gives the patch (xtLoadedName) as the save
//     names it (xtSavedFileName), and its bytes, the model's store with that name set (xtFwPatchSet) as rom.2's writer
//     writes it (xtFwPatchFile);
//   - each wave file, by its number: the model's wave there (xtProjectWaveAt), its record's name as the save names it.
// A number one of them holds and the other doesn't is counted apart.
#ifdef XT_FILES_MAIN
#include "XtFwLoad.h"
#include "XtFwPatchFile.h"
#include "XtProjectCheck.h"
#include "XtProjectClean.h"
#include "XtProjectRenamed.h"
#include <cstdio>
#include <map>
#include <set>

namespace {
constexpr int kShown = XtCheckTally::kShown;
// [FW] the patch name's IDs, a character each, spaces past its end (0x89483310 sets a loaded patch's so)
constexpr int kNameFirst = 0x103, kNameChars = 12;

// What one load's line counts
struct LoadTally : XtCheckTally {
    int patchNames = 0, patchBytes = 0, patchAlone = 0, waveNames = 0, waveAlone = 0;
};

// A patch's name as the values that set it
std::vector<XtPatchSet> nameSets(const std::string& name) {
    std::vector<XtPatchSet> sets;
    for (int k = 0; k < kNameChars; ++k) {
        const auto at = static_cast<size_t>(k);
        sets.push_back({ kNameFirst + k, at < name.size() ? static_cast<signed char>(name[at]) : ' ' });
    }
    return sets;
}

// The numbers in `numbers` that `held` lacks, and those `held` has past them
const std::string& savedName(const std::string& file) { return file; }
const std::string& savedName(const XtFwSavedFile* file) { return file->name; }

// How many numbers one of the model (`numbers`) and the XT (`held`, each with its saved file) holds and the other
// doesn't, the first few shown
template <typename T> int alone(const char* what, const std::set<int>& numbers, const std::map<int, T>& held) {
    int n = 0;
    for (const int k : numbers)
        if (!held.contains(k) && n++ < kShown) std::printf("  %s %03d: the model's alone\n", what, k);
    for (const auto& [k, file] : held)
        if (!numbers.contains(k) && n++ < kShown)
            std::printf("  %s %03d: the XT's alone, saved as %s\n", what, k, savedName(file).c_str());
    return n;
}

void tallyLoadedPatches(const XtProjectSource& source, const XtProject& project, const XtFwLoaded& loaded,
                        LoadTally& t) {
    std::map<int, const XtFwSavedFile*> saved;
    for (const XtFwSavedFile& f : loaded.patches) saved[xtSlotOfName(f.name).value_or(0)] = &f;
    std::set<int> numbers;
    for (int n = 1; n <= kXtProjectPatches; ++n) {
        const XtProjectPatch* p = xtProjectPatchAt(project, n);
        if (!p) continue;
        numbers.insert(n);
        const std::string name = xtLoadedName(p->file), file = xtSavedFileName(n, name, "p00");
        t.named(file);
        std::string why;
        auto store = xtProjectStoreAt(source, project, n, &why);
        std::vector<uint8_t> bytes;
        if (!store || !xtFwPatchSet(*store, nameSets(name), &why) || !xtFwPatchFile(*store, bytes, &why)) {
            t.failure("patch", p->file, why);
            continue;
        }
        const auto at = saved.find(n);
        if (at == saved.end()) continue;
        if (at->second->name != file && t.patchNames++ < kShown)
            std::printf("  patch %s: the XT's %s, the model's %s\n", p->file.c_str(), at->second->name.c_str(),
                        file.c_str());
        t.patchBytes += at->second->bytes != bytes;
    }
    t.patchAlone = alone("patch", numbers, saved);
}

void tallyLoadedWaves(const XtProject& project, const XtFwLoaded& loaded, LoadTally& t) {
    std::map<int, std::string> saved;
    for (const std::string& f : loaded.waves) saved[xtSlotOfName(f).value_or(0)] = f;
    std::set<int> numbers;
    for (int n = 1; n <= kXtProjectWaves; ++n) {
        const XtProjectWave* w = xtProjectWaveAt(project, n);
        if (!w) continue;
        numbers.insert(n);
        const std::string file = xtSavedFileName(n, w->record, w->kind == XtWaveKind::link ? "w00" : "wav");
        t.named(file);
        const auto at = saved.find(n);
        if (at != saved.end() && at->second != file && t.waveNames++ < kShown)
            std::printf("  wave %s: the XT's %s, the model's %s\n", w->file.c_str(), at->second.c_str(), file.c_str());
    }
    t.waveAlone = alone("wave", numbers, saved);
}

// Where the XT's load stopped against where the model says it stops, a line; 1 if they differ
int checkRefusal(const std::string& name, const XtFwLoaded& loaded, const std::optional<std::string>& refused) {
    const std::string modelAt = refused ? "Wave\\" + *refused : "nowhere";
    const std::string at = loaded.refusal ? loaded.refusedAt : "nowhere";
    if (at == modelAt) {
        std::printf("project load %s: refused at %s (%d), as the model says\n", name.c_str(), at.c_str(),
                    loaded.refusal);
        return 0;
    }
    std::printf("project load %s: the XT's load stops at %s (%d), the model's at %s\n", name.c_str(), at.c_str(),
                loaded.refusal, modelAt.c_str());
    return 1;
}

int checkLoad(const std::string& name, const XtProjectSource& source) {
    const XtProject project = xtProjectRead(source);
    std::string why;
    const auto empty = xtEmptyBankStore(&why);
    const auto loaded = empty ? xtFwLoadProject(source, *empty, &why) : std::nullopt;
    if (!loaded) {
        std::printf("project load %s: %s\n", name.c_str(), why.c_str());
        return 1;
    }
    // A project the XT refuses, then as it would be without its empty waves, so that the rest of it is checked
    if (const auto refused = xtProjectLoadRefused(project); loaded->refusal || refused) {
        const XtLeavingOut withoutEmpty(source, "Wave", [](const XtProjectEntry& e) { return e.bytes == 0; });
        return checkRefusal(name, *loaded, refused) + checkLoad(name + " without its empty files", withoutEmpty);
    }
    LoadTally t;
    tallyLoadedPatches(source, project, *loaded, t);
    tallyLoadedWaves(project, *loaded, t);
    std::printf("project load %s: %zu patch files (%d names, %d files unlike the model's, %d numbers held by one "
                "alone), %zu wave files (%d names unlike the model's, %d numbers held by one alone), %d failed; hash "
                "%016llx\n",
                name.c_str(), loaded->patches.size(), t.patchNames, t.patchBytes, t.patchAlone, loaded->waves.size(),
                t.waveNames, t.waveAlone, t.failed, static_cast<unsigned long long>(t.hash));
    return t.patchNames + t.patchBytes + t.patchAlone + t.waveNames + t.waveAlone + t.failed;
}
} // namespace

// Each project as it is, and renamed (XtProjectRenamed): the image's taking the first project beside the ROM's wave
// 9, each of those the image's
int xtProjectLoadCheck(const std::string& rom, const XtDiskImage& disk) {
    const XtImageProject image(disk);
    std::vector<XtProjectFolder> beside;
    for (const auto& folder : xtProjectFoldersBeside(rom)) beside.emplace_back(folder);
    const XtProjectSource* other = beside.empty() ? nullptr : &beside.front();
    int wrong = checkLoad("image Internal.prj", image)
                + checkLoad("image Internal.prj renamed", XtProjectRenamed(image, other));
    for (const auto& folder : xtProjectFoldersBeside(rom)) {
        const XtProjectFolder source(folder);
        const std::string name = folder.filename().string();
        wrong += checkLoad(name, source) + checkLoad(name + " renamed", XtProjectRenamed(source, &image));
    }
    return wrong;
}
#endif
