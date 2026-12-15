// A V-Synth project, read: see XtProject.h (v604).
#include "XtProject.h"
#include "XtFiles.h"
#include "XtPresetWaves.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <iterator>
#include <numeric>
#include <string_view>
#include <tuple>

namespace fs = std::filesystem;

namespace {
constexpr std::string_view kPatchFolder = "Patch", kWaveFolder = "Wave";
constexpr std::string_view kPatchExtension = ".p00", kSystemExtension = ".s00";

std::string lowered(std::string_view text) {
    std::string out(text);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}
std::string extensionOf(const std::string& file) { return lowered(fs::path(file).extension().string()); }
// What a Mac leaves on the XT's drive: ".DS_Store", and a "._" file beside each file it copied
bool hidden(const std::string& file) { return file.empty() || file.front() == '.'; }
std::string inFolder(std::string_view folder, const std::string& file) { return std::string(folder) + "/" + file; }

// A .wav's kind: an XT wave where its chunks hold a vpsc, plain audio where they don't
bool kindOfWav(const std::vector<uint8_t>& bytes, XtProjectWave& wave) {
    wave.kind = xtWaveEncodeType(bytes.data(), bytes.size()) ? XtWaveKind::xt : XtWaveKind::plain;
    return true;
}
// A .w00's preset wave, and its record's name: [FW] the link's own, its first 12 characters as they are, whatever its
// file is called (rom.2's .w00 loader, 0x89494e00, run in the interpreter on links of other names, v607); false for a
// file that isn't a link
bool linkOfW00(const std::vector<uint8_t>& bytes, XtProjectWave& wave) {
    // [FW] a file too short for a chunk's head: the loader's chunk loop ends at once, answering 1, and the record it
    // made is held with no link and no name (0x89494e00 at 0x89494f24; v608, run in the interpreter on empty .w00s)
    constexpr size_t kChunkHead = 4;
    if (bytes.size() < kChunkHead) {
        wave.kind = XtWaveKind::empty;
        wave.record.clear();
        return true;
    }
    const auto link = xtWaveLinkRead(bytes.data(), bytes.size());
    if (link) {
        wave.linkTo = link->number;
        wave.record = link->name.substr(0, kXtRecordChars);
    }
    return link.has_value();
}

// Each extension a project's wave may have, what its file is, and what reads it further (none: the extension says all).
// [MAN] The Librarian's import takes .wav, .aif, .aiff and .vpw and its project lists .w00 links (its file filters);
// [FW] the XT's project load picks its loader by them (HARDWARE_FIRMWARE.md {#wave-import-read})
// [FW] Its walk: which of the project load's walks meets it (0x8948d310, v608), the links' (0x89496c40) before the
// other waves' (0x89496e30)
struct WaveExtension {
    std::string_view extension;
    XtWaveKind kind;
    bool (*read)(const std::vector<uint8_t>&, XtProjectWave&);
    int walk;
};
constexpr std::array<WaveExtension, 5> kWaveExtensions { {
    { ".wav", XtWaveKind::xt, kindOfWav, 1 },
    { ".w00", XtWaveKind::link, linkOfW00, 0 },
    { ".vpw", XtWaveKind::vpw, nullptr, 1 },
    { ".aif", XtWaveKind::plain, nullptr, 1 },
    { ".aiff", XtWaveKind::plain, nullptr, 1 },
} };

// A file's number where it is one of the project's, 1 … `most`
std::optional<int> numbered(const std::string& file, int most) {
    const auto slot = xtSlotOfName(file);
    return slot && *slot >= 1 && *slot <= most ? slot : std::nullopt;
}

// Which of the load's walks meets a file: a patch's its own; a wave's by its extension (a project's waves are only
// those of kWaveExtensions)
int walkOf(const XtProjectPatch&) { return 0; }
int walkOf(const XtProjectWave& w) {
    return std::ranges::find(kWaveExtensions, extensionOf(w.file), &WaveExtension::extension)->walk;
}

// A project's patches or waves in the order the load meets them at each number (v608, where v604 took the file's
// name): by number, then by walk, then in rom.2's list's order (xtListsBefore), files alike there in their folder's
template <typename T> void sortBySlot(std::vector<T>& items) {
    std::ranges::stable_sort(items, [](const T& a, const T& b) {
        if (a.slot != b.slot) return a.slot < b.slot;
        if (walkOf(a) != walkOf(b)) return walkOf(a) < walkOf(b);
        return xtListsBefore(a.file, b.file);
    });
}

void readPatches(const XtProjectSource& source, XtProject& p) {
    for (const XtProjectEntry& e : source.list(std::string(kPatchFolder))) {
        if (hidden(e.name)) continue;
        const auto slot = numbered(e.name, kXtProjectPatches);
        if (!slot || extensionOf(e.name) != kPatchExtension) {
            p.others.push_back(inFolder(kPatchFolder, e.name));
            continue;
        }
        const std::vector<uint8_t> bytes = source.read(std::string(kPatchFolder), e.name);
        XtProjectPatch patch;
        patch.slot = *slot;
        patch.file = e.name;
        patch.name = xtPatchName(bytes.data(), bytes.size());
        p.patches.push_back(std::move(patch));
    }
    sortBySlot(p.patches);
}

void readWaves(const XtProjectSource& source, XtProject& p) {
    for (const XtProjectEntry& e : source.list(std::string(kWaveFolder))) {
        if (hidden(e.name)) continue;
        const auto slot = numbered(e.name, kXtProjectWaves);
        const auto kind = std::ranges::find(kWaveExtensions, extensionOf(e.name), &WaveExtension::extension);
        XtProjectWave wave;
        wave.slot = slot.value_or(0);
        wave.file = e.name;
        wave.name = xtNameOfFile(e.name);
        // [FW] the .wav loader's (0x894939d0 by 0x89493840, xtLoadedName: v608 where v607 took the name less its
        // extension, then 12 characters); its kind's read may give it another (a link's)
        wave.record = xtLoadedName(e.name);
        wave.bytes = e.bytes;
        wave.kind = kind != kWaveExtensions.end() ? kind->kind : XtWaveKind::plain;
        const bool usable = slot && kind != kWaveExtensions.end()
                            && (!kind->read || kind->read(source.read(std::string(kWaveFolder), e.name), wave));
        if (usable) p.waves.push_back(std::move(wave));
        else p.others.push_back(inFolder(kWaveFolder, e.name));
    }
    sortBySlot(p.waves);
}
} // namespace

