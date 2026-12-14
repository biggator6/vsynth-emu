// A V-Synth project, read: see XtProject.h (v604).
#include "XtProject.h"
#include "XtFiles.h"
#include "XtPresetWaves.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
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
// A .w00's preset wave; false for a file that isn't a link
bool linkOfW00(const std::vector<uint8_t>& bytes, XtProjectWave& wave) {
    const auto link = xtWaveLinkRead(bytes.data(), bytes.size());
    if (link) wave.linkTo = link->number;
    return link.has_value();
}

// Each extension a project's wave may have, what its file is, and what reads it further (none: the extension says all).
// [MAN] The Librarian's import takes .wav, .aif, .aiff and .vpw and its project lists .w00 links (its file filters);
// [FW] the XT's project load picks its loader by them (HARDWARE_FIRMWARE.md {#wave-import-read})
struct WaveExtension {
    std::string_view extension;
    XtWaveKind kind;
    bool (*read)(const std::vector<uint8_t>&, XtProjectWave&);
};
constexpr std::array<WaveExtension, 5> kWaveExtensions { {
    { ".wav", XtWaveKind::xt, kindOfWav },
    { ".w00", XtWaveKind::link, linkOfW00 },
    { ".vpw", XtWaveKind::vpw, nullptr },
    { ".aif", XtWaveKind::plain, nullptr },
    { ".aiff", XtWaveKind::plain, nullptr },
} };

// A file's number where it is one of the project's, 1 … `most`
std::optional<int> numbered(const std::string& file, int most) {
    const auto slot = xtSlotOfName(file);
    return slot && *slot >= 1 && *slot <= most ? slot : std::nullopt;
}

// A project's patches or waves in the order it lists them: by number, then by file name
template <typename T> void sortBySlot(std::vector<T>& items) {
    std::ranges::sort(items, {}, [](const T& item) { return std::tie(item.slot, item.file); });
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
        wave.bytes = e.bytes;
        wave.kind = kind != kWaveExtensions.end() ? kind->kind : XtWaveKind::plain;
        const bool usable = slot && kind != kWaveExtensions.end()
                            && (!kind->read || kind->read(source.read(std::string(kWaveFolder), e.name), wave));
        if (usable) p.waves.push_back(std::move(wave));
        else p.others.push_back(inFolder(kWaveFolder, e.name));
    }
    sortBySlot(p.waves);
}

bool isDigit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
} // namespace

std::optional<int> xtSlotOfName(const std::string& fileName) {
    const std::string stem = fs::path(fileName).stem().string();
    const auto digits = static_cast<size_t>(kXtSlotDigits);
    if (stem.size() <= digits || stem[digits] != ' ') return std::nullopt;
    if (!std::all_of(stem.begin(), stem.begin() + kXtSlotDigits, isDigit)) return std::nullopt;
    int slot = 0;
    std::from_chars(stem.data(), stem.data() + kXtSlotDigits, slot);
    return slot;
}

std::string xtNameOfFile(const std::string& fileName) {
    const std::string stem = fs::path(fileName).stem().string();
    return xtSlotOfName(fileName) ? stem.substr(kXtSlotDigits + 1) : stem;
}

std::string xtSlotFileName(int slot, const std::string& name, const std::string& extension) {
    std::string digits = std::to_string(slot);
    if (digits.size() < static_cast<size_t>(kXtSlotDigits))
        digits.insert(0, static_cast<size_t>(kXtSlotDigits) - digits.size(), '0');
    return digits + " " + name + extension;
}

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

const XtProjectWave* xtProjectWaveAt(const XtProject& project, int slot) { return firstAtSlot(project.waves, slot); }

const XtProjectPatch* xtProjectPatchAt(const XtProject& project, int slot) {
    return firstAtSlot(project.patches, slot);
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
