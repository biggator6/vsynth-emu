// The project edits' oracle against the model (XtEditOracle.h, v609): what the model holds at each number, against the
// identity the oracle has there
#ifdef XT_FILES_MAIN
#include "XtEditOracle.h"
#include "XtFiles.h"
#include "XtFwPatchFile.h"
#include "XtProjectCheck.h"
#include <algorithm>
#include <cstdio>
#include <set>

namespace {
// [d-27, proposed] the mark the model puts before a kept file's name when it would otherwise load (XtProjectEdit.cpp)
constexpr char kKeptMark = '_';

bool sameBytes(const XtEditOracleFile& f, const XtEditFile& m) { return m.bytes == f.bytes || *m.bytes == *f.bytes; }

// Each identity's number in its column, by identity
std::vector<std::optional<int>> numbersOf(size_t files, const std::vector<std::optional<int>>& column) {
    std::vector<std::optional<int>> number(files);
    for (size_t at = 0; at < column.size(); ++at)
        if (column[at]) number[static_cast<size_t>(*column[at])] = static_cast<int>(at) + 1;
    return number;
}

// A patch's OSCs at the numbers the oracle says, against those the model's file holds (`held`: its store read, not
// its references as the model keeps them)
bool refsLike(const XtEditOracleFile& f, const std::vector<XtWaveRef>& held,
              const std::vector<std::optional<int>>& waveAt) {
    std::vector<XtWaveRef> expected;
    for (const XtEditOracleRef& r : f.refs) {
        const std::optional<int> number = r.wave ? waveAt[static_cast<size_t>(*r.wave)] : r.number;
        if (!number) return false;   // bound to a wave at no number: the oracle's own fault, counted all the same
        expected.push_back({ r.zone, r.osc, *number });
    }
    return expected == held;
}

// Whether no edit touched a file: at the number it was opened at, no name given, a patch's OSCs at their numbers
bool untouched(const XtEditOracleFile& f, int number, const std::vector<std::optional<int>>& waveAt) {
    if (f.opened != number || f.name) return false;
    return std::ranges::equal(f.refs, f.openedRefs, [&waveAt](const XtEditOracleRef& r, const XtWaveRef& o) {
        return (r.wave ? waveAt[static_cast<size_t>(*r.wave)] : std::optional<int>(r.number)) == o.wave;
    });
}

// The numbers of `kind`'s column whose file the model's reader holds (`heldAt`) other than the model's own
template <class HeldAt>
int numbersUnlike(const XtProjectEdit& model, const XtProject& read, XtEditKind kind, HeldAt heldAt) {
    int unlike = 0;
    for (int n = 1; n <= xtEditColumn(kind).count; ++n) {
        const XtEditFile* m = model.at(kind, n);
        const auto* r = heldAt(read, n);
        unlike += !m != !r || (m && r->file != xtEditFileName(n, *m));
    }
    return unlike;
}

int readerUnlike(const XtProjectEdit& model, const XtProject& read) {
    return (xtProjectLoadRefused(read) ? 1 : 0) + numbersUnlike(model, read, XtEditKind::patch, xtProjectPatchAt)
           + numbersUnlike(model, read, XtEditKind::wave, xtProjectWaveAt);
}

// The name the XT's load gives number `number`'s file of the model: a patch's by its file's name, a wave's record as
// the reader has it (a link's its link's, whatever its file is called)
std::string loadedName(const XtProject& read, XtEditKind kind, int number, const std::string& file) {
    if (kind == XtEditKind::patch) return xtLoadedName(file);
    const XtProjectWave* wave = xtProjectWaveAt(read, number);
    return wave ? wave->record : std::string();
}
} // namespace

const std::vector<XtWaveRef>& XtEditOracle::refsHeld(const std::shared_ptr<const std::vector<uint8_t>>& bytes) const {
    auto at = refsRead.find(bytes);
    if (at == refsRead.end()) at = refsRead.emplace(bytes, xtPatchWaveRefs(xtPatchStoreOf(*bytes))).first;
    return at->second;
}

