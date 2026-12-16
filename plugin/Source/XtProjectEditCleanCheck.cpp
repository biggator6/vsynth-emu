// xt_files' clean edits (XtProjectEditCheck.h, v613, XT_FILES_MAIN): Clean Project as the librarian's model makes it
// (XtProjectEdit::clean, the LIBRARY page's Clean…), against what the XT does: rom.2's clean (xtFwClean) on the bank the
// project's load leaves, then rom.2's save run on what the clean leaves (XtFwSave.h), as v607's clean files lines run it:
//   - the patches: each file the save writes, its name and bytes, against the model's patch files in number order;
//   - the waves: each kept wave loaded alone at its new number and saved: the name the XT writes against the model's
//     file there, whose bytes are its file's as they were; and the model holds no other;
//   - the files kept as they are: the project's .s00 files, the clean's plan keeping them (v607), and no other;
//   - each kept file's identity, the one it had at the number it came from;
// then the cleaned model saved and loaded by rom.2's project load, and undone to the project as opened.
#ifdef XT_FILES_MAIN
#include "XtProjectEditCheck.h"
#include "XtProjectCheck.h"
#include "XtProjectClean.h"
#include "XtProjectLoadCompare.h"
#include "XtFiles.h"
#include "XtFwSave.h"
#include <cstdio>
#include <cstdlib>

