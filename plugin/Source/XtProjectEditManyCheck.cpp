// xt_files' project edits, several files at once (XtProjectEditCheck.h, v612; XT_FILES_MAIN): as the LIBRARY page
// drops a selection or deletes it, two to four held numbers of a drawn column, in order, moved, copied, brought from
// the other project or removed, by the model's edits of several (XtProjectEdit::putMany …) and the oracle's own
#ifdef XT_FILES_MAIN
#include "XtProjectEditCheck.h"
#include <algorithm>
#include <array>

namespace {
constexpr int kFewest = 2, kMost = 4;

constexpr int kTwiceOneIn = 4;   // a drawn selection with its first number again, which both refuse

// Held numbers of `kind`'s column of `edit`, drawn apart, in order as a selection is: none for too few held; one in
// kTwiceOneIn with its first number once more
std::vector<int> drawSome(Rng& rng, const XtProjectEdit& edit, XtEditKind kind) {
    std::vector<int> held = xtEditHeld(edit, kind), drawn;
    const int count = rng.range(kFewest, kMost);
    if (static_cast<int>(held.size()) < count) return {};
    for (int k = 0; k < count; ++k) {
        const auto at = held.begin() + rng.range(0, static_cast<int>(held.size()) - 1);
        drawn.push_back(*at);
        held.erase(at);
    }
    std::ranges::sort(drawn);
    if (rng.one(kTwiceOneIn)) drawn.push_back(drawn.front());
    return drawn;
}

// Where a selection goes: half the time among its own numbers, below one of them by no more than its place in the
// selection, so that a file may land over one still to put, at once or after the puts before it took; else as one
// file's drop is drawn
XtEditDrop dropOfSome(XtEditRun& r, XtEditKind kind, const std::vector<int>& some) {
    if (r.rng.one(2)) return xtEditDrawDrop(r, kind);
    const int at = r.rng.range(1, static_cast<int>(some.size()) - 1);
    const int to = std::max(1, some[static_cast<size_t>(at)] - r.rng.range(0, at));
    return { to, r.rng.one(2) ? XtEditPlace::before : XtEditPlace::over };
}

bool putSome(XtEditRun& r, XtEditKind kind, bool move) {
    const std::vector<int> some = drawSome(r.rng, r.model, kind);
    if (some.empty()) return false;
    const XtEditDrop drop = dropOfSome(r, kind, some);
    const bool expected = r.oracle.putMany(kind, some, drop, move);
    return xtEditAgree(r, r.model.putMany(kind, some, drop.to, drop.place, move), expected);
}

// Brought by the model, and by the oracle after it, as one bring is (the oracle reads the waves the model gave)
bool bringSome(XtEditRun& r, XtEditKind kind) {
    const std::vector<int> some = r.other.edit ? drawSome(r.rng, *r.other.edit, kind) : std::vector<int> {};
    if (some.empty()) return false;
    const XtEditDrop drop = xtEditDrawDrop(r, kind);
    if (!r.model.bringMany(*r.other.edit, kind, some, drop.to, drop.place)) return false;
    xtEditAgree(r, true, r.oracle.bringMany(*r.other.oracle, kind, some, drop, r.model));
    return true;
}

bool removeSome(XtEditRun& r, XtEditKind kind) {
    const std::vector<int> some = drawSome(r.rng, r.model, kind);
    if (some.empty()) return false;
    const bool expected = r.oracle.removeMany(kind, some);
    return xtEditAgree(r, r.model.removeMany(kind, some), expected);
}

using Some = bool (*)(XtEditRun&, XtEditKind);
constexpr std::array<Some, 4> kSome {
    [](XtEditRun& r, XtEditKind kind) { return putSome(r, kind, true); },
    [](XtEditRun& r, XtEditKind kind) { return putSome(r, kind, false); },
    bringSome,
    removeSome,
};
} // namespace

std::optional<int> xtManySweep(XtEditRun& r) {
    const std::vector<int> held = xtEditHeld(r.model, XtEditKind::patch);
    constexpr size_t kNeeded = 4;
    if (held.size() < kNeeded) return std::nullopt;
    // held[1] is at least two below held[3], so the first put goes over no file still to put, and the second does
    const std::vector<int> partway { held[0], held[1], held[3] };
    const XtEditDrop below { held[3] - 1, XtEditPlace::over };
    const bool refused = !r.oracle.putMany(XtEditKind::patch, partway, below, true);
    const bool alike = !r.model.putMany(XtEditKind::patch, partway, below.to, below.place, true) == refused;
    r.unlike += !alike;
    xtEditCompare(r);
    const std::vector<int> two { held[0], held[1] };
    const XtEditDrop before { held[0], XtEditPlace::before };
    const bool expected = r.oracle.putMany(XtEditKind::patch, two, before, false);
    const bool took = xtEditAgree(r, r.model.putMany(XtEditKind::patch, two, before.to, before.place, false), expected);
    xtEditCompare(r);
    if (took) {
        r.model.undo();
        r.oracle.undo();
        xtEditCompare(r);
    }
    return (alike && refused) + took;
}

std::string xtExchangeSweep(XtEditRun& r) {
    constexpr int kDrawn = 4;   // pairs of held numbers a column, each the last pair's edit after it
    std::array<int, 2> refusedTaken {};
    const auto both = [&](XtEditKind kind, int first, int second) {
        const bool expected = r.oracle.exchange(kind, first, second);
        ++refusedTaken[xtEditAgree(r, r.model.exchange(kind, first, second), expected) ? 1 : 0];
        xtEditCompare(r);
    };
    for (const XtEditKind kind : { XtEditKind::patch, XtEditKind::wave }) {
        const auto drawn = [&] {
            const std::vector<int> held = xtEditHeld(r.model, kind);
            return held.empty() ? 1 : held[static_cast<size_t>(r.rng.range(0, static_cast<int>(held.size()) - 1))];
        };
        const int last = xtEditColumn(kind).count;
        std::vector<int> empty;
        for (int n = last; n >= 1; --n)
            if (!r.model.at(kind, n)) empty.push_back(n);
        for (int k = 0; k < kDrawn; ++k) both(kind, drawn(), drawn());
        const int held = drawn();
        both(kind, held, held);
        both(kind, held, last + 1);
        both(kind, 0, held);
        if (empty.size() < 2) continue;
        both(kind, empty[0], empty[1]);
        both(kind, held, empty[0]);
        both(kind, held, empty[0]);   // back again: the held number is the empty one now
    }
    return std::to_string(refusedTaken[1]) + " exchanges taken and " + std::to_string(refusedTaken[0]) + " refused";
}

bool xtManyEdit(XtEditRun& r) {
    const XtEditKind kind = xtEditDrawColumn(r);
    return kSome[static_cast<size_t>(r.rng.range(0, static_cast<int>(kSome.size()) - 1))](r, kind);
}
#endif
