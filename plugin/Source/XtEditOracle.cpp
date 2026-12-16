// The project edits' oracle: its read of a project and the edits it follows (XtEditOracle.h, v609; its comparison
// with the model, XtEditOracleCompare.cpp)
#ifdef XT_FILES_MAIN
#include "XtEditOracle.h"
#include "XtFiles.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>
#include <string_view>

namespace {
// What a Mac leaves beside the files it copies, ".DS_Store" and "._" files, which the edits pass over and a save
// doesn't write: the oracle's own rule, apart from the model's (xtHiddenName)
bool macLeftover(const std::string& name) { return name.starts_with("._") || name == ".DS_Store"; }

// The files a project's source lists in `folder` that the reader doesn't hold, a Mac's own passed over
void keptOf(const XtProjectSource& source, const XtProject& project, const std::string& folder,
            std::vector<XtEditKept>& kept) {
    for (const XtProjectEntry& e : source.list(folder)) {
        if (macLeftover(e.name)) continue;
        const auto number = xtSlotOfName(e.name);
        const XtProjectPatch* patch = number && folder == "Patch" ? xtProjectPatchAt(project, *number) : nullptr;
        const XtProjectWave* wave = number && folder == "Wave" ? xtProjectWaveAt(project, *number) : nullptr;
        if ((patch && patch->file == e.name) || (wave && wave->file == e.name)) continue;
        kept.push_back({ folder, e.name, xtEditBytes(source.read(folder, e.name)), std::nullopt });
    }
}

// [PUB] what a FAT long name can't hold, beside the XT's own 7-bit printable names; the oracle's own rule, apart
// from the model's (XtProjectEditPut.cpp's)
constexpr std::string_view kFatRefuses = "\\/:*?\"<>|";
constexpr unsigned char kBelowShown = 0x20, kAboveShown = 0x7e;
// [FW] the load names a file by the 12 characters past its number cut at the last '.' (0x8948f820, v608), and the
// save names it "NNN <name>.<extension>", the name's trailing spaces dropped (0x8948ff90, v607): a name comes back from
// its file when it has no trailing space and is 11 characters at most, or 12 with no '.'
constexpr size_t kNameBack = 12;
bool comesBack(const std::string& name) {
    if (name.ends_with(' ')) return false;
    return name.size() < kNameBack || (name.size() == kNameBack && name.find('.') == std::string::npos);
}
// [FW] a link's record is named by its link, whatever its file is called (v607): its file can't be renamed
bool aLinkFile(const std::string& file) {
    std::string extension = std::filesystem::path(file).extension().string();
    std::ranges::transform(extension, extension.begin(), [](unsigned char c) { return std::tolower(c); });
    return extension == ".w00";
}
bool renameable(const XtEditOracleFile& f, XtEditKind kind, const std::string& name) {
    const bool unshown = std::ranges::any_of(name, [](unsigned char c) {
        return c < kBelowShown || c > kAboveShown || kFatRefuses.find(static_cast<char>(c)) != std::string_view::npos;
    });
    return !unshown && comesBack(name) && !(kind == XtEditKind::wave && aLinkFile(f.file));
}

// Whether `number` is one of a column's (1 … its count)
bool numberInColumn(const std::vector<std::optional<int>>& column, int number) {
    return number >= 1 && number <= static_cast<int>(column.size());
}
} // namespace

void XtEditDiff::add(const XtEditDiff& d) {
    held += d.held;
    waveBytes += d.waveBytes;
    refs += d.refs;
    untouched += d.untouched;
    names += d.names;
    kept += d.kept;
    reader += d.reader;
}