std::vector<XtWaveRef> xtPatchWaveRefs(const std::vector<uint8_t>& store) {
    std::vector<XtWaveRef> refs;
    for (int zone = 0; zone < kXtStoreZones; ++zone)
        for (int osc = 0; osc < kXtOscs; ++osc) {
            const int wave = xtPatchWaveNumber(store, zone, osc);
            if (xtPatchOscType(store, zone, osc) == kXtOscPcm && wave > 0) refs.push_back({ zone, osc, wave });
        }
    return refs;
}

std::vector<XtProjectEntry> XtProjectFolder::list(const std::string& folder) const {
    std::vector<XtProjectEntry> out;
    std::error_code e;
    for (fs::directory_iterator it(folder.empty() ? root : root / folder, e), end; !e && it != end; it.increment(e)) {
        std::error_code file;
        if (it->is_regular_file(file)) out.push_back({ it->path().filename().string(), it->file_size(file) });
    }
    return out;
}

std::vector<uint8_t> XtProjectFolder::read(const std::string& folder, const std::string& file) const {
    std::ifstream in(folder.empty() ? root / file : root / folder / file, std::ios::binary);
    return { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
}

XtProject xtProjectRead(const XtProjectSource& source) {
    XtProject p;
    for (const XtProjectEntry& e : source.list(""))
        if (!hidden(e.name) && extensionOf(e.name) == kSystemExtension) p.system.push_back(e.name);
    std::ranges::sort(p.system);
    readPatches(source, p);
    readWaves(source, p);
    std::ranges::sort(p.others);
    return p;
}

bool xtProjectReadRefs(const XtProjectSource& source, XtProjectPatch& patch, std::string* why) {
    const std::vector<uint8_t> bytes = source.read(std::string(kPatchFolder), patch.file);
    XtPatchFile read;
    patch.refsRead = true;
    patch.readable = xtPatchRead(bytes.data(), bytes.size(), read, why);
    patch.refs = patch.readable ? xtPatchWaveRefs(read.store) : std::vector<XtWaveRef> {};
    return patch.readable;
}

int xtProjectReadAllRefs(const XtProjectSource& source, XtProject& project) {
    int unread = 0;
    for (XtProjectPatch& patch : project.patches) unread += !xtProjectReadRefs(source, patch);
    return unread;
}

std::vector<int> xtProjectPlayers(const XtProject& project, int slot) {
    std::vector<int> out;
    for (const XtProjectPatch& patch : project.patches) {
        const bool plays = std::ranges::find(patch.refs, slot, &XtWaveRef::wave) != patch.refs.end();
        if (plays && (out.empty() || out.back() != patch.slot)) out.push_back(patch.slot);
    }
    return out;
}

namespace {
// A number's first file in a list by number; nullptr for an empty number
template <typename T> const T* firstAtSlot(const std::vector<T>& items, int slot) {
    const auto at = std::ranges::find(items, slot, &T::slot);
    return at != items.end() ? &*at : nullptr;
}
} // namespace

// [FW] Whether a wave's file ends the XT's load: an empty one, which rom.2's .wav loader refuses (-36, run in the
// interpreter on Emu_test.prj's empty copies, v607), but for a .w00 too short for a chunk, which is held (v608)
// ([gap] an empty .aif's and .vpw's answers aren't measured: taken as the .wav's)
bool endsTheLoad(const XtProjectWave& w) { return w.bytes == 0 && w.kind != XtWaveKind::empty; }

// [FW] Of two files at a number, the first that doesn't end the load: in a project the XT loads, one that would can't
// have come first, so the other is what it holds
const XtProjectWave* xtProjectWaveAt(const XtProject& project, int slot) {
    const auto held = std::ranges::find_if(project.waves, [slot](const XtProjectWave& w) {
        return w.slot == slot && !endsTheLoad(w);
    });
    return held != project.waves.end() ? &*held : firstAtSlot(project.waves, slot);
}

const XtProjectPatch* xtProjectPatchAt(const XtProject& project, int slot) {
    return firstAtSlot(project.patches, slot);
}

// A .w00 the model holds never ends the load (a link, or one too short for a chunk; one of 4 bytes or more that isn't a
// link is among the files the XT can't use, its answer not measured [gap]), so the file that does is met in the waves'
// walk, whose list's order is the numbers' (each name's first three characters its number): the first by number
std::optional<std::string> xtProjectLoadRefused(const XtProject& project) {
    const auto refused = std::ranges::find_if(project.waves, [&project](const XtProjectWave& w) {
        return endsTheLoad(w) && firstAtSlot(project.waves, w.slot) == &w;
    });
    return refused != project.waves.end() ? std::optional<std::string>(refused->file) : std::nullopt;
}

std::optional<std::vector<uint8_t>> xtProjectStoreAt(const XtProjectSource& source, const XtProject& project, int slot,
                                                     std::string* why) {
    const XtProjectPatch* patch = xtProjectPatchAt(project, slot);
    if (!patch) {
        xtfile::fail(why, "no patch at that number");
        return std::nullopt;
    }
    const std::vector<uint8_t> bytes = source.read("Patch", patch->file);
    XtPatchFile read;
    if (!xtPatchRead(bytes.data(), bytes.size(), read, why)) return std::nullopt;
    return std::move(read.store);
}

uintmax_t xtProjectWaveBytes(const XtProject& project) {
    return std::accumulate(project.waves.begin(), project.waves.end(), uintmax_t { 0 },
                           [](uintmax_t sum, const XtProjectWave& wave) { return sum + wave.bytes; });
}
