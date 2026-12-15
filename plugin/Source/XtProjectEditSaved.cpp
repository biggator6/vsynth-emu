// What a sequence of project edits left, saved and loaded by rom.2 (XtProjectEditCheck.h, v609, XT_FILES_MAIN)
#ifdef XT_FILES_MAIN
#include "XtProjectEditCheck.h"
#include "XtFwLoad.h"
#include "XtProjectCheck.h"
#include "XtProjectClean.h"
#include "XtProjectLoadCompare.h"
#include "XtProjectSave.h"
#include <cstdio>
#include <map>

namespace fs = std::filesystem;

namespace {
constexpr char kSavedName[] = "Edited.prj", kBeforeName[] = "Edited.prj.before";

// How many files two projects' sources list and the other doesn't, or hold otherwise, folder by folder
int listingsUnlike(const XtProjectSource& a, const XtProjectSource& b) {
    int unlike = 0;
    for (const char* folder : { "", "Patch", "Wave" }) {
        std::map<std::string, bool> names;   // each of a's, whether b lists it
        for (const XtProjectEntry& e : a.list(folder)) names[e.name] = false;
        for (const XtProjectEntry& e : b.list(folder)) {
            const auto at = names.find(e.name);
            if (at == names.end()) {
                ++unlike;
                continue;
            }
            at->second = true;
            unlike += a.read(folder, e.name) != b.read(folder, e.name);
        }
        for (const auto& [name, listed] : names) unlike += !listed;
    }
    return unlike;
}

// `model` saved as a new project in `temp`, then loaded by rom.2: the load, none (and why) if it fails
std::optional<XtFwLoaded> savedAndLoaded(const XtProjectEdit& model, const fs::path& folder, std::string* why) {
    if (!xtProjectSaveAs(model, folder, why)) return std::nullopt;
    const auto empty = xtEmptyBankStore(why);
    return empty ? xtFwLoadProject(XtProjectFolder(folder), *empty, why) : std::nullopt;
}
} // namespace

int xtEditSavedCheck(const std::string& line, XtProjectEdit& model, const XtEditOracle& oracle,
                     const XtProjectEdit& opened) {
    int checked = 0;
    const int bodies = oracle.bodies(model, checked);
    const XtTempFolder temp;
    const fs::path folder = temp.path() / kSavedName;
    std::string why = "no temporary folder";
    const auto loaded = temp.path().empty() ? std::nullopt : savedAndLoaded(model, folder, &why);
    if (!loaded) {
        std::printf("project edits %s saved: %s\n", line.c_str(), why.c_str());
        return 1;
    }
    const XtProjectFolder saved(folder);
    const XtLoadCompare load = loaded->refusal ? XtLoadCompare {} : xtCompareLoad(saved, xtProjectRead(saved), *loaded);
    const int asSaved = listingsUnlike(saved, model);
    const auto again = XtProjectEdit::open(saved);
    const int reopened = again ? listingsUnlike(*again, model) : 1;
    const bool over = xtProjectSave(model, folder, &why);
    const int savedOver = over ? listingsUnlike(saved, model) : 1;
    const int before = over ? listingsUnlike(XtProjectFolder(temp.path() / kBeforeName), model) : 1;
    while (model.undo()) {
    }
    const int undone = listingsUnlike(model, opened);
    std::printf("project edits %s saved: %d of %d rewritten patches' stores unlike their opened ones; "
                "rom.2's load %zu patch files and %zu wave files (refused %d, %d unlike the model), hash %016llx; "
                "files unlike the model's %d as saved, %d opened again, %d saved over (%d the folder kept before); "
                "every edit undone, %d unlike the project as opened\n",
                line.c_str(), bodies, checked, loaded->patches.size(), loaded->waves.size(), loaded->refusal,
                load.wrong(), static_cast<unsigned long long>(load.hash), asSaved, reopened, savedOver, before,
                undone);
    return bodies + (loaded->refusal != 0) + load.wrong() + asSaved + reopened + savedOver + before + undone;
}
#endif