XtEditOracle::XtEditOracle(const XtProjectSource& source) {
    const XtProject project = xtProjectRead(source);
    now.patches.resize(kXtProjectPatches);
    now.waves.resize(kXtProjectWaves);
    const auto follow = [&](Column& column, int number, const std::string& folder, const std::string& file,
                            const std::string& loaded) {
        XtEditOracleFile f { xtEditBytes(source.read(folder, file)), file, loaded, number, std::nullopt, {}, {} };
        if (&column == &now.patches) f.openedRefs = xtPatchWaveRefs(xtPatchStoreOf(*f.bytes));
        column[static_cast<size_t>(number - 1)] = static_cast<int>(now.files.size());
        now.files.push_back(std::move(f));
    };
    for (int n = 1; n <= kXtProjectWaves; ++n)
        if (const XtProjectWave* w = xtProjectWaveAt(project, n)) follow(now.waves, n, "Wave", w->file, w->record);
    for (int n = 1; n <= kXtProjectPatches; ++n)
        if (const XtProjectPatch* p = xtProjectPatchAt(project, n))
            follow(now.patches, n, "Patch", p->file, xtLoadedName(p->file));
    for (XtEditOracleFile& f : now.files)
        for (const XtWaveRef& r : f.openedRefs) f.refs.push_back({ r.zone, r.osc, std::nullopt, r.wave });
    bind(now);
    for (const char* folder : { "", "Patch", "Wave" }) keptOf(source, project, folder, kept);
}

XtEditOracle::Column XtEditOracle::State::*XtEditOracle::columnOf(XtEditKind kind) {
    return kind == XtEditKind::patch ? &State::patches : &State::waves;
}

bool XtEditOracle::land(State& next, XtEditKind kind, int file, const XtEditDrop& drop) {
    Column& column = next.*columnOf(kind);
    if (!numberInColumn(column, drop.to)) return false;
    const auto to = column.begin() + (drop.to - 1);
    if (drop.place == XtEditPlace::before && *to) {
        const auto empty = std::find(to, column.end(), std::nullopt);
        if (empty == column.end()) return false;
        std::move_backward(to, empty, empty + 1);
        to->reset();
    } else if (*to) {
        destroy(next, kind, drop.to);
    }
    *to = file;
    return true;
}

void XtEditOracle::destroy(State& next, XtEditKind kind, int number) {
    std::optional<int>& at = (next.*columnOf(kind))[static_cast<size_t>(number - 1)];
    const int gone = *at;
    at.reset();
    if (kind != XtEditKind::wave) return;
    for (XtEditOracleFile& f : next.files)
        for (XtEditOracleRef& r : f.refs)
            if (r.wave == gone) r = { r.zone, r.osc, std::nullopt, number };
}

void XtEditOracle::bind(State& next) {
    for (XtEditOracleFile& f : next.files)
        for (XtEditOracleRef& r : f.refs)
            if (!r.wave && numberInColumn(next.waves, r.number))
                r.wave = next.waves[static_cast<size_t>(r.number - 1)];
}

void XtEditOracle::commit(State next) {
    bind(next);
    before.push_back(std::move(now));
    now = std::move(next);
}

std::optional<int> XtEditOracle::fileAt(const State& state, XtEditKind kind, int number) {
    const Column& column = state.*columnOf(kind);
    return numberInColumn(column, number) ? column[static_cast<size_t>(number - 1)] : std::nullopt;
}

bool XtEditOracle::put(XtEditKind kind, int from, const XtEditDrop& drop, bool move) {
    State next = now;
    if (!putIn(next, kind, from, drop, move)) return false;
    commit(std::move(next));
    return true;
}

bool XtEditOracle::putIn(State& next, XtEditKind kind, int from, const XtEditDrop& drop, bool move) {
    auto file = fileAt(next, kind, from);
    if (!file) return false;
    if (move) {
        (next.*columnOf(kind))[static_cast<size_t>(from - 1)].reset();
    } else {
        XtEditOracleFile copy = next.files[static_cast<size_t>(*file)];
        copy.opened.reset();
        file = static_cast<int>(next.files.size());
        next.files.push_back(std::move(copy));
    }
    return land(next, kind, *file, drop);
}

