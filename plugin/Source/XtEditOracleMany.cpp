// The project edits' oracle: several files at once, each one state kept once (XtEditOracle.h, v612)
#ifdef XT_FILES_MAIN
#include "XtEditOracle.h"
#include <algorithm>
#include <set>

bool XtEditOracle::putMany(XtEditKind kind, const std::vector<int>& from, const XtEditDrop& drop, bool move) {
    State next = now;
    std::vector<int> files;   // the identities put, in order
    for (int number : from) {
        const auto file = fileAt(next, kind, number);
        if (!file) return false;
        files.push_back(*file);
    }
    if (files.empty() || std::set<int>(files.begin(), files.end()).size() != files.size()) return false;
    for (size_t k = 0; k < files.size(); ++k) {
        const XtEditDrop at { drop.to + static_cast<int>(k), drop.place };
        const auto still = files.begin() + static_cast<std::ptrdiff_t>(k) + 1;
        const auto there = fileAt(next, kind, at.to);
        if (at.place == XtEditPlace::over && there && std::find(still, files.end(), *there) != files.end())
            return false;
        const Column& column = next.*columnOf(kind);
        const int here = static_cast<int>(std::ranges::find(column, std::optional<int>(files[k])) - column.begin());
        if (!putIn(next, kind, here + 1, at, move)) return false;
        bind(next);   // as each put's commit binds the OSCs pointing at an empty number
    }
    commit(std::move(next));
    return true;
}

bool XtEditOracle::bringMany(const XtEditOracle& other, XtEditKind kind, const std::vector<int>& from,
                             const XtEditDrop& drop, const XtProjectEdit& model) {
    if (from.empty()) return false;
    State next = now;
    for (size_t k = 0; k < from.size(); ++k) {
        if (!bringIn(next, other, kind, from[k], { drop.to + static_cast<int>(k), drop.place }, model)) return false;
        bind(next);
    }
    commit(std::move(next));
    return true;
}

bool XtEditOracle::exchange(XtEditKind kind, int first, int second) {
    State next = now;
    const auto one = fileAt(next, kind, first), other = fileAt(next, kind, second);
    Column& column = next.*columnOf(kind);
    const int last = static_cast<int>(column.size());
    if (first == second || (!one && !other) || first < 1 || second < 1 || first > last || second > last) return false;
    column[static_cast<size_t>(first - 1)] = other;
    column[static_cast<size_t>(second - 1)] = one;
    commit(std::move(next));
    return true;
}

bool XtEditOracle::removeMany(XtEditKind kind, const std::vector<int>& numbers) {
    if (numbers.empty()) return false;
    State next = now;
    for (int number : numbers) {
        if (!fileAt(next, kind, number)) return false;
        destroy(next, kind, number);
    }
    commit(std::move(next));
    return true;
}
#endif