int XtEditOracle::keptUnlike(const XtProjectEdit& model) const {
    std::set<std::pair<std::string, std::string>> held;
    for (const XtEditColumn& column : kXtEditColumns)
        for (int n = 1; n <= column.count; ++n)
            if (const XtEditFile* m = model.at(column.kind, n)) held.insert({ column.folder, xtEditFileName(n, *m) });
    size_t listed = 0;
    for (const char* folder : { "", "Patch", "Wave" })
        for (const XtProjectEntry& e : model.list(folder)) listed += !held.contains({ folder, e.name });
    int unlike = listed != kept.size();
    for (const XtEditKept& k : kept) {
        const std::vector<uint8_t> as = model.read(k.folder, k.name), marked = model.read(k.folder, kKeptMark + k.name);
        unlike += as != *k.bytes && marked != *k.bytes;
    }
    return unlike;
}

XtEditDiff XtEditOracle::compare(const XtProjectEdit& model) const {
    XtEditDiff d;
    const XtProject read = xtProjectRead(model);
    const auto waveAt = numbersOf(now.files.size(), now.waves);
    for (const XtEditColumn& column : kXtEditColumns) {
        const Column& theirs = now.*columnOf(column.kind);
        for (int n = 1; n <= column.count; ++n) {
            const XtEditFile* m = model.at(column.kind, n);
            const std::optional<int>& at = theirs[static_cast<size_t>(n - 1)];
            if (!m != !at) ++d.held;
            if (!m || !at) continue;
            const XtEditOracleFile& f = now.files[static_cast<size_t>(*at)];
            const std::string file = xtEditFileName(n, *m);
            d.names += loadedName(read, column.kind, n, file) != f.name.value_or(f.loaded);
            const bool patch = column.kind == XtEditKind::patch;
            if (patch && f.name) d.names += xtPatchName(m->bytes->data(), m->bytes->size()) != *f.name;
            if (!patch) d.waveBytes += !sameBytes(f, *m);
            if (patch) d.refs += !refsLike(f, refsHeld(m->bytes), waveAt);
            if (untouched(f, n, waveAt)) d.untouched += file != f.file || !sameBytes(f, *m);
        }
    }
    d.kept = keptUnlike(model);
    d.reader = readerUnlike(model, read);
    return d;
}

int XtEditOracle::bodies(const XtProjectEdit& model, int& checked) const {
    int unlike = 0;
    for (int n = 1; n <= kXtProjectPatches; ++n) {
        const XtEditFile* m = model.at(XtEditKind::patch, n);
        const std::optional<int>& at = now.patches[static_cast<size_t>(n - 1)];
        if (!m || !at) continue;
        const XtEditOracleFile& f = now.files[static_cast<size_t>(*at)];
        if (sameBytes(f, *m)) continue;
        ++checked;
        // Every OSC's Wave Number set back, not only those the oracle follows: Import Files' rewrite gives an OSC that
        // isn't PCM 0 (v605, xtCheckRenumbered), which a brought patch keeps
        const std::vector<uint8_t> was = xtPatchStoreOf(*f.bytes);
        std::vector<XtPatchSet> back = xtPatchNameSets(xtPatchName(f.bytes->data(), f.bytes->size()));
        for (int zone = 0; zone < kXtStoreZones; ++zone)
            for (int osc = 0; osc < kXtOscs; ++osc)
                back.push_back({ xtOscId(osc, kXtOscWaveAt), xtPatchWaveNumber(was, zone, osc), zone });
        std::vector<uint8_t> store = xtPatchStoreOf(*m->bytes);
        if (xtFwPatchSet(store, back) && store == was) continue;
        const auto apart = std::ranges::mismatch(store, was);
        if (unlike++ < XtCheckTally::kShown)
            std::printf("  patch %03d (%s): its store set back differs first at byte %td of %zu (%d, opened %d)\n", n,
                        f.file.c_str(), apart.in1 - store.begin(), store.size(),
                        apart.in1 == store.end() ? -1 : *apart.in1, apart.in2 == was.end() ? -1 : *apart.in2);
    }
    return unlike;
}
#endif
