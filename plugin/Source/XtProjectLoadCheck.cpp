// xt_files' projects loaded by rom.2 (v608, XT_FILES_MAIN; its main is XtFilesCheck.cpp's): each check project loaded
// by rom.2's own project load in the interpreter (XtFwLoad.h; HARDWARE_FIRMWARE.md {#project-load}), what the XT then
// holds, as its save writes it, against the model's read of the same files (xtCompareLoad, XtProjectLoadCompare.h).
#ifdef XT_FILES_MAIN
#include "XtFwLoad.h"
#include "XtProjectCheck.h"
#include "XtProjectClean.h"
#include "XtProjectLoadCompare.h"
#include "XtProjectRenamed.h"
#include <cstdio>

namespace {
// The numbers whose wave the model reads otherwise with a refused project's empty files than without them (v609):
// without them the XT loads it, and xtCompareLoad holds the model to what it holds, so at each number it holds a wave
// the model must read the same file with them there (xtProjectWaveAt: the first that doesn't end the load).  Only a
// project the XT refuses has an empty file first at a number.
int readOtherwise(const XtProject& with, const XtProject& without) {
    int otherwise = 0;
    for (const XtProjectWave& w : without.waves) {
        if (xtProjectWaveAt(without, w.slot) != &w) continue;   // each number once, by the file it holds
        const XtProjectWave* read = xtProjectWaveAt(with, w.slot);
        otherwise += !read || read->file != w.file;
    }
    return otherwise;
}

// Where the XT's load stopped against where the model says it stops, and the numbers the model reads otherwise than
// without the empty files, a line; 1 if either is off
int checkRefusal(const std::string& name, const XtFwLoaded& loaded, const std::optional<std::string>& refused,
                 int otherwise) {
    const std::string modelAt = refused ? "Wave\\" + *refused : "nowhere";
    const std::string at = loaded.refusal ? loaded.refusedAt : "nowhere";
    if (at == modelAt) {
        std::printf("project load %s: refused at %s (%d), as the model says; %d numbers whose wave the model reads "
                    "otherwise than without its empty files\n", name.c_str(), at.c_str(), loaded.refusal, otherwise);
        return otherwise != 0;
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
        const int otherwise = readOtherwise(project, xtProjectRead(withoutEmpty));
        return checkRefusal(name, *loaded, refused, otherwise)
               + checkLoad(name + " without its empty files", withoutEmpty);
    }
    const XtLoadCompare t = xtCompareLoad(source, project, *loaded);
    std::printf("project load %s: %zu patch files (%d names, %d files unlike the model's, %d numbers held by one "
                "alone), %zu wave files (%d names unlike the model's, %d numbers held by one alone), %d failed; hash "
                "%016llx\n",
                name.c_str(), loaded->patches.size(), t.patchNames, t.patchBytes, t.patchAlone, loaded->waves.size(),
                t.waveNames, t.waveAlone, t.failed, static_cast<unsigned long long>(t.hash));
    return t.wrong();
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
