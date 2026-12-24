// xt_files' project edits (v609, XT_FILES_MAIN; its main is XtFilesCheck.cpp's; research/LIBRARIAN_PLAN.md d-18):
// seeded random edits of the librarian's model (XtProjectEdit) on the disk image's Internal.prj, on it renamed
// (XtProjectRenamed: files the XT never loads among them) and on each project beside the ROM, each project's file
// brought from another's, against the oracle kept apart (XtEditOracle.h) after every edit; then what each sequence
// left saved and loaded by rom.2 (XtProjectEditSaved.cpp).  A project the XT's load refuses is one the model won't
// open.  The projects beside the ROM are hashed before and after, and must be as they were.
#ifdef XT_FILES_MAIN
#include "XtProjectEditCheck.h"
#include "XtProjectCheck.h"
#include "XtProjectRenamed.h"
#include "XtRng.h"
#include <array>
#include <cstdio>
#include <numeric>
#include <ranges>

namespace {
constexpr int kEditsDrawn = 40;
constexpr std::array<uint32_t, 2> kSeeds { 609, 1215 };
// Names a rename draws: some the XT's load gives back, some it doesn't or a file can't be named by (refused; a '/'
// is refused by the number's own rule too, as a path's separator, so "what?" is a FAT name's refusal alone)
constexpr std::array<const char*, 11> kNames {
    "Lead A", "a.b", "Twelve chars", "", "~tilde", "Thirteen char", "trailing ", "dots.in.name", "sl/ash", "tab\there",
    "what?",
};

using Run = XtEditRun;

// A number of `kind`'s column `edit` holds a file at, none for none
std::optional<int> drawHeld(Rng& rng, const XtProjectEdit& edit, XtEditKind kind) {
    const std::vector<int> held = xtEditHeld(edit, kind);
    if (held.empty()) return std::nullopt;
    return held[static_cast<size_t>(rng.range(0, static_cast<int>(held.size()) - 1))];
}
} // namespace

XtEditKind xtEditDrawColumn(XtEditRun& r) {
    return r.rng.one(2) ? XtEditKind::patch : XtEditKind::wave;
}

std::vector<int> xtEditHeld(const XtProjectEdit& edit, XtEditKind kind) {
    std::vector<int> held;
    for (int n = 1; n <= xtEditColumn(kind).count; ++n)
        if (edit.at(kind, n)) held.push_back(n);
    return held;
}

XtEditDrop xtEditDrawDrop(XtEditRun& r, XtEditKind kind) {
    const auto held = drawHeld(r.rng, r.model, kind);
    const int to = held && r.rng.one(2) ? *held : r.rng.range(1, xtEditColumn(kind).count);
    return { to, r.rng.one(2) ? XtEditPlace::before : XtEditPlace::over };
}

bool xtEditAgree(XtEditRun& r, bool took, bool expected) {
    if (took == expected) return took;
    ++r.unlike;
    if (took) r.model.undo();
    else r.oracle.undo();
    return false;
}

