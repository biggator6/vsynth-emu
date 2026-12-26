// A project as the librarian edits it: the edits that put a file at a number, this project's or another's, and a
// rename (XtProjectEdit.h, v609)
#include "XtProjectEdit.h"
#include "XtFiles.h"
#include "XtFwPatchFile.h"
#include "XtPatchCategory.h"
#include "XtProjectImport.h"
#include <filesystem>
#include <string_view>

using xtfile::fail;

namespace {
using Column = std::vector<std::optional<XtEditFile>>;
// [PUB] the characters a FAT drive's long names (the XT's card) refuse, besides those below a space
constexpr std::string_view kNotInAFileName = "\\/:*?\"<>|";
constexpr char kFirstShown = ' ', kLastShown = '~';
// [FW] a link's extension: the links' walk (0x89496c40) takes it, and a link's record is named by its link (v607)
constexpr std::string_view kLinkExtension = ".w00";

// A column's file at a number, as the column holds it (none for an empty number)
std::optional<XtEditFile>& columnFileAt(Column& column, int number) {
    return column[static_cast<size_t>(number - 1)];
}

// The files of `column` from `to` up to the first empty number past it moved up one, each old number to its new:
// none for no empty number
std::optional<std::map<int, int>> makeRoom(Column& column, int to) {
    std::map<int, int> moved;
    int empty = to;
    while (empty <= static_cast<int>(column.size()) && columnFileAt(column, empty)) ++empty;
    if (empty > static_cast<int>(column.size())) return std::nullopt;
    for (int n = empty; n > to; --n) {
        columnFileAt(column, n) = std::move(columnFileAt(column, n - 1));
        moved[n - 1] = n;
    }
    columnFileAt(column, to).reset();
    return moved;
}

// A patch's file with `values` set by rom.2's setter and written by its writer, its references read again
bool rewrite(XtEditFile& patch, const std::vector<XtPatchSet>& values, std::string* why) {
    std::vector<uint8_t> store = xtPatchStoreOf(*patch.bytes), bytes;
    if (store.empty()) return fail(why, "a file that isn't a patch");
    if (!xtFwPatchRewrite(store, values, bytes, why)) return false;
    patch.refs = xtPatchWaveRefs(store);
    patch.bytes = xtEditBytes(std::move(bytes));
    patch.rewritten = true;
    return true;
}

// Every patch that plays a wave of `moved` given its new number, all at once (so a wave moved up one and the wave
// moved into its old number stay apart)
bool renumber(Column& patches, const std::map<int, int>& moved, std::string* why) {
    for (auto& patch : patches) {
        if (!patch) continue;
        std::vector<XtPatchSet> values;
        for (const XtWaveRef& ref : patch->refs)
            if (const auto to = moved.find(ref.wave); to != moved.end())
                values.push_back({ xtOscId(ref.osc, kXtOscWaveAt), to->second, ref.zone });
        if (!values.empty() && !rewrite(*patch, values, why)) return false;
    }
    return true;
}

bool sayable(const std::string& name) {
    return std::ranges::all_of(name, xtEditSayable);
}

bool aLink(const std::string& rest) {
    return xtCaselessSame(std::filesystem::path(rest).extension().string(), std::string(kLinkExtension));
}
} // namespace

bool xtEditSayable(char c) {
    return c >= kFirstShown && c <= kLastShown && kNotInAFileName.find(c) == std::string_view::npos;
}

bool XtProjectEdit::land(XtEditState next, XtEditKind kind, XtEditLanding landing, std::string* why,
                         std::map<int, int>* moved) {
    Column& column = next.*xtEditColumn(kind).files;
    const int to = landing.to;
    if (to < 1 || to > static_cast<int>(column.size())) return fail(why, "a number past the column");
    if (landing.place == XtEditPlace::before && columnFileAt(column, to)) {
        auto room = makeRoom(column, to);
        if (!room) return fail(why, "no empty number to move the files up into");
        landing.moved.merge(*room);
    }
    columnFileAt(column, to) = std::move(landing.file);
    if (kind == XtEditKind::wave && !renumber(next.patches, landing.moved, why)) return false;
    if (moved) *moved = landing.moved;
    commit(std::move(next));
    return true;
}

bool XtProjectEdit::put(XtEditKind kind, int from, int to, XtEditPlace place, bool move, std::string* why) {
    return putTracked({ kind, from, to, place, move }, nullptr, why);
}

bool XtProjectEdit::putTracked(const Put& p, std::map<int, int>* moved, std::string* why) {
    const XtEditFile* file = at(p.kind, p.from);
    if (!file) return fail(why, "no file at that number");
    XtEditLanding landing { *file, p.to, p.place, {} };
    XtEditState next = now;
    if (p.move) {
        columnFileAt(next.*xtEditColumn(p.kind).files, p.from).reset();
        landing.moved[p.from] = p.to;
    } else {
        landing.file.id = newId();   // v613: a copy is a file of its own
    }
    return land(std::move(next), p.kind, std::move(landing), why, moved);
}