bool XtEditOracle::remove(XtEditKind kind, int number) {
    State next = now;
    const Column& column = next.*columnOf(kind);
    if (!numberInColumn(column, number) || !column[static_cast<size_t>(number - 1)]) return false;
    destroy(next, kind, number);
    commit(std::move(next));
    return true;
}

bool XtEditOracle::rename(XtEditKind kind, int number, const std::string& name) {
    State next = now;
    const Column& column = next.*columnOf(kind);
    if (!numberInColumn(column, number) || !column[static_cast<size_t>(number - 1)]) return false;
    XtEditOracleFile& f = next.files[static_cast<size_t>(*column[static_cast<size_t>(number - 1)])];
    if (!renameable(f, kind, name)) return false;
    f.name = name;
    commit(std::move(next));
    return true;
}

bool XtEditOracle::bring(const XtEditOracle& other, XtEditKind kind, int from, const XtEditDrop& drop,
                         const XtProjectEdit& model) {
    State next = now;
    if (!bringIn(next, other, kind, from, drop, model)) return false;
    commit(std::move(next));
    return true;
}

bool XtEditOracle::bringIn(State& next, const XtEditOracle& other, XtEditKind kind, int from, const XtEditDrop& drop,
                           const XtProjectEdit& model) {
    const auto theirs = fileAt(other.now, kind, from);
    if (!theirs) return false;
    XtEditOracleFile brought = other.now.files[static_cast<size_t>(*theirs)];
    const std::vector<XtEditOracleRef> theirRefs = std::move(brought.refs);
    brought.refs.clear();
    brought.opened.reset();
    const int file = static_cast<int>(next.files.size());
    next.files.push_back(std::move(brought));
    if (!land(next, kind, file, drop)) return false;
    return kind != XtEditKind::patch || bringWaves(next, file, other, theirRefs, model.at(kind, drop.to));
}

bool XtEditOracle::bringWaves(State& next, int file, const XtEditOracle& other,
                              const std::vector<XtEditOracleRef>& theirs, const XtEditFile* held) {
    if (!held) return false;
    const std::vector<XtWaveRef> plays = xtPatchWaveRefs(xtPatchStoreOf(*held->bytes));
    std::map<int, int> cameFile, cameNumber;   // their wave's identity, or their empty number, to our number
    for (const XtEditOracleRef& r : theirs) {
        const auto sameOsc = [&r](const XtWaveRef& p) { return p.zone == r.zone && p.osc == r.osc; };
        const auto at = std::ranges::find_if(plays, sameOsc);
        if (at == plays.end() || !numberInColumn(next.waves, at->wave)) return false;
        std::map<int, int>& came = r.wave ? cameFile : cameNumber;
        const int key = r.wave ? *r.wave : r.number;
        if (const auto c = came.find(key); c != came.end() && c->second != at->wave) return false;
        std::optional<int>& slot = next.waves[static_cast<size_t>(at->wave - 1)];
        if (!came.contains(key)) {
            if (slot) return false;
            came[key] = at->wave;
            if (r.wave) {
                XtEditOracleFile wave = other.now.files[static_cast<size_t>(*r.wave)];
                wave.opened.reset();
                slot = static_cast<int>(next.files.size());
                next.files.push_back(std::move(wave));
            }
        }
        next.files[static_cast<size_t>(file)].refs.push_back({ r.zone, r.osc, std::nullopt, at->wave });
    }
    return true;
}

bool XtEditOracle::importWave(XtEditOracleFile file, const XtEditDrop& drop) {
    State next = now;
    const int at = static_cast<int>(next.files.size());
    next.files.push_back(std::move(file));
    if (!land(next, XtEditKind::wave, at, drop)) return false;
    commit(std::move(next));
    return true;
}

bool XtEditOracle::undo() {
    if (before.empty()) return false;
    now = std::move(before.back());
    before.pop_back();
    return true;
}
#endif
