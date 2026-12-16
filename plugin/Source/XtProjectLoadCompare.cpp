// A project's load by rom.2 against the model: see XtProjectLoadCompare.h (v608, moved in v609).
#ifdef XT_FILES_MAIN
#include "XtProjectLoadCompare.h"
#include "XtFwPatchFile.h"
#include <cstdio>
#include <map>
#include <set>

namespace {
constexpr int kShown = XtCheckTally::kShown;
// [FW] A patch's state: its store's first byte (0x894808e0), 0 for one loaded (0x894800d0)
constexpr size_t kXtPatchStateAt = 0;
constexpr uint8_t kXtPatchLoadedState = 0;

// The name a number's file is saved by, for the line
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
                        XtLoadCompare& t) {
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
        // [FW] The load sets each patch it loads to state 0 (0x894800d0; {#project-load}); a file written at state 1,
        // as Clean Project leaves a patch it moved and the save writes it ({#clean-project}), loads at 0 (v613)
        if (store && !store->empty()) (*store)[kXtPatchStateAt] = kXtPatchLoadedState;
        std::vector<uint8_t> bytes;
        if (!store || !xtFwPatchRewrite(*store, xtPatchNameSets(name), bytes, &why)) {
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

void tallyLoadedWaves(const XtProject& project, const XtFwLoaded& loaded, XtLoadCompare& t) {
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
} // namespace

XtLoadCompare xtCompareLoad(const XtProjectSource& source, const XtProject& project, const XtFwLoaded& loaded) {
    XtLoadCompare t;
    tallyLoadedPatches(source, project, loaded, t);
    tallyLoadedWaves(project, loaded, t);
    return t;
}
#endif
