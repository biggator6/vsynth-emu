// xt_vc2waves' fifth part (v810): the VC-2's wave library as files (Vc2WaveLibrary) against rom.4's own Wave menu.  The
// disk image's folder read and loaded again must be the plain load, byte for byte.  Then wave files made of each kind
// (XtMadeWaves.cpp), each imported at an empty number by rom.4's Import screen's routine (0x8934a280) on the plain
// load's machine, and the port's library with them all: the files refused must be the same, with the same answers, and every
// Wave Number must hold the same wave (its name, its set, its four chunks).  Then drawn copies, moves, exchanges and
// deletes, rom.4's (0x893526e0, 0x89352950, 0x89352bc0, 0x89352ec0; a number in use emptied first, as the XT does on
// EXECUTE) against the library's, every number compared after the library's own load.  Last, more waves than the pool
// holds: the ones past its room left out, and said.  XT_VC2WAVES_MAIN only.
#ifdef XT_VC2WAVES_MAIN
#include "Vc2WaveLibrary.h"
#include "Vc2WavesCheck.h"
#include "XtFiles.h"
#include "XtImportTestWaves.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <random>

namespace {
// [FW] the kernel's opendir's stub, the Import screen's routine (a folder's handle, its entry, the number), the
// start-up load's state and the load it ends with, and the menu's four tools on two keys
constexpr uint32_t kOpenFolder = 0x893369c0, kImport = 0x8934a280, kLoadState = 0x8934d2a0, kLoad = 0x8934d2d0;
constexpr uint32_t kDelete = 0x89352ec0;
constexpr uint32_t kPathAt = 0x8C0F3000, kStateAt = 0x8C0F1100;   // in the load's RAM, as Vc2WaveBoot.cpp keeps them
constexpr uint32_t kFirstKey = 2999;                              // [FW] a number's key less the number
constexpr uint64_t kSteps = 3'000'000'000ull;
constexpr const char* kImportFolder = "C:\\Import\\";   // [FW] the routine puts a file's name straight after it
constexpr int32_t kInUse = -2, kNoRoom = -35;   // [FW] a tool's answer for a number in use, the pool's for no room
constexpr int kRounds = 3, kToolsARound = 24, kDrawnNumbers = 90;
constexpr int kBigWaves = 4, kBigSeconds = 20;
constexpr uint32_t kChunkSlots[] = { 0x28, 0x2c, 0x30, 0x34 };   // [FW] vpsc, vpno, vplp, vpdt
constexpr uint32_t kChunkData = 28, kChunkLength = 0x10;

// A tool: rom.4's routine on the two keys, the one it goes to first, and the library's
struct Tool {
    const char* what;
    uint32_t at;
    bool (Vc2WaveLibrary::*mine)(int, int);
};
constexpr std::array<Tool, 3> kTools { { { "copy", 0x893526e0, &Vc2WaveLibrary::copy },
                                         { "move", 0x89352950, &Vc2WaveLibrary::move },
                                         { "exchange", 0x89352bc0, &Vc2WaveLibrary::exchange } } };

// The disk image's files with a folder of waves to import beside them
class ImportFiles final : public Vc2BootFiles {
public:
    explicit ImportFiles(const Vc2BootFiles& real) : real_(real) {}
    std::vector<XtImportTestWave> waves;
    bool file(const std::string& path, std::vector<uint8_t>& out) const override {
        if (!path.starts_with(kImportFolder)) return real_.file(path, out);
        const std::string name = path.substr(std::strlen(kImportFolder));
        const auto w = std::ranges::find(waves, name, &XtImportTestWave::name);
        if (w == waves.end()) return false;
        out = *w->bytes;
        return true;
    }
    bool folder(const std::string& path, std::vector<Vc2BootEntry>& out) const override {
        if (path != kImportFolder) return real_.folder(path, out);
        for (const XtImportTestWave& w : waves) out.push_back({ w.name, {}, 0x20, (uint32_t)w.bytes->size() });
        return true;
    }

private:
    const Vc2BootFiles& real_;
};

// What a Wave Number holds, whatever addresses it lies at
struct Held {
    uint32_t loaded = 0;
    int32_t set = 0;
    std::string name;
    std::array<std::vector<uint8_t>, std::size(kChunkSlots)> chunks;
    bool operator==(const Held&) const = default;
};
Held heldAt(const Vc2LoadedWaves& w, int number) {
    const uint32_t key = kFirstKey + (uint32_t)number, record = w.store.recordOf(key, w);
    // [FW] a Move leaves a record of nothing where the wave was (0x89353b40), whose set is none by -2, not no record's -1
    Held h { w.store.loadedRecord(key, w) != 0, std::max(w.store.setIndex(key, w), -1), {}, {} };
    if (record == 0 || (h.loaded == 0 && h.set < 0)) return h;   // its name, too, is whatever was there
    h.name = vc2RecordName(record, w);
    if (h.loaded == 0) return h;
    for (size_t k = 0; k < h.chunks.size(); ++k) {
        const uint32_t chunk = w.pool.word(record + kChunkSlots[k]);
        h.chunks[k].resize(chunk == 0 ? 0 : w.pool.word(chunk + kChunkLength));
        for (uint32_t i = 0; i < h.chunks[k].size(); ++i) h.chunks[k][i] = w.pool.byte(chunk + kChunkData + i);
    }
    return h;
}

// The two sides' numbers, one past the last included
std::string numbersDifference(const Vc2LoadedWaves& mine, const Vc2LoadedWaves& theirs, long& held) {
    for (int n = 1; n <= Vc2WaveLibrary::kNumbers + 1; ++n) {
        const Held a = heldAt(mine, n), b = heldAt(theirs, n);
        const auto said = [](const Held& h) {
            return "'" + h.name + "' (loaded " + std::to_string(h.loaded) + ", set " + std::to_string(h.set) + ", " +
                   std::to_string(h.chunks.back().size()) + " bytes)";
        };
        if (a != b) return "number " + std::to_string(n) + ": " + said(a) + ", rom.4's " + said(b);
        held += !a.name.empty();
    }
    return "";
}

// The waves a check imports: each made file an import takes, by the name its record has, so no number or accent in one
std::vector<XtImportTestWave> importedWaves() {
    std::vector<XtImportTestWave> out;
    for (XtImportTestWave w : xtMadeTestWaves()) {
        if (!w.loaded) continue;
        w.name = *w.loaded + w.name.substr(w.name.rfind('.'));
        out.push_back(std::move(w));
    }
    return out;
}

struct Side {   // rom.4's machine after the plain load, and the port's library
    const std::string& rom4;
    const Vc2BootFiles& disk;
    Vc2WaveBoot& boot;
    Vc2WaveLibrary library;
    Vc2WavesTally& tally;
    long held = 0;
};

int32_t called(Side& s, uint32_t at, std::initializer_list<uint32_t> args) {
    uint32_t r0 = 0;
    const bool ok = s.boot.cpu().call(at, args, Vc2WaveBoot::kStack, &r0, kSteps);
    s.tally.outcome(ok ? "" : "rom.4's faults: " + s.boot.cpu().error(), "a call");
    return (int32_t)r0;
}

// The library's own load against rom.4's machine as it stands, what it leaves out given back
std::vector<Vc2WaveLeftOut> compared(Side& s, const std::string& where) {
    std::vector<Vc2WaveLeftOut> left;
    std::string why;
    Vc2LoadedWaves mine, theirs;
    const bool loaded = vc2LoadLibrary(s.rom4, s.disk, s.library, mine, left, &why);
    s.boot.take(theirs);
    s.tally.outcome(loaded ? numbersDifference(mine, theirs, s.held) : why, where);
    return left;
}

// Every wave imported on both sides; how many rom.4 refuses
long importsPart(Side& s, const std::vector<XtImportTestWave>& waves) {
    s.boot.cpu().write(kPathAt, kImportFolder, std::strlen(kImportFolder) + 1);
    const auto folder = (uint32_t)called(s, kOpenFolder, { kPathAt });
    std::vector<std::pair<int, int32_t>> refused;
    for (uint32_t k = 0; k < waves.size(); ++k) {
        const int number = *s.library.firstEmpty();
        const int32_t answer = called(s, kImport, { folder, k, (uint32_t)number });
        if (answer < 0) refused.push_back({ number, answer });
        s.tally.outcome(s.library.put(number, { " " + waves[k].name, waves[k].bytes }) ? "" : "not put", "a put");
    }
    called(s, kLoadState, { kStateAt });
    s.tally.outcome(called(s, kLoad, { kStateAt }) >= 0 ? "" : "rom.4's load refuses", "the load after the imports");
    std::vector<std::pair<int, int32_t>> mine;
    for (const Vc2WaveLeftOut& l : compared(s, "the imports")) mine.push_back({ l.number, l.answer.value_or(0) });
    s.tally.outcome(mine == refused ? "" : std::to_string(mine.size()) + " left out, rom.4's " +
                                               std::to_string(refused.size()), "the refusals");
    return (long)refused.size();
}

// A drawn tool on both sides; rom.4's asks before it empties a number in use, and is told to
void toolDrawn(Side& s, std::mt19937& rng) {
    const auto number = [&rng] { return (int)(rng() % kDrawnNumbers) + 1; };
    const int from = number(), to = number();
    if (from == to) return;
    const uint32_t a = kFirstKey + (uint32_t)from, b = kFirstKey + (uint32_t)to;
    const size_t which = rng() % (kTools.size() + 1);
    if (which == kTools.size()) {
        called(s, kDelete, { a });
        s.library.remove(from);
        return;
    }
    const Tool& t = kTools[which];
    int32_t answer = called(s, t.at, { b, a });
    if (answer == kInUse) {
        called(s, kDelete, { b });
        answer = called(s, t.at, { b, a });
    }
    const bool mine = (s.library.*t.mine)(from, to);
    s.tally.outcome(mine == (answer >= 0) ? "" : "rom.4's gives " + std::to_string(answer),
                    std::string(t.what) + " " + std::to_string(from) + " to " + std::to_string(to));
}

// A long stereo wave, a made file's head on silence
std::shared_ptr<const std::vector<uint8_t>> bigWave(const std::vector<XtImportTestWave>& waves) {
    constexpr size_t kHead = 44, kRiffSize = 4, kDataSize = 40;   // [PUB] the RIFF WAVE layout, fmt 16 bytes
    std::vector<uint8_t> bytes = *std::ranges::find(waves, "UPPER.WAV", &XtImportTestWave::name)->bytes;
    const uint32_t data = 44100u * 4u * kBigSeconds;
    bytes.assign(bytes.begin(), bytes.begin() + (long)kHead);
    for (uint32_t k = 0; k < 4; ++k) {
        bytes[kRiffSize + k] = (uint8_t)((data + kHead - 8) >> (8 * k));
        bytes[kDataSize + k] = (uint8_t)(data >> (8 * k));
    }
    bytes.resize(kHead + data);
    return std::make_shared<const std::vector<uint8_t>>(std::move(bytes));
}

// More waves than the pool has room for: the first ones kept, the rest left out for want of room
std::string roomDifference(const std::string& rom4, const Vc2BootFiles& disk, Vc2WaveLibrary library,
                           const std::vector<XtImportTestWave>& waves, size_t& kept) {
    const auto big = bigWave(waves);
    const int first = *library.firstEmpty();
    for (int k = 0; k < kBigWaves; ++k)
        if (!library.put(first + k, { " big.wav", big })) return "not put";
    std::vector<Vc2WaveLeftOut> left;
    Vc2LoadedWaves out;
    std::string why;
    if (!vc2LoadLibrary(rom4, disk, library, out, left, &why)) return why;
    kept = kBigWaves - left.size();
    if (left.empty() || kept == 0) return std::to_string(kept) + " kept";
    if (!std::ranges::all_of(left, [](const Vc2WaveLeftOut& l) { return l.answer == kNoRoom; })) return "the answers";
    for (int k = 0; k < kBigWaves; ++k)
        if ((heldAt(out, first + k).loaded != 0) != (k < (int)kept)) return "which are kept";
    return "";
}

// Search Empty ([MAN] p. 34): the lowest number with nothing at it, and none when all are taken (v815)
std::string emptyDifference(Vc2WaveLibrary library) {
    if (Vc2WaveLibrary().firstEmpty() != 1) return "not 1 in an empty library";
    for (int n = 1; n <= Vc2WaveLibrary::kNumbers; ++n) library.put(n, { " full.wav", {} });
    if (library.firstEmpty()) return "one found in a full library";
    for (const int n : { Vc2WaveLibrary::kNumbers, 1 })
        if (!library.remove(n) || library.firstEmpty() != n) return "not " + std::to_string(n) + ", just emptied";
    return "";
}

// The factory's library as a folder against the disk image's own: a file a name, its size the disk's
std::string folderDifference(const Vc2BootFiles& disk, const Vc2WaveLibrary& factory) {
    constexpr const char* kFolder = "A:\\Internal.vc2\\Wave";   // [FW] the project's Wave folder
    std::vector<Vc2BootEntry> mine, theirs;
    if (!Vc2LibraryBootFiles(disk, factory).folder(kFolder, mine) || !disk.folder(kFolder, theirs)) return "none";
    for (const Vc2BootEntry& e : mine) {
        const auto same = std::ranges::find(theirs, e.name, &Vc2BootEntry::name);
        if (same == theirs.end() || same->size != e.size) return e.name + ", " + std::to_string(e.size) + " bytes";
    }
    return mine.size() == factory.files().size() ? "" : std::to_string(mine.size()) + " files";
}
} // namespace

