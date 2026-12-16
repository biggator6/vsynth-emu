// xt_files' project edits: the model's file ids against the oracle's identities (XtProjectEditCheck.h, v613,
// XT_FILES_MAIN).  The oracle follows each file as an identity of its own (a move keeps it, a copy, a bring and an
// import make one); the model's ids must pair with them one to one over the whole run, so the LIBRARY page can find a
// patch after a Save by its id.
#ifdef XT_FILES_MAIN
#include "XtProjectEditCheck.h"

namespace {
// Whether `key` is paired with `value` in `pairs`, pairing them if `key` has none
bool pairedWith(std::map<int, int>& pairs, int key, int value) {
    const auto [at, made] = pairs.try_emplace(key, value);
    return made || at->second == value;
}

// The pairs of the identities an undo freed (the oracle's past its count), with the ids paired with them: the oracle
// gives the next new file a freed index again, the model never gives an id twice, and the undone files are gone
void forgetFreed(XtEditIds& ids, int identities) {
    for (auto at = ids.idOfIdentity.lower_bound(identities); at != ids.idOfIdentity.end();) {
        ids.identityOfId.erase(at->second);
        at = ids.idOfIdentity.erase(at);
    }
}
} // namespace

void xtEditCompare(XtEditRun& r) {
    r.diff.add(r.oracle.compare(r.model));
    forgetFreed(r.ids, r.oracle.identities());
    const int seen = r.ids.greatest;   // a file new since the last compare has an id the model gave after it
    for (const XtEditColumn& column : kXtEditColumns) {
        for (int number = 1; number <= column.count; ++number) {
            const XtEditFile* file = r.model.at(column.kind, number);
            const auto identity = r.oracle.identityAt(column.kind, number);
            if (file == nullptr || !identity) continue;   // a number held by one alone: the diff's `held` says it
            const bool fresh = !r.ids.idOfIdentity.contains(*identity);
            const bool given = !fresh || (file->id > seen && file->id <= r.model.idsGiven());
            const bool alike = pairedWith(r.ids.idOfIdentity, *identity, file->id)
                               && pairedWith(r.ids.identityOfId, file->id, *identity);
            r.ids.unlike += !(alike && given);
            r.ids.greatest = std::max(r.ids.greatest, file->id);
        }
    }
}
#endif
