// The LIBRARY page's edits of a project (PluginLibrary.h, v612): a drop, Delete, Rename and Undo, each the edit
// model's, the rows read again after it
#include "PluginLibrary.h"
#include <algorithm>

namespace {
bool refusedUnopened(std::string* why) {
    if (why) *why = "no project";
    return false;
}

// The edit, its rows read again where it was taken
bool refreshed(LibraryProject& project, bool took) {
    if (took) libraryRefresh(project);
    return took;
}
} // namespace

bool libraryDrop(LibraryProject& into, LibraryProject& from, const LibraryDrop& drop, std::string* why) {
    if (!into.edit || !from.edit) return refusedUnopened(why);
    if (&into == &from)
        return refreshed(into, into.edit->putMany(drop.kind, drop.numbers, drop.to, drop.place, !drop.option, why));
    if (!into.edit->bringMany(*from.edit, drop.kind, drop.numbers, drop.to, drop.place, why)) return false;
    libraryRefresh(into);
    return !drop.option || refreshed(from, from.edit->removeMany(drop.kind, drop.numbers, why));
}

std::vector<int> libraryOverwrites(const LibraryProject& into, const LibraryProject& from, const LibraryDrop& drop) {
    std::vector<int> over;
    if (!into.edit || drop.place != XtEditPlace::over) return over;
    for (int k = 0; k < static_cast<int>(drop.numbers.size()); ++k) {
        const int at = drop.to + k;
        const bool dropped = &into == &from && std::ranges::find(drop.numbers, at) != drop.numbers.end();
        if (into.edit->at(drop.kind, at) && !dropped) over.push_back(at);
    }
    return over;
}

bool libraryRemove(LibraryProject& project, XtEditKind kind, const std::vector<int>& numbers, std::string* why) {
    if (!project.edit) return refusedUnopened(why);
    return refreshed(project, project.edit->removeMany(kind, numbers, why));
}

bool libraryExchange(LibraryProject& project, XtEditKind kind, const std::vector<int>& two, std::string* why) {
    if (!project.edit || two.size() != 2) return refusedUnopened(why);
    return refreshed(project, project.edit->exchange(kind, two.front(), two.back(), why));
}

bool libraryRename(LibraryProject& project, XtEditKind kind, int number, const std::string& name, std::string* why) {
    if (!project.edit) return refusedUnopened(why);
    return refreshed(project, project.edit->rename(kind, number, name, why));
}

bool libraryCategorize(LibraryProject& project, const std::vector<int>& numbers, int category, std::string* why) {
    if (!project.edit) return refusedUnopened(why);
    return refreshed(project, project.edit->categorize(numbers, category, why));
}

bool libraryUndo(LibraryProject& project) {
    return project.edit && refreshed(project, project.edit->undo());
}
