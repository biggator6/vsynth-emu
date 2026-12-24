// A wave loaded as the XT loads one: XtFwWaveLoad.h (v488).
#include "XtFwWaveLoad.h"
#include "XtFirmware.h"
#include "XtFwMachine.h"
#include <algorithm>

namespace xtfw {

namespace {
// [FW] the store's heap, made as the store's init makes it (0x894a0840 → 0x8949d990(&heap, bytes), 1 when made) but
// of the size its wave needs (storeBytesFor)
constexpr uint32_t kHeapInit = 0x8949d990, kStoreHeap = 0x89ce87e8, kMade = 1;
constexpr uint32_t kBlocksPerWave = 3;
// A plain .wav's fmt chunk: its tag, and in its body the rate and the bits of a sample
constexpr std::string_view kFmtTag = "fmt ";
constexpr size_t kFmtBody = 8, kFmtRate = 4, kFmtBits = 14, kFmtBytes = 16;
constexpr double kStoreRate = 44100.0, kStoreBits = 16.0;
// [FW] the edit screen's opening (wave), and what it stops first, answered: the voices' and the preview's (0x894d4180,
// 0x894a58d0)
struct EditOpening { uint32_t open, stopVoices, stopPreview; };
constexpr EditOpening kOpening { 0x8949f2e0, 0x894d4180, 0x894a58d0 };
// [FW] the override word every lookup of the store takes over the key it is given when 0 or more: -1, as the init
// leaves it
constexpr uint32_t kOverride = 0x89ce87f8, kNoOverride = 0xffffffff;
// [FW] a loader's answer to (path, key): taken when 0 or more, as the waves' walk (cmp/pz at 0x89496f64) and Import
// Files' dispatcher (0x8949714a) test it; the .wav loader answers 1, or 0 for an 8-bit file (v610: v488 took 1 alone),
// else the XT's refusal (-60 open, -35 the store full, -39 not PCM …)
constexpr int32_t kLoadedFrom = 0;
// [FW] the .vpw loader's third argument: 0 from both its callers (the waves' walk, 0x8949702e; Import Files, 0x89497234),
// which keep a .vpw's own encoding (its type, its vpfl); left as the harness's last call left r6, it came out LITE
// (v610).  The other loaders take two: (path, key)
constexpr uint32_t kLoaderThird = 0;
// [FW] its file calls, rom.2's wrappers: open (path, mode), stat (fd, buffer: the size at word 0), read (fd, buffer,
// count: the count read), seek (fd, offset, whence: 0 from the start, 1 from here; the new place, which it compares),
// close (fd).  Any fd but 100 and 200, the Z: and V: drives.  On every file here the loader seeks from where it is
// only: from the start is answered as the wrapper's contract says, unchecked
struct FileCalls { uint32_t open, stat, read, seek, close, fd; };
constexpr FileCalls kFile { 0x89484820, 0x894847d0, 0x894848b0, 0x89484970, 0x89484860, 3 };
// [FW] the kernel's the loader reaches: the store heap's lock and unlock, a path's base name (path: its name's
// address), a display text
struct LoaderKernel { uint32_t lock, unlock, baseName, display; };
constexpr LoaderKernel kKernel { 0x88008000, 0x88008010, 0x88008c90, 0x88008a90 };
constexpr uint32_t kPathAt = kSamp + 0x200;   // where the harness puts the path
// [HW] the XT's word at address 0x10, in its boot flash: the vpfl's builder (0x894a06d0) reads each block's size
// through the entry's pointer unchecked, so for a block the wave has none of it reads this, 9 in every vpfl the XT
// wrote for a SOLO wave with no vmdl (the user's project, analysis/projects/Emu_test.prj).  Mapped for every load
// (v607, out of XtFwWaveFile.cpp): the loader writes there too (0x894a22ec, on Emu_test.prj's later copies of 391 …)
constexpr uint32_t kLowPage = 0, kLowPageBytes = 0x1000, kLowWord = 0x10, kLowWordIs = 9;

void answerLoaderKernel(Sh4& c, const WaveIn& in) {
    const size_t sep = in.path.find_last_of("\\/:");
    const uint32_t name = sep == std::string::npos ? 0 : (uint32_t)sep + 1;
    c.hook(kKernel.lock, [](Sh4& s) { s.ret(0); });
    c.hook(kKernel.unlock, [](Sh4& s) { s.ret(0); });
    c.hook(kKernel.baseName, [name](Sh4& s) { s.ret(s.r[4] + name); });
    c.hook(kKernel.display, [](Sh4& s) { s.ret(0); });
}
} // namespace

void answerReads(Sh4& c, WaveIn& in) {
    const auto size = (uint32_t)in.bytes.size();
    c.hook(kFile.open, [](Sh4& s) { s.ret(kFile.fd); });
    c.hook(kFile.stat, [size](Sh4& s) {
        s.wr32(s.r[5], size);
        s.ret(0);
    });
    c.hook(kFile.read, [&in, size](Sh4& s) {
        const uint32_t n = std::min<uint32_t>(s.r[6], size - std::min(in.at, size));
        if (n > 0) s.write(s.r[5], in.bytes.data() + in.at, n);
        in.at += n;
        s.ret(n);
    });
    c.hook(kFile.seek, [&in](Sh4& s) {
        in.at = (s.r[6] == 0 ? 0 : in.at) + s.r[5];
        s.ret(in.at);
    });
    c.hook(kFile.close, [](Sh4& s) { s.ret(0); });
}

std::optional<uint32_t> loaderFor(std::string_view extension) {
    const auto at = std::ranges::find(kLoaders, extension, &Loader::extension);
    return at != kLoaders.end() ? std::optional<uint32_t>(at->at) : std::nullopt;
}

uint32_t storeBytesFor(const std::vector<uint8_t>& wave, std::size_t edited) {
    double bytes = static_cast<double>(wave.size());
    const auto fmt = std::search(wave.begin(), wave.end(), kFmtTag.begin(), kFmtTag.end());
    if (static_cast<size_t>(wave.end() - fmt) >= kFmtBody + kFmtBytes) {
        const auto body = fmt + kFmtBody;
        const uint32_t rate = body[kFmtRate] | body[kFmtRate + 1] << 8 | body[kFmtRate + 2] << 16;
        const int bits = body[kFmtBits];
        if (rate > 0 && bits > 0) bytes *= kStoreRate / rate * (kStoreBits / bits);
    }
    const double wanted = kBlocksPerWave * (bytes + static_cast<double>(edited));
    return static_cast<uint32_t>(std::clamp(wanted, double(kStoreHeapBytes), double(kStoreHeapMost)));
}

bool makeStore(Sh4& c, std::string* why, uint32_t heapBytes) {
    c.mapRam(kLowPage, kLowPageBytes);
    c.wr32(kLowWord, kLowWordIs);
    c.wr32(kOverride, kNoOverride);
    uint32_t made = 0;
    if (c.call(kHeapInit, { kStoreHeap, heapBytes }, kStack, &made) && made == kMade) return true;
    if (why) *why = "the store's heap wasn't made: " + c.error();
    return false;
}

bool loadIntoStore(Sh4& c, WaveIn& in, uint32_t key, std::string* why, uint32_t heapBytes) {
    return makeStore(c, why, heapBytes) && loadBeside(c, in, key, why);
}

bool loadBeside(Sh4& c, WaveIn& in, uint32_t key, std::string* why) {
    answerReads(c, in);
    answerLoaderKernel(c, in);
    c.write(kPathAt, in.path.c_str(), in.path.size() + 1);
    uint32_t loaded = 0;
    const bool ran = c.call(in.loader, { kPathAt, key, kLoaderThird }, kStack, &loaded);
    if (ran && static_cast<int32_t>(loaded) >= kLoadedFrom) return true;
    if (why) *why = c.error().empty() ? "the XT's loader refuses it: " + std::to_string((int32_t)loaded)
                                      : "the XT's loader failed: " + c.error();
    return false;
}

std::unique_ptr<Machine> machineHolding(WaveIn& in, uint32_t key, std::string* why, std::size_t edited) {
    const uint32_t heapBytes = storeBytesFor(in.bytes, edited);
    auto m = std::make_unique<Machine>(xtFwRomPath(), (in.bytes.size() + edited) / 2, heapBytes - kStoreHeapBytes);
    if (!m->ok) {
        if (why) *why = "no firmware image";
        return nullptr;
    }
    if (!loadIntoStore(m->cpu, in, key, why, heapBytes)) return nullptr;
    return m;
}

bool openForEdit(Sh4& c, uint32_t wave, std::string* why) {
    c.hook(kOpening.stopVoices, [](Sh4& s) { s.ret(0); });
    c.hook(kOpening.stopPreview, [](Sh4& s) { s.ret(0); });
    if (c.call(kOpening.open, { wave }, kStack)) return true;
    if (why) *why = "the wave wouldn't open for editing: " + c.error();
    return false;
}

} // namespace xtfw