namespace {
struct CleanEditTally : XtCheckTally {
    int patchNames = 0, patchBytes = 0, patchCount = 0, waveNames = 0, waveBytes = 0, waveCount = 0, kept = 0;
    int ids = 0, refs = 0;
    int sum() const {
        return patchNames + patchBytes + patchCount + waveNames + waveBytes + waveCount + kept + ids + refs;
    }
};

// The model's patch files against rom.2's save after its clean, in number order; each kept patch's identity
void patchesAgainstSave(const XtProjectEdit& model, const XtProjectEdit& opened, const XtCleanPlan& plan,
                        const std::vector<XtFwSavedFile>& saved, CleanEditTally& t) {
    const std::vector<int> held = xtEditHeld(model, XtEditKind::patch);
    t.patchCount = std::abs(static_cast<int>(held.size()) - static_cast<int>(saved.size()));
    for (size_t k = 0; k < std::min(held.size(), saved.size()); ++k) {
        const XtEditFile& m = *model.at(XtEditKind::patch, held[k]);
        t.patchNames += xtEditFileName(held[k], m) != saved[k].name;
        t.patchBytes += *m.bytes != saved[k].bytes;
        t.refs += m.refs != xtPatchWaveRefs(xtPatchStoreOf(saved[k].bytes));   // the waves later edits follow
        t.named(saved[k].name);
    }
    for (const XtCleanPatch& p : plan.patches) {
        const XtEditFile *m = model.at(XtEditKind::patch, p.to), *was = opened.at(XtEditKind::patch, p.from);
        t.ids += m == nullptr || was == nullptr || m->id != was->id;
    }
}

// Each kept wave saved by rom.2 at its new number, the name it writes against the model's file there; its bytes and
// identity
void wavesAgainstSave(const XtProjectSource& source, const XtProjectEdit& model, const XtProjectEdit& opened,
                      const XtCleanPlan& plan, CleanEditTally& t) {
    t.waveCount = std::abs(static_cast<int>(xtEditHeld(model, XtEditKind::wave).size())
                           - static_cast<int>(plan.waves.size()));
    for (const XtCleanWave& w : plan.waves) {
        const std::vector<uint8_t> bytes = source.read("Wave", w.file);
        std::string why;
        const auto saved = xtFwSaveWave(bytes, w.file, w.to, &why);
        const XtEditFile *m = model.at(XtEditKind::wave, w.to), *was = opened.at(XtEditKind::wave, w.from);
        if (!saved) t.failure("wave", w.file, why);
        t.waveNames += m == nullptr || !saved || xtEditFileName(w.to, *m) != *saved;
        t.waveBytes += m == nullptr || *m->bytes != bytes;
        t.ids += m == nullptr || was == nullptr || m->id != was->id;
        if (saved) t.named(*saved);
    }
}

// The files the model keeps as they are: the project's .s00 files, none other
void keptAgainstSystem(const XtProjectEdit& model, const XtProject& project, CleanEditTally& t) {
    const auto& kept = model.state().kept;
    for (const XtEditKept& k : kept)
        t.kept += !k.folder.empty() || std::ranges::find(project.system, k.name) == project.system.end();
    t.kept += std::abs(static_cast<int>(kept.size()) - static_cast<int>(project.system.size()));
}

// One clean: rom.2's and its save's, the model's against them, the model saved and loaded, then undone
int checkCleanEdit(const std::string& name, const XtProjectSource& source, const XtCleanOptions& options,
                   const char* setting) {
    std::string why;
    const auto opened = XtProjectEdit::open(source, &why);
    const XtProject project = xtProjectRead(source);
    const auto bank = opened ? xtCleanBank(source, project, &why) : std::nullopt;
    const auto cleaned = bank ? xtFwClean(*bank, xtCleanHeld(project), options, &why) : std::nullopt;
    const auto saved = cleaned ? xtFwSavePatches(cleaned->stores, &why) : std::nullopt;
    std::optional<XtProjectEdit> model = opened;
    if (!saved || !model->clean(options, &why)) {
        std::printf("clean edit %s, %s: %s\n", name.c_str(), setting, why.c_str());
        return 1;
    }
    const XtCleanPlan plan = xtCleanPlanOf(project, *cleaned);
    CleanEditTally t;
    patchesAgainstSave(*model, *opened, plan, *saved, t);
    wavesAgainstSave(source, *model, *opened, plan, t);
    keptAgainstSystem(*model, project, t);
    const XtTempFolder temp;
    const auto folder = temp.path() / "Cleaned.prj";
    const auto loaded = temp.path().empty() ? std::nullopt : xtEditSavedAndLoaded(*model, folder, &why);
    const XtProjectFolder written(folder);
    const XtLoadCompare load = loaded && !loaded->refusal ? xtCompareLoad(written, xtProjectRead(written), *loaded)
                                                          : XtLoadCompare {};
    const int unloaded = !loaded || loaded->refusal != 0;
    model->undo();
    const int undone = xtEditListingsUnlike(*model, *opened);
    std::printf("clean edit %s, %s: %zu patch files (%d names, %d files unlike rom.2's save after its clean, %d too "
                "many or few, %d whose waves aren't their files'), %zu wave files (%d names unlike its save, %d not "
                "their files' bytes, %d too many or few), %d kept files not the .s00 files, %d identities not "
                "followed; saved, rom.2's load %zu patch files and %zu wave files (%d refused; unlike the model %d "
                "patch names, %d patch files, %d patches alone, %d wave names, %d waves alone, %d failed); undone, %d "
                "unlike the project as opened; %d failed; hash %016llx\n",
                name.c_str(), setting, saved->size(), t.patchNames, t.patchBytes, t.patchCount, t.refs,
                plan.waves.size(), t.waveNames, t.waveBytes, t.waveCount, t.kept, t.ids,
                loaded ? loaded->patches.size() : 0,
                loaded ? loaded->waves.size() : 0, unloaded, load.patchNames, load.patchBytes, load.patchAlone,
                load.waveNames, load.waveAlone, load.failed, undone, t.failed, static_cast<unsigned long long>(t.hash));
    return t.sum() + t.failed + unloaded + load.wrong() + undone;
}

int checkProjectCleanEdits(const std::string& name, const XtProjectSource& source) {
    const XtLeavingOut gapped = xtWithGaps(source);
    return checkCleanEdit(name, source, { true, true }, "keeping both")
           + checkCleanEdit(name + " with every fifth patch out", gapped, { false, false }, "keeping neither");
}
} // namespace

int xtProjectEditCleanCheck(const std::string& rom, const XtDiskImage& disk) {
    int wrong = checkProjectCleanEdits("image Internal.prj", XtImageProject(disk));
    for (const auto& folder : xtProjectFoldersBeside(rom))
        wrong += checkProjectCleanEdits(folder.filename().string(), XtProjectFolder(folder));
    return wrong;
}
#endif
