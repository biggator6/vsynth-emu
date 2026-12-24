// The wave files the imports' checks make: XtImportTestWaves.h (v610; out of XtImportTestWaves.cpp in v810 for their
// other users, xt_vc2waves' import, Vc2WaveLibraryCheck.cpp, and xt_vc2synth's own waves, Vc2SynthWavesCheck.cpp).
#if defined(XT_FILES_MAIN) || defined(XT_VC2WAVES_MAIN) || defined(XT_VC2SYNTH_MAIN)
#include "XtImportTestWaves.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numbers>

namespace {
enum class Container { wav, aif };
// How a made file is spoiled: WAVX for WAVE, a data chunk saying twice the bytes it holds (v610: taken, measured), the
// file cut inside its fmt chunk or after its first chunk's tag, no bytes at all
enum class Spoil { none, notWave, longData, cutFmt, cutTag, empty };
// A file the check makes: its name, its container, channels, bits, rate, frames and a WAVE's format code, how it's
// spoiled, the .wav loader's answer for it as {#wave-import-read} reads it (none for an .aif, whose loader is unread, and
// for an extension no loader takes), and the name its record has once imported: xtLoadedName's 12 characters past an
// "NNN " number cut at the last '.', each character a name can't hold a '_', trailing spaces dropped as the save drops
// them (none where no loader takes it)
struct Row {
    const char* name;
    Container container;
    int channels, bits, rate, frames, format;
    Spoil spoil;
    std::optional<int> answer;
    const char* loaded;
};
constexpr int kPcm = 1, kFloat = 3;
// [FW] the .wav loader's answers (0x894939d0, {#wave-import-read}): 1 taken, -36 an empty file (v607), -38 channels not
// 1 or 2, -39 not PCM or not WAVE or bits not 8, 16, 24 or 32.  A file cut short (v610, measured): inside its fmt chunk
// -39, after its first chunk's tag -36 as an empty file, its tests unread [gap]
constexpr int kTaken = 1, kEmpty = -36, kChannels = -38, kFormat = -39;
constexpr std::array<Row, 20> kRows { {
    { "sine16 mono.wav", Container::wav, 1, 16, 44100, 4410, kPcm, Spoil::none, kTaken, "sine16 mono" },
    { "Stereo 24bit 48k.wav", Container::wav, 2, 24, 48000, 4800, kPcm, Spoil::none, kTaken, "Stereo 24bit" },
    { "8bit.22050.wav", Container::wav, 1, 8, 22050, 2205, kPcm, Spoil::none, kTaken, "8bit.22050" },
    { "032 thirtytwo.wav", Container::wav, 2, 32, 96000, 9600, kPcm, Spoil::none, kTaken, "thirtytwo" },
    { "Caf\xc3\xa9 ol\xc3\xa9.wav", Container::wav, 1, 16, 44100, 441, kPcm, Spoil::none, kTaken, "Caf__ ol__" },
    { "trailing   .wav", Container::wav, 1, 16, 32000, 3200, kPcm, Spoil::none, kTaken, "trailing" },
    { "UPPER.WAV", Container::wav, 2, 16, 44100, 441, kPcm, Spoil::none, kTaken, "UPPER" },
    { "three ch.wav", Container::wav, 3, 16, 44100, 441, kPcm, Spoil::none, kChannels, "three ch" },
    { "float.wav", Container::wav, 1, 32, 44100, 441, kFloat, Spoil::none, kFormat, "float" },
    { "twelve.wav", Container::wav, 1, 12, 44100, 441, kPcm, Spoil::none, kFormat, "twelve" },
    { "not a wave.wav", Container::wav, 1, 16, 44100, 441, kPcm, Spoil::notWave, kFormat, "not a wave" },
    { "long data.wav", Container::wav, 1, 16, 44100, 441, kPcm, Spoil::longData, kTaken, "long data" },
    { "cut fmt.wav", Container::wav, 1, 16, 44100, 441, kPcm, Spoil::cutFmt, std::nullopt, "cut fmt" },
    { "cut tag.wav", Container::wav, 1, 16, 44100, 441, kPcm, Spoil::cutTag, std::nullopt, "cut tag" },
    { "empty.wav", Container::wav, 1, 16, 44100, 441, kPcm, Spoil::empty, kEmpty, "empty" },
    { "notes.txt", Container::wav, 1, 16, 44100, 441, kPcm, Spoil::none, std::nullopt, nullptr },
    { "aiff stereo.aiff", Container::aif, 2, 16, 44100, 4410, kPcm, Spoil::none, std::nullopt, "aiff stereo" },
    { "aif mono 8.aif", Container::aif, 1, 8, 22050, 2205, kPcm, Spoil::none, std::nullopt, "aif mono 8" },
    { "aif 24 48k.aif", Container::aif, 2, 24, 48000, 4800, kPcm, Spoil::none, std::nullopt, "aif 24 48k" },
    { "aif three.aif", Container::aif, 3, 16, 44100, 441, kPcm, Spoil::none, std::nullopt, "aif three" },
} };
// [PUB] the RIFF WAVE and AIFF layouts: a WAVE's fmt chunk 16 bytes, an AIFF's COMM 18, its SSND's offset and block size
constexpr uint32_t kFmtBytes = 16, kCommBytes = 18, kSsndHead = 8;
// Where a WAVE cut inside its fmt chunk ends: RIFF's 12 bytes, fmt's head of 8, then 8 of its 16
constexpr size_t kCutAt = 12 + 8 + 8;
// Where a WAVE cut after its first chunk's tag ends: RIFF's 12 bytes and "fmt ", its size word not there
constexpr size_t kCutTagAt = 12 + 4;
// [PUB] an 80-bit extended number's exponent bias and its mantissa's top bit (an AIFF's rate)
constexpr int kExtendedBias = 16383, kMantissaTop = 63;
// The tone in every made file: 440 Hz at half scale, each channel a radian on
constexpr double kTone = 440.0, kScale = 0.5;

void appendNumber(std::vector<uint8_t>& out, uint64_t v, int bytes, bool big) {
    for (int k = 0; k < bytes; ++k) out.push_back(static_cast<uint8_t>(v >> (8 * (big ? bytes - 1 - k : k))));
}
void appendTag(std::vector<uint8_t>& out, const char* t) { out.insert(out.end(), t, t + 4); }

// A made file's sample of its 440 Hz tone at `frame` of channel `ch`, -1 … 1
double madeSine(const Row& r, int frame, int ch) {
    return kScale * std::sin(2.0 * std::numbers::pi * kTone * frame / r.rate + ch);
}

// One sample of `r` as its file holds it: a WAVE's 8 bits unsigned, an AIFF's signed; 12 bits in 16; a float's bits
void madeSample(std::vector<uint8_t>& out, const Row& r, int frame, int ch) {
    const double v = madeSine(r, frame, ch);
    const bool big = r.container == Container::aif;
    if (r.format == kFloat) return appendNumber(out, std::bit_cast<uint32_t>(static_cast<float>(v)), 4, big);
    const int width = (r.bits + 7) / 8, shift = width * 8 - r.bits;
    const double full = std::ldexp(1.0, r.bits - 1) - 1.0;
    const auto n = static_cast<int64_t>(std::lround(std::clamp(v * full, -full, full))) << shift;
    const int64_t offset = r.bits == 8 && !big ? 128 : 0;
    appendNumber(out, static_cast<uint64_t>(n + offset), width, big);
}

std::vector<uint8_t> madeSamples(const Row& r) {
    std::vector<uint8_t> out;
    for (int f = 0; f < r.frames; ++f)
        for (int ch = 0; ch < r.channels; ++ch) madeSample(out, r, f, ch);
    return out;
}

std::vector<uint8_t> madeWave(const Row& r) {
    if (r.spoil == Spoil::empty) return {};
    const std::vector<uint8_t> data = madeSamples(r);
    const auto size = static_cast<uint32_t>(data.size());
    const auto block = static_cast<uint32_t>(r.channels * ((r.bits + 7) / 8));
    std::vector<uint8_t> out;
    appendTag(out, "RIFF");
    appendNumber(out, 4 + 8 + kFmtBytes + 8 + size, 4, false);
    appendTag(out, r.spoil == Spoil::notWave ? "WAVX" : "WAVE");
    appendTag(out, "fmt ");
    appendNumber(out, kFmtBytes, 4, false);
    appendNumber(out, static_cast<uint32_t>(r.format), 2, false);
    appendNumber(out, static_cast<uint32_t>(r.channels), 2, false);
    appendNumber(out, static_cast<uint32_t>(r.rate), 4, false);
    appendNumber(out, static_cast<uint32_t>(r.rate) * block, 4, false);
    appendNumber(out, block, 2, false);
    appendNumber(out, static_cast<uint32_t>(r.bits), 2, false);
    appendTag(out, "data");
    appendNumber(out, r.spoil == Spoil::longData ? size * 2 : size, 4, false);
    out.insert(out.end(), data.begin(), data.end());
    if (r.spoil == Spoil::cutFmt) out.resize(kCutAt);
    if (r.spoil == Spoil::cutTag) out.resize(kCutTagAt);
    return out;
}

std::vector<uint8_t> madeAiff(const Row& r) {
    const std::vector<uint8_t> data = madeSamples(r);
    const auto size = static_cast<uint32_t>(data.size());
    const int e = std::bit_width(static_cast<uint32_t>(r.rate)) - 1;
    std::vector<uint8_t> out;
    appendTag(out, "FORM");
    appendNumber(out, 4 + 8 + kCommBytes + 8 + kSsndHead + size, 4, true);
    appendTag(out, "AIFF");
    appendTag(out, "COMM");
    appendNumber(out, kCommBytes, 4, true);
    appendNumber(out, static_cast<uint32_t>(r.channels), 2, true);
    appendNumber(out, static_cast<uint32_t>(r.frames), 4, true);
    appendNumber(out, static_cast<uint32_t>(r.bits), 2, true);
    appendNumber(out, static_cast<uint32_t>(kExtendedBias + e), 2, true);
    appendNumber(out, static_cast<uint64_t>(r.rate) << (kMantissaTop - e), 8, true);
    appendTag(out, "SSND");
    appendNumber(out, kSsndHead + size, 4, true);
    appendNumber(out, 0, 8, true);
    out.insert(out.end(), data.begin(), data.end());
    return out;
}
} // namespace

std::vector<XtImportTestWave> xtMadeTestWaves() {
    std::vector<XtImportTestWave> out;
    for (const Row& r : kRows) {
        auto bytes = r.container == Container::wav ? madeWave(r) : madeAiff(r);
        out.push_back({ r.name, std::make_shared<const std::vector<uint8_t>>(std::move(bytes)), r.answer,
                        r.loaded ? std::optional<std::string>(r.loaded) : std::nullopt, true });
    }
    return out;
}
#endif