namespace {
// The file at `from` of `kind`'s column put at a drawn number, moved or copied, on both
bool putFrom(Run& r, XtEditKind kind, int from, bool move) {
    return xtEditAtDrop(
        r, kind, [&](const XtEditDrop& drop) { return r.oracle.put(kind, from, drop, move); },
        [&](const XtEditDrop& drop) { return r.model.put(kind, from, drop.to, drop.place, move); });
}

bool putEdit(Run& r, bool move) {
    const XtEditKind kind = xtEditDrawColumn(r);
    const auto from = drawHeld(r.rng, r.model, kind);
    return from && putFrom(r, kind, *from, move);
}

// Each number where a file waits that the XT never loads (XtEditKept::shadows) has its file moved first: the draws
// seldom reach those few numbers, and only an edit there makes d-27's mark
int moveShadowed(Run& r, const XtProjectEdit& opened) {
    int taken = 0;
    for (const XtEditKept& k : opened.state().kept) {
        if (!k.shadows) continue;
        const XtEditKind kind = std::ranges::find(kXtEditColumns, k.folder, &XtEditColumn::folder)->kind;
        taken += putFrom(r, kind, *k.shadows, true);
    }
    return taken;
}

bool bringEdit(Run& r) {
    const XtEditKind kind = xtEditDrawColumn(r);
    const auto from = r.other.edit ? drawHeld(r.rng, *r.other.edit, kind) : std::nullopt;
    if (!from) return false;
    const XtEditDrop drop = xtEditDrawDrop(r, kind);
    if (!r.model.bring(*r.other.edit, kind, *from, drop.to, drop.place)) return false;
    xtEditAgree(r, true, r.oracle.bring(*r.other.oracle, kind, *from, drop, r.model));
    return true;
}

bool removeEdit(Run& r) {
    const XtEditKind kind = xtEditDrawColumn(r);
    const auto number = drawHeld(r.rng, r.model, kind);
    if (!number) return false;
    const bool expected = r.oracle.remove(kind, *number);
    return xtEditAgree(r, r.model.remove(kind, *number), expected);
}

// `name` given to the file at `number` by both, a refusal judged as a rename taken is (v609: the model's rules planted
// out went unseen when only its renames were asked of the oracle)
bool renameBoth(Run& r, XtEditKind kind, int number, const char* name) {
    const bool expected = r.oracle.rename(kind, number, name);
    return xtEditAgree(r, r.model.rename(kind, number, name), expected);
}

bool renameEdit(Run& r) {
    const XtEditKind kind = xtEditDrawColumn(r);
    const auto number = drawHeld(r.rng, r.model, kind);
    const char* name = kNames[static_cast<size_t>(r.rng.range(0, static_cast<int>(kNames.size()) - 1))];
    return number && renameBoth(r, kind, *number, name);
}

// The first number of `kind`'s column `edit` holds a file at
std::optional<int> firstHeld(const XtProjectEdit& edit, XtEditKind kind) {
    const auto numbers = std::views::iota(1, xtEditColumn(kind).count + 1);
    const auto at = std::ranges::find_if(numbers, [&edit, kind](int n) { return edit.at(kind, n) != nullptr; });
    return at != numbers.end() ? std::optional<int>(*at) : std::nullopt;
}

// Every name on the first patch and the first wave held, each taken one compared and undone on both: how many were
// taken.  The draws (three in a row of Rng's low bits) never gave some names to some kinds, so the rename's own rules
// went unseen (v609)
int renameSweep(Run& r) {
    int taken = 0;
    for (const XtEditKind kind : { XtEditKind::patch, XtEditKind::wave }) {
        const auto number = firstHeld(r.model, kind);
        for (const char* name : kNames) {
            if (!number || !renameBoth(r, kind, *number, name)) continue;
            ++taken;
            xtEditCompare(r);
            r.model.undo();
            r.oracle.undo();
        }
    }
    return taken;
}

bool undoEdit(Run& r) {
    const bool took = r.model.undo(), expected = r.oracle.undo();
    r.unlike += took != expected;   // the two then differ, which every comparison after says
    return took;
}

// An edit of each kind, its share of the draws (of 100) and its name in the line (v610: Import Wave's row, the
// others' shares less to make room)
struct EditRow {
    const char* name;
    int share;
    bool (*edit)(Run&);
};
constexpr std::array<EditRow, 8> kEditRows { {
    { "move", 19, [](Run& r) { return putEdit(r, true); } },
    { "copy", 16, [](Run& r) { return putEdit(r, false); } },
    { "bring", 12, bringEdit },
    { "remove", 9, removeEdit },
    { "rename", 15, renameEdit },
    { "undo", 10, undoEdit },
    { "import", 10, xtImportEdit },
    { "many", 9, xtManyEdit },   // v612: several files at once, as the LIBRARY page drops a selection
} };
constexpr int kShares = 100;

const EditRow& drawEdit(Rng& rng) {
    int left = rng.range(0, kShares - 1);
    for (const EditRow& row : kEditRows) {
        if (left < row.share) return row;
        left -= row.share;
    }
    return kEditRows.back();
}

// One seed's edits on `opened`, each followed by the oracle and compared; its lines, how many came out wrong
int runSeed(const XtEditProject& p, const XtProjectEdit& opened, uint32_t seed, const XtEditOther& other) {
    XtProjectEdit model = opened;
    XtEditOracle oracle(p.source);
    Run r { model, oracle, other, p.imports, Rng { seed }, 0, {}, {} };
    std::array<int, kEditRows.size()> drawn {}, takenOf {};
    const int shadowed = moveShadowed(r, opened);
    xtEditCompare(r);
    for (int k = 0; k < kEditsDrawn; ++k) {
        const EditRow& row = drawEdit(r.rng);
        const auto at = static_cast<size_t>(&row - kEditRows.data());
        ++drawn[at];
        takenOf[at] += row.edit(r);
        xtEditCompare(r);
    }
    const int named = renameSweep(r);
    const auto swept = xtManySweep(r);
    const std::string sweep = swept ? std::to_string(*swept) + " of 2 fixed drops of several as they should be (one "
                                          "refused partway, one undone whole)"
                                    : "no fixed drops of several (fewer than four patches held)";
    std::string took;
    for (size_t k = 0; k < kEditRows.size(); ++k)
        took += std::string(k ? ", " : "") + kEditRows[k].name + " " + std::to_string(takenOf[k]) + "/"
                + std::to_string(drawn[k]);
    const XtEditDiff& d = r.diff;
    const int taken = std::accumulate(takenOf.begin(), takenOf.end(), 0);
    std::printf("project edits %s, seed %u: %d files moved off a number a file waits at, then %d edits taken of "
                "those drawn (%s), then %d of every name on a patch and a wave taken, each undone, then %s; %d unlike "
                "the oracle's; after each, %d numbers held, %d waves' bytes, %d patches' waves, %d untouched files, %d "
                "names, %d kept files, %d numbers read otherwise, %d ids unlike the oracle's identities\n",
                p.name.c_str(), seed, shadowed, taken, took.c_str(), named, sweep.c_str(), r.unlike, d.held,
                d.waveBytes, d.refs, d.untouched, d.names, d.kept, d.reader, r.ids.unlike);
    const std::string line = p.name + ", seed " + std::to_string(seed);
    const int before = r.unlike + d.sum() + r.ids.unlike;
    const std::string exchanged = xtExchangeSweep(r);   // v730: left in, so the save and the undo below have them
    std::printf("project edits %s: %s, %d unlike the oracle's\n", line.c_str(), exchanged.c_str(),
                r.unlike + d.sum() + r.ids.unlike - before);
    return r.unlike + d.sum() + r.ids.unlike + xtEditSavedCheck(line, model, oracle, opened);
}

// Each seed's run on `p`, or the line that says the model refused to open it as the XT's load refuses it
int editProject(const XtEditProject& p, const XtEditOther& other) {
    std::string why;
    const auto opened = XtProjectEdit::open(p.source, &why);
    const bool refused = xtProjectLoadRefused(xtProjectRead(p.source)).has_value();
    if (!opened) {
        std::printf("project edits %s: not opened (%s)%s\n", p.name.c_str(), why.c_str(),
                    refused ? ", as the XT's load refuses it" : ", which the XT's load takes");
        return refused ? 0 : 1;
    }
    int wrong = 0;
    for (const uint32_t seed : kSeeds) wrong += runSeed(p, *opened, seed, other);
    return wrong;
}
} // namespace

