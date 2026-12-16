// A project as the librarian edits it: several files at once, one edit for Undo (XtProjectEdit.h, v612; the LIBRARY
// page's drop of a selection, Delete of several)
#include "XtProjectEdit.h"
#include "XtFiles.h"
#include <set>

using xtfile::fail;

namespace {
// Whether `numbers` holds some and each once
bool eachOnce(const std::vector<int>& numbers, std::string* why) {
    if (numbers.empty()) return fail(why, "no files");
    if (std::set<int>(numbers.begin(), numbers.end()).size() != numbers.size()) return fail(why, "a number twice");
    return true;
}
} // namespace

bool XtProjectEdit::asOne(size_t start, bool took) {
    if (took) {
        if (before.size() > start + 1) before.resize(start + 1);
        return true;
    }
    if (before.size() > start) now = before[start];
    before.resize(start);
    return false;
}

bool XtProjectEdit::putMany(XtEditKind kind, const std::vector<int>& from, int to, XtEditPlace place, bool move,
                            std::string* why) {
    if (!eachOnce(from, why)) return false;
    const size_t start = before.size();
    std::vector<int> left = from;   // each file's number as the puts before it moved it
    for (size_t k = 0; k < left.size(); ++k) {
        const int at = to + static_cast<int>(k);
        const auto still = left.begin() + static_cast<std::ptrdiff_t>(k) + 1;
        if (place == XtEditPlace::over && std::find(still, left.end(), at) != left.end()) {
            fail(why, "a file would go over one still to put");
            return asOne(start, false);
        }
        std::map<int, int> moved;
        if (!putTracked({ kind, left[k], at, place, move }, &moved, why)) return asOne(start, false);
        for (auto later = still; later != left.end(); ++later)
            if (const auto m = moved.find(*later); m != moved.end()) *later = m->second;
    }
    return asOne(start, true);
}

bool XtProjectEdit::bringMany(const XtProjectEdit& other, XtEditKind kind, const std::vector<int>& from, int to,
                              XtEditPlace place, std::string* why) {
    if (!eachOnce(from, why)) return false;
    const size_t start = before.size();
    for (size_t k = 0; k < from.size(); ++k)
        if (!bring(other, kind, from[k], to + static_cast<int>(k), place, why)) return asOne(start, false);
    return asOne(start, true);
}

bool XtProjectEdit::importMany(const std::vector<Import>& files, int from, std::string* why) {
    if (files.empty()) return fail(why, "no files");
    const size_t start = before.size();
    int to = std::max(from, 1);
    for (const Import& file : files) {
        while (to <= kXtProjectWaves && at(XtEditKind::wave, to) != nullptr) ++to;
        if (to > kXtProjectWaves) {
            fail(why, ("no empty wave number left for " + file.fileName).c_str());
            return asOne(start, false);
        }
        if (importWave(file.bytes, file.fileName, to, XtEditPlace::over, why)) continue;
        if (why) *why = file.fileName + ": " + *why;   // which of the files
        return asOne(start, false);
    }
    return asOne(start, true);
}

bool XtProjectEdit::removeMany(XtEditKind kind, const std::vector<int>& numbers, std::string* why) {
    if (!eachOnce(numbers, why)) return false;
    const size_t start = before.size();
    for (int number : numbers)
        if (!remove(kind, number, why)) return asOne(start, false);
    return asOne(start, true);
}