bool XtProjectEdit::exchange(XtEditKind kind, int first, int second, std::string* why) {
    const int count = xtEditColumn(kind).count;
    if (std::min(first, second) < 1 || std::max(first, second) > count) return fail(why, "a number past the column");
    if (first == second) return fail(why, "one number, not two");
    if (!at(kind, first) && !at(kind, second)) return fail(why, "no file at either number");
    std::map<int, int> moved;
    if (at(kind, first)) moved[first] = second;
    if (at(kind, second)) moved[second] = first;
    XtEditState next = now;
    Column& column = next.*xtEditColumn(kind).files;
    std::swap(columnFileAt(column, first), columnFileAt(column, second));
    if (kind == XtEditKind::wave && !renumber(next.patches, moved, why)) return false;
    commit(std::move(next));
    return true;
}

bool XtProjectEdit::bring(const XtProjectEdit& other, XtEditKind kind, int from, int to, XtEditPlace place,
                          std::string* why) {
    const XtEditFile* file = other.at(kind, from);
    if (!file) return fail(why, "no file at that number");
    if (kind == XtEditKind::wave) {
        XtEditFile wave = *file;
        wave.id = newId();   // v613: the other project's ids aren't this one's
        return land(now, kind, { std::move(wave), to, place, {} }, why);
    }
    // The import numbers the patch's waves in this project as it is, less the patch `to` would lose, so that a full
    // project takes a patch over one of its own
    XtProject here = xtProjectRead(*this);
    if (place == XtEditPlace::over) std::erase_if(here.patches, [to](const XtProjectPatch& p) { return p.slot == to; });
    const auto plan = xtProjectImport(other, xtProjectRead(other), { from }, here, why);
    if (!plan) return false;
    if (plan->room != XtImportRoom::fits) return fail(why, "too few free numbers for the patch's waves");
    if (plan->patches.empty()) return fail(why, "the patch's store says an empty number");
    XtEditState next = now;
    for (const XtImportWave& wave : plan->waves) {
        const XtEditFile* theirs = other.at(XtEditKind::wave, wave.from);
        if (!theirs) continue;   // a number with none: the patch points at an empty one, as the import leaves it
        auto& slot = columnFileAt(next.waves, wave.to);
        if (slot) return fail(why, "the import numbered a wave at a number taken");
        XtEditFile arrived { wave.newFile.substr(kXtSlotDigits), theirs->bytes, {}, false, newId() };
        slot = std::move(arrived);
    }
    const XtImportPatch& patch = plan->patches.front();
    XtEditFile brought { patch.newFile.substr(kXtSlotDigits), xtEditBytes(patch.bytes), {}, true, newId() };
    brought.refs = xtPatchWaveRefs(xtPatchStoreOf(patch.bytes));
    return land(std::move(next), kind, { std::move(brought), to, place, {} }, why);
}

bool XtProjectEdit::categorize(const std::vector<int>& numbers, int category, std::string* why) {
    if (category < 0 || category >= kXtPatchCategories) return fail(why, "not a category");
    XtEditState next = now;
    bool changed = false;
    for (const int number : numbers) {
        if (!at(XtEditKind::patch, number)) return fail(why, "no patch at that number");
        XtEditFile& patch = *columnFileAt(next.patches, number);
        if (xtPatchCategoryOfFile(patch.bytes->data(), patch.bytes->size()) == category) continue;
        if (!rewrite(patch, xtPatchCategorySets(category), why)) return false;
        changed = true;
    }
    if (changed) commit(std::move(next));
    return true;
}

bool XtProjectEdit::rename(XtEditKind kind, int number, const std::string& name, std::string* why) {
    const XtEditFile* file = at(kind, number);
    if (!file) return fail(why, "no file at that number");
    if (!sayable(name)) return fail(why, "a character a file name can't hold");
    if (kind == XtEditKind::wave && aLink(file->rest)) return fail(why, "a link is named by its link");
    const std::string extension = std::filesystem::path(file->rest).extension().string();
    const std::string newName = xtSavedFileName(number, name, extension.empty() ? "" : extension.substr(1));
    if (xtLoadedName(newName) != name) return fail(why, "a name the XT's load wouldn't give back from its file");
    XtEditFile renamed = *file;
    renamed.rest = newName.substr(kXtSlotDigits);
    if (kind == XtEditKind::patch) {
        if (!rewrite(renamed, xtPatchNameSets(name), why)) return false;
        if (xtPatchName(renamed.bytes->data(), renamed.bytes->size()) != name)
            return fail(why, "a name the patch's store doesn't hold");
    }
    XtEditState next = now;
    columnFileAt(next.*xtEditColumn(kind).files, number) = std::move(renamed);
    commit(std::move(next));
    return true;
}
