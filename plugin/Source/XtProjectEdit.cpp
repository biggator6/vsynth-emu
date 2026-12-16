// A project as the librarian edits it: its open, its files as a project's source, a file's removal and Undo
// (XtProjectEdit.h, v609; the edits that put files, XtProjectEditPut.cpp)
#include "XtProjectEdit.h"
#include "XtFiles.h"
#include <algorithm>
#include <cstdio>

namespace {
// [d-27, proposed] put before the name of a file the XT never loads, because another file holds its number, so that
// the file is kept and still has no number (xtSlotOfName gives none for it)
constexpr char kKeptMark = '_';

// The file `name` of `folder`, read whole
XtEditFile fileOf(const XtProjectSource& source, const std::string& folder, const std::string& name) {
    XtEditFile file;
    file.rest = name.substr(kXtSlotDigits);
    file.bytes = xtEditBytes(source.read(folder, name));
    return file;
}

// Each file of `files` the XT's load holds (`heldAt`) into its number's slot of `kind`'s column, the others kept as
// files it never loads
template <class Item, class HeldAt>
void openColumn(const XtProjectSource& source, const XtProject& project, const std::vector<Item>& files,
                HeldAt heldAt, XtEditKind kind, XtEditState& state) {
    const XtEditColumn& column = xtEditColumn(kind);
    for (const Item& item : files) {
        if (heldAt(project, item.slot) != &item) {
            const std::string folder = column.folder;
            state.kept.push_back({ folder, item.file, xtEditBytes(source.read(folder, item.file)), item.slot });
            continue;
        }
        (state.*column.files)[static_cast<size_t>(item.slot - 1)] = fileOf(source, column.folder, item.file);
    }
}
} // namespace

std::string xtEditFileName(int number, const XtEditFile& file) {
    char digits[8];
    std::snprintf(digits, sizeof digits, "%03d", number);
    return digits + file.rest;
}

std::shared_ptr<const std::vector<uint8_t>> xtEditBytes(std::vector<uint8_t> bytes) {
    return std::make_shared<const std::vector<uint8_t>>(std::move(bytes));
}

bool xtEditSameFile(const std::optional<XtEditFile>& a, const std::optional<XtEditFile>& b) {
    if (!a || !b) return !a && !b;
    return a->rest == b->rest && a->bytes == b->bytes;
}

std::optional<XtProjectEdit> XtProjectEdit::open(const XtProjectSource& source, std::string* why) {
    const XtProject project = xtProjectRead(source);
    if (const auto refused = xtProjectLoadRefused(project)) {
        xtfile::fail(why, ("the XT's load stops at Wave/" + *refused).c_str());
        return std::nullopt;
    }
    XtProjectEdit edit;
    XtEditState& s = edit.now;
    for (const XtEditColumn& column : kXtEditColumns) (s.*column.files).resize(static_cast<size_t>(column.count));
    openColumn(source, project, project.patches, xtProjectPatchAt, XtEditKind::patch, s);
    openColumn(source, project, project.waves, xtProjectWaveAt, XtEditKind::wave, s);
    for (auto& patch : s.patches)
        if (patch) patch->refs = xtPatchWaveRefs(xtPatchStoreOf(*patch->bytes));
    for (const XtEditColumn& column : kXtEditColumns)   // v613: each file its identity
        for (auto& file : s.*column.files)
            if (file) file->id = edit.newId();
    for (const std::string& other : project.others) {   // "Patch/name", "Wave/name"
        const size_t slash = other.find('/');
        const std::string folder = other.substr(0, slash), name = other.substr(slash + 1);
        s.kept.push_back({ folder, name, xtEditBytes(source.read(folder, name)), std::nullopt });
    }
    for (const XtProjectEntry& entry : source.list("")) {
        if (xtHiddenName(entry.name)) continue;
        s.kept.push_back({ "", entry.name, xtEditBytes(source.read("", entry.name)), std::nullopt });
    }
    return edit;
}

std::vector<XtProjectEntry> XtProjectEdit::list(const std::string& folder) const {
    std::vector<XtProjectEntry> out;
    for (const XtEditColumn& column : kXtEditColumns) {
        if (folder != column.folder) continue;
        const auto& files = now.*column.files;
        for (size_t at = 0; at < files.size(); ++at) {
            if (!files[at]) continue;
            out.push_back({ xtEditFileName(static_cast<int>(at) + 1, *files[at]), files[at]->bytes->size() });
        }
    }
    for (const XtEditKept& kept : now.kept)
        if (kept.folder == folder) out.push_back({ kept.name, kept.bytes->size() });
    return out;
}

std::vector<uint8_t> XtProjectEdit::read(const std::string& folder, const std::string& file) const {
    for (const XtEditColumn& column : kXtEditColumns) {
        const auto number = xtSlotOfName(file);
        if (folder != column.folder || !number) continue;
        const XtEditFile* held = at(column.kind, *number);
        if (held && xtEditFileName(*number, *held) == file) return *held->bytes;
    }
    const auto kept = std::ranges::find_if(now.kept, [&](const XtEditKept& k) {
        return k.folder == folder && k.name == file;
    });
    return kept != now.kept.end() ? *kept->bytes : std::vector<uint8_t> {};
}

const XtEditFile* XtProjectEdit::at(XtEditKind kind, int number) const {
    const XtEditColumn& column = xtEditColumn(kind);
    if (number < 1 || number > column.count) return nullptr;
    const auto& file = (now.*column.files)[static_cast<size_t>(number - 1)];
    return file ? &*file : nullptr;
}

bool XtProjectEdit::remove(XtEditKind kind, int number, std::string* why) {
    if (!at(kind, number)) {
        xtfile::fail(why, "no file at that number");
        return false;
    }
    XtEditState next = now;
    (next.*xtEditColumn(kind).files)[static_cast<size_t>(number - 1)].reset();
    commit(std::move(next));
    return true;
}

void XtProjectEdit::commit(XtEditState next) {
    for (XtEditKept& kept : next.kept) {
        if (!kept.shadows) continue;
        const auto column = std::ranges::find(kXtEditColumns, kept.folder, &XtEditColumn::folder);
        const auto at = static_cast<size_t>(*kept.shadows - 1);
        if (xtEditSameFile((now.*column->files)[at], (next.*column->files)[at])) continue;
        kept.name.insert(kept.name.begin(), kKeptMark);
        kept.shadows.reset();
    }
    before.push_back(std::move(now));
    now = std::move(next);
}

bool XtProjectEdit::undo() {
    if (before.empty()) return false;
    now = std::move(before.back());
    before.pop_back();
    return true;
}
