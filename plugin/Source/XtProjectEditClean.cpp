// A project as the librarian edits it: Clean Project as one edit (XtProjectEdit.h, v613; the LIBRARY page's Clean…)
#include "XtFiles.h"
#include "XtFwPatchFile.h"
#include "XtProjectClean.h"
#include "XtProjectEdit.h"
#include <algorithm>

using xtfile::fail;

namespace {
// The file the plan keeps from `was` (the model's at the number it comes from) under `newFile`: its bytes and identity
std::optional<XtEditFile> keptAs(const XtEditFile* was, const std::string& newFile) {
    if (was == nullptr) return std::nullopt;
    XtEditFile kept = *was;
    kept.rest = newFile.substr(kXtSlotDigits);
    return kept;
}
} // namespace

bool XtProjectEdit::clean(const XtCleanOptions& options, std::string* why) {
    const XtProject project = xtProjectRead(*this);
    const auto plan = xtProjectClean(*this, project, options, why);
    if (!plan) return false;
    XtEditState next;
    for (const XtEditColumn& column : kXtEditColumns) (next.*column.files).resize(static_cast<size_t>(column.count));
    for (const XtCleanWave& w : plan->waves) {
        auto wave = keptAs(at(XtEditKind::wave, w.from), w.newFile);
        if (!wave) return fail(why, "the clean kept a wave the model hasn't");
        next.waves[static_cast<size_t>(w.to - 1)] = std::move(wave);
    }
    for (const XtCleanPatch& p : plan->patches) {
        auto patch = keptAs(at(XtEditKind::patch, p.from), p.newFile);
        std::vector<uint8_t> file;
        if (!patch) return fail(why, "the clean kept a patch the model hasn't");
        if (!xtFwPatchFile(p.store, file, why)) return false;
        patch->bytes = xtEditBytes(std::move(file));
        patch->refs = xtPatchWaveRefs(p.store);
        patch->rewritten = true;
        next.patches[static_cast<size_t>(p.to - 1)] = std::move(patch);
    }
    for (const XtEditKept& kept : now.kept)
        if (kept.folder.empty() && std::ranges::find(plan->system, kept.name) != plan->system.end())
            next.kept.push_back(kept);
    commit(std::move(next));
    return true;
}