int xtProjectEditCheck(const std::string& rom, const XtDiskImage& disk) {
    const auto folders = xtProjectFoldersBeside(rom);
    std::vector<uint64_t> was;
    for (const auto& folder : folders) was.push_back(xtFolderHash(folder));
    const XtImageProject image(disk);
    std::vector<XtProjectFolder> beside(folders.begin(), folders.end());
    const XtProjectSource* first = beside.empty() ? nullptr : &beside.front();
    const XtEditSides sides(image, first);
    int wrong = 0;
    const std::vector<XtImportFile> in = xtImportFiles(rom, wrong);   // v610
    wrong += editProject({ "image Internal.prj", image, in }, sides.ofImage())
             + editProject({ "image Internal.prj renamed", XtProjectRenamed(image, first), in }, sides.ofImage());
    for (size_t k = 0; k < beside.size(); ++k) {
        const std::string name = folders[k].filename().string();
        wrong += editProject({ name, beside[k], in }, sides.ofBeside())
                 + editProject({ name + " renamed", XtProjectRenamed(beside[k], &image), in }, sides.ofBeside());
    }
    const XtTempFolder none;   // v613: New, a project of no files (a folder not there), filled from the image
    wrong += editProject({ "a new project", XtProjectFolder(none.path() / "New.prj"), in }, sides.ofBeside());
    int moved = 0;
    for (size_t k = 0; k < folders.size(); ++k) moved += xtFolderHash(folders[k]) != was[k];
    std::printf("project edits: %d of the %zu projects beside the ROM changed by the check\n", moved, folders.size());
    return wrong + moved;
}
#endif
