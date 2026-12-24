// The VC-2's wave library as files: see Vc2WaveLibrary.h (v810).  Checked by xt_vc2waves (Vc2WaveLibraryCheck.cpp).
#include "Vc2WaveLibrary.h"
#include "XtProject.h"
#include <algorithm>
#include <array>
#include <iterator>
#include <ranges>

namespace {
constexpr const char* kWaveFolder = "A:\\Internal.vc2\\Wave";   // [FW] the project's path (0x89342cb0) and its folder
constexpr const char* kLinkExtension = ".w02";                  // [FW] 0x89349d00
constexpr size_t kDigits = 3;                                   // [FW] 0x89345b60: "NNN", then ' ' or '_'
constexpr uint8_t kArchive = 0x20;                              // [PUB] FAT's attribute of a plain file
// [FW] the loaders' answers in words ({#vc2-own-waves}): the .wav loader's 0x89345d70, the pool's
struct Answer {
    int32_t gives;
    const char* why;
};
constexpr std::array<Answer, 4> kAnswers { {
    { -35, "no room left in the VC-2's 32 MB of wave memory" },
    { -36, "it is cut short or empty" },
    { -38, "it isn't mono or stereo" },
    { -39, "it isn't PCM of 8, 16, 24 or 32 bits" },
} };

bool numbered(int number) { return number >= 1 && number <= Vc2WaveLibrary::kNumbers; }

// The path less its last '\', and that folder's file; the folder alone where a path ends in one
std::pair<std::string, std::string> parted(const std::string& path) {
    const size_t slash = path.rfind('\\');
    if (slash == std::string::npos) return { path, "" };
    return { path.substr(0, slash), path.substr(slash + 1) };
}

bool isWaveFolder(const std::string& path) {
    return xtCaselessSame(path.ends_with('\\') ? path.substr(0, path.size() - 1) : path, kWaveFolder);
}

std::string refusedWhy(const std::optional<int32_t>& answer) {
    if (!answer) return "rom.4's loader can't read it";
    const auto known = std::ranges::find(kAnswers, *answer, &Answer::gives);
    return known != kAnswers.end() ? known->why : "rom.4's loader refuses it (" + std::to_string(*answer) + ")";
}

// The number a load that failed is laid to: the file refused, or for want of room the user's last; none for neither
std::optional<int> blamed(const Vc2WaveRefusal& refusal, const Vc2WaveLibrary& library) {
    if (refusal.at == Vc2WaveRefusal::At::room) {
        const auto last = std::ranges::find_if(library.files() | std::views::reverse,
                                               [](const auto& f) { return !f.second.link(); });
        return last == library.files().rend() ? std::nullopt : std::optional(last->first);
    }
    const auto [folder, name] = parted(refusal.path);
    if (refusal.at != Vc2WaveRefusal::At::file || !isWaveFolder(folder)) return std::nullopt;
    const std::optional<int> number = xtSlotOfName(name);
    return number && library.at(*number) ? number : std::nullopt;
}
} // namespace

bool Vc2LibraryFile::link() const {
    const size_t dot = rest.rfind('.');
    return dot != std::string::npos && xtCaselessSame(rest.substr(dot), kLinkExtension);
}

std::string Vc2LibraryFile::name() const {
    return rest.empty() ? rest : rest.substr(1, rest.rfind('.') - 1);
}

bool Vc2LibraryFile::operator==(const Vc2LibraryFile& o) const {
    return rest == o.rest && (bytes == o.bytes || (bytes && o.bytes && *bytes == *o.bytes));
}

bool Vc2WaveLibrary::read(const Vc2BootFiles& files) {
    std::vector<Vc2BootEntry> entries;
    if (!files.folder(kWaveFolder, entries)) return false;
    files_.clear();
    for (const Vc2BootEntry& e : entries) {
        const std::optional<int> number = xtSlotOfName(e.name);
        std::vector<uint8_t> bytes;
        if (!number || at(*number) || !files.file(std::string(kWaveFolder) + "\\" + e.name, bytes)) continue;
        put(*number, { e.name.substr(kDigits), std::make_shared<const std::vector<uint8_t>>(std::move(bytes)) });
    }
    return true;
}

const Vc2LibraryFile* Vc2WaveLibrary::at(int number) const {
    const auto f = files_.find(number);
    return f == files_.end() ? nullptr : &f->second;
}

bool Vc2WaveLibrary::own(int number) const {
    const Vc2LibraryFile* f = at(number);
    return f && !f->link();
}

std::string Vc2WaveLibrary::fileName(int number) const {
    const Vc2LibraryFile* f = at(number);
    return f ? xtSlotFileName(number, "", "").substr(0, kDigits) + f->rest : std::string();
}

std::optional<int> Vc2WaveLibrary::firstEmpty() const {
    const auto numbers = std::views::iota(1, kNumbers + 1);
    const auto empty = std::ranges::find_if(numbers, [this](int n) { return at(n) == nullptr; });
    return empty == numbers.end() ? std::nullopt : std::optional(*empty);
}

bool Vc2WaveLibrary::put(int number, Vc2LibraryFile file) {
    if (!numbered(number)) return false;
    files_[number] = std::move(file);
    return true;
}

bool Vc2WaveLibrary::copy(int from, int to) {
    const Vc2LibraryFile* f = at(from);
    return f && from != to && put(to, *f);
}

bool Vc2WaveLibrary::move(int from, int to) { return copy(from, to) && remove(from); }

bool Vc2WaveLibrary::exchange(int from, int to) {
    if (!at(to)) return move(from, to);
    if (!at(from) || from == to) return false;
    std::swap(files_[from], files_[to]);
    return true;
}

bool Vc2WaveLibrary::remove(int number) { return files_.erase(number) != 0; }

bool Vc2LibraryBootFiles::file(const std::string& path, std::vector<uint8_t>& out) const {
    const auto [folder, name] = parted(path);
    if (!isWaveFolder(folder)) return base_.file(path, out);
    const std::optional<int> number = xtSlotOfName(name);
    if (!number || !xtCaselessSame(library_.fileName(*number), name)) return false;
    out = *library_.at(*number)->bytes;
    return true;
}

bool Vc2LibraryBootFiles::folder(const std::string& path, std::vector<Vc2BootEntry>& out) const {
    if (!isWaveFolder(path)) return base_.folder(path, out);
    out.clear();
    for (const auto& [number, f] : library_.files())
        out.push_back({ library_.fileName(number), {}, kArchive, static_cast<uint32_t>(f.bytes->size()) });
    return true;
}

bool vc2LoadLibrary(const std::string& rom4, const Vc2BootFiles& base, Vc2WaveLibrary& library, Vc2LoadedWaves& out,
                    std::vector<Vc2WaveLeftOut>& left, std::string* why) {
    for (;;) {   // each turn leaves one file out, so it ends
        const Vc2LibraryBootFiles files(base, library);
        Vc2WaveBoot boot(rom4, files);
        if (!boot.start(why) || !boot.initialize(why)) return false;
        if (boot.load(why)) {
            boot.take(out);
            return true;
        }
        const std::optional<int> number = blamed(boot.refusal(), library);
        if (!number) return false;
        const std::optional<int32_t> answer = boot.refusal().answer;
        left.push_back({ *number, library.fileName(*number), answer, refusedWhy(answer) });
        library.remove(*number);
    }
}