long vc2WaveLibraryPart(const std::string& rom4, const Vc2Run& run, const Vc2BootFiles& disk) {
    Vc2WavesTally tally { "the library" };
    ImportFiles files(disk);
    files.waves = importedWaves();
    Vc2WaveBoot boot(rom4, files);
    std::string why;
    const bool loaded = boot.start(&why) && boot.initialize(&why) && boot.load(&why);
    Side s { rom4, disk, boot, {}, tally };
    tally.outcome(loaded ? "" : why, "the load");
    tally.outcome(s.library.read(disk) ? "" : "no Wave folder", "the folder");
    if (!loaded || tally.different != 0) return tally.say("checks");
    const Vc2WaveLibrary factory = s.library;
    tally.outcome(compared(s, "the factory's").empty() && s.library == factory ? "" : "left out", "the factory's");
    tally.outcome(folderDifference(disk, factory), "the folder's list");
    tally.outcome(emptyDifference(factory), "Search Empty");
    const long refused = importsPart(s, files.waves);
    std::mt19937 rng((uint32_t)run.seed);
    for (int round = 0; round < kRounds && !tally.stopped; ++round) {
        for (int k = 0; k < kToolsARound; ++k) toolDrawn(s, rng);
        tally.outcome(compared(s, "round " + std::to_string(round)).empty() ? "" : "left out", "a round's load");
    }
    size_t kept = 0;
    if (!tally.stopped) tally.outcome(roomDifference(rom4, disk, factory, files.waves, kept), "the room");
    return tally.say("checks: " + std::to_string(files.waves.size()) + " imports, " + std::to_string(refused) +
                     " refused; " + std::to_string(kRounds * kToolsARound) + " tools; " + std::to_string(s.held) +
                     " numbers held; " + std::to_string(kept) + " long ones kept of " +
                     std::to_string(kBigWaves));
}
#endif
