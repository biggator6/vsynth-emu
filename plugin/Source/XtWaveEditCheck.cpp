// xt_waveedit (v726; XtFwWaveEdit.h), XT_WAVEEDIT_MAIN only: the sample edits.  Each of the twelve functions run by
// rom.2 on seeded mono and stereo waves, regions, loops and clipboards, held to the law in our own words
// (XtWaveEditLaw.h): the samples, both loops, the points, the clipboard, Region's wave, or the refusal; Truncate held to
// the one a saved wave has (XtFwWaveFile, v487); each function on a wave of each encode, which all but Copy and Region
// drop; the shortest results; and a take of five minutes in stereo saved and edited.  `xt_waveedit <rom> [cases]
// [seed]`; XT_WAVEEDIT_FIRST=1 says where each differs, XT_WAVEEDIT_STOP=1 stops at the first.
#ifdef XT_WAVEEDIT_MAIN
#include "XtFirmware.h"
#include "XtFwWaveFile.h"
#include "XtHarnessRun.h"
#include "XtWaveEditLaw.h"
#include <array>
#include <cmath>
#include <cstring>
#include <random>

namespace {
constexpr int kLongSeconds = 300, kRate = 44100;
constexpr std::array<int, 3> kEncodes { 1, 3, 5 };   // SOLO, BACKING, ENSEMBLE
constexpr int kMostMoved = 2;   // of a sample, by the bands' sum rounded: a band wave opened isn't the wave encoded
constexpr long kLeastFrames = 40, kMostFrames = 2000, kShortestLoop = 16;
using Rng = std::mt19937;

long between(Rng& r, long from, long to) {
    return std::uniform_int_distribution<long>(from, to)(r);
}

// A plain 16-bit 44.1 kHz .wav of `pcm`
std::vector<uint8_t> plainWav(const std::vector<int16_t>& pcm, int channels) {
    constexpr uint32_t kHead = 44, kFmtBytes = 16, kPcmFormat = 1;
    const auto data = static_cast<uint32_t>(pcm.size() * sizeof(int16_t));
    const uint32_t frameBytes = static_cast<uint32_t>(channels) * 2;
    std::vector<uint8_t> file(kHead + data);
    const std::array<uint32_t, 11> words { 0x46464952, kHead - 8 + data, 0x45564157, 0x20746d66, kFmtBytes,
                                           kPcmFormat | static_cast<uint32_t>(channels) << 16, kRate,
                                           kRate * frameBytes, frameBytes | 16u << 16, 0x61746164, data };
    std::memcpy(file.data(), words.data(), kHead);
    if (data > 0) std::memcpy(file.data() + kHead, pcm.data(), data);
    return file;
}

// Noise at a peak of its own, a power of two's for some, and now and then a -32768
XtLawWave drawnWave(Rng& r, long least, long most) {
    const int channels = static_cast<int>(between(r, 1, 2));
    std::vector<int16_t> pcm(static_cast<size_t>(between(r, least, most) * channels));
    const long peak = between(r, 0, 2) == 0 ? 1L << between(r, 4, 14) : between(r, 1, 32767);
    for (int16_t& s : pcm) s = static_cast<int16_t>(between(r, -peak, peak));
    if (between(r, 0, 5) == 0) pcm[static_cast<size_t>(between(r, 0, static_cast<long>(pcm.size()) - 1))] = -32768;
    return xtLawWave(channels, std::move(pcm));
}

XtLawSpan drawnLoop(Rng& r, long last) {
    const long start = between(r, 0, last - kShortestLoop);
    return { start, between(r, start + kShortestLoop, last) };
}

XtLawCase drawnCase(Rng& r, XtWaveFunction f) {
    XtLawCase c;
    c.wave = drawnWave(r, kLeastFrames, kMostFrames);
    const long last = c.wave.last();
    c.wave.forward = drawnLoop(r, last);
    c.wave.backward = drawnLoop(r, last);
    c.op.function = f;
    c.op.from = between(r, 1, last);   // never the whole wave: a Cut of it leaves none to write
    c.op.to = between(r, 0, 9) == 0 ? between(r, 0, last) : between(r, c.op.from, last);
    c.op.current = between(r, 0, last);
    c.op.value = static_cast<int>(f == XtWaveFunction::normalize ? between(r, 0, 120) : between(r, 0, kMostFrames));
    if (between(r, 0, 11) == 0) c.op.value = 0;
    if (between(r, 0, 7) != 0) c.clipboard = drawnWave(r, 20, 800);
    if (between(r, 0, 1) == 0) c.other = drawnWave(r, 20, 800);
    return c;
}

XtWaveLoops writtenLoops(const XtLawWave& w) {
    return { w.forward.start, w.forward.end, w.backward.end, w.backward.start };
}

std::vector<uint8_t> lawWaveFile(const XtLawWave& w, std::optional<XtWaveEncode> encode = std::nullopt) {
    std::vector<uint8_t> file;
    const XtWaveEdits edits { std::nullopt, writtenLoops(w), std::move(encode) };
    xtFwWaveFile(plainWav(w.pcm, w.channels), file, nullptr, edits);
    return file;
}

std::optional<std::vector<uint8_t>> lawWaveFile(const std::optional<XtLawWave>& w) {
    return w ? std::optional(lawWaveFile(*w)) : std::nullopt;
}

const std::vector<uint8_t>* orNone(const std::optional<std::vector<uint8_t>>& file) {
    return file ? &*file : nullptr;
}

std::string shown(const XtLawWave& w) {
    std::string out = std::to_string(w.frames()) + " frames of " + std::to_string(w.channels) + ", loops";
    for (const long point : { w.forward.start, w.forward.end, w.backward.start, w.backward.end })
        out += " " + std::to_string(point);
    return out;
}

// How a file differs from the LITE wave it should be; empty when it is it
std::string waveDiffers(const std::vector<uint8_t>& file, const XtLawWave& want) {
    XtWaveFile f;
    std::string why;
    if (!xtWaveRead(file.data(), file.size(), f, &why)) return "unread: " + why + ", " + std::to_string(file.size());
    if (f.encodeType != 0) return "not LITE";
    const auto span = [](int64_t from, int64_t to) {
        return XtLawSpan { static_cast<long>(from), static_cast<long>(to) };
    };
    const XtLawWave got { f.channels, f.pcm, span(f.loopStart, f.loopEnd), span(f.bwdStart, f.bwdEnd) };
    if (got == want) return {};
    if (got.pcm.size() != want.pcm.size() || got.pcm == want.pcm) return shown(got) + ", not " + shown(want);
    const auto first = std::mismatch(got.pcm.begin(), got.pcm.end(), want.pcm.begin());
    return "sample " + std::to_string(first.first - got.pcm.begin()) + " of " + std::to_string(got.pcm.size()) +
           " is " + std::to_string(*first.first) + ", not " + std::to_string(*first.second);
}

std::string otherDiffers(const std::optional<std::vector<uint8_t>>& file, const std::optional<XtLawWave>& want) {
    if (file.has_value() != want.has_value()) return file ? "one it shouldn't have" : "none";
    return file ? waveDiffers(*file, *want) : std::string();
}

struct EditTally {
    long cases = 0, different = 0, refused = 0, truncated = 0, encoded = 0, longTakes = 0;
    int moved = 0;   // the most a sample of a band wave opened for editing is off the wave encoded
    bool failed = false;
};

// Whether a function leaves the wave, and so its encode, as it was
bool leavesWave(XtWaveFunction f) {
    return f == XtWaveFunction::copy || f == XtWaveFunction::region;
}

// One case on `wave`, c.wave's file, which holds `encode`: empty when rom.2 and the law agree, else what doesn't
std::string caseDiffers(const XtLawCase& c, const std::vector<uint8_t>& wave, EditTally& t, int encode = 0) {
    const auto clip = lawWaveFile(c.clipboard), other = lawWaveFile(c.other);
    const XtLawResult want = xtWaveEditLaw(c);
    XtWaveEdited got;
    std::string why;
    const bool done = xtFwWaveEdit({ &wave, orNone(clip), orNone(other) }, c.op, got, &why);
    if (got.refused != want.refused || done != (want.refused == XtWaveRefusal::none))
        return "refusal " + std::to_string(static_cast<int>(want.refused)) + " wanted: " + why;
    t.refused += !done;
    if (!done) return {};
    if (c.op.function == XtWaveFunction::truncate) {
        std::vector<uint8_t> saved;
        const XtWaveEdits edits { XtWaveCut { c.op.from, c.op.to }, writtenLoops(want.wave), std::nullopt };
        ++t.truncated;
        if (!xtFwWaveFile(wave, saved, &why, edits) || saved != got.wave) return "not the saved wave's: " + why;
    }
    if (encode != 0 && leavesWave(c.op.function)) {
        if (xtWaveEncodeType(got.wave.data(), got.wave.size()) != encode) return "its encode gone";
    } else if (const std::string d = waveDiffers(got.wave, want.wave); !d.empty()) {
        return "the wave: " + d;
    }
    if (const std::string d = otherDiffers(got.clipboard, want.clipboard); !d.empty()) return "the clipboard: " + d;
    if (const std::string d = otherDiffers(got.other, want.other); !d.empty()) return "Region's: " + d;
    if (got.from == want.from && got.to == want.to && got.current == want.current) return {};
    return "points " + std::to_string(got.from) + " " + std::to_string(got.to) + " " + std::to_string(got.current);
}

void judged(const XtHarnessArgs& a, EditTally& t, const XtLawCase& c, const char* what, const std::string& d) {
    if (d.empty()) return;
    ++t.different;
    if (!a.first) return;
    std::printf("%s, function %d, %ld to %ld at %ld, %d, of %s: ", what, static_cast<int>(c.op.function), c.op.from,
                c.op.to, c.op.current, c.op.value, shown(c.wave).c_str());
    std::printf("%s\n", d.c_str());
}

// A decaying tone struck eight times, which each encode takes
XtLawWave struckWave(int channels) {
    constexpr long kFrames = 32000, kStrike = 4000;
    constexpr double kStep = 0.05, kDecay = 0.001, kLevel = 12000.0;
    std::vector<int16_t> pcm;
    for (long i = 0; i < kFrames; ++i) {
        const double tone = kLevel * std::sin(kStep * static_cast<double>(i));
        const double now = tone * std::exp(-kDecay * static_cast<double>(i % kStrike));
        for (int ch = 0; ch < channels; ++ch) pcm.push_back(static_cast<int16_t>(now / (1 + ch)));
    }
    return xtLawWave(channels, std::move(pcm));
}

// Each function on a wave of each encode: a band wave's samples are made again from its bands as the edit opens, so the
// law goes by those, what a Copy of all of it puts in the clipboard
void encodedCases(const XtHarnessArgs& a, EditTally& t, int encode, int channels) {
    XtLawCase c;
    c.wave = struckWave(channels);
    c.clipboard = xtLawWave(channels, std::vector<int16_t>(static_cast<size_t>(200 * channels), 1000));
    const std::vector<uint8_t> file = lawWaveFile(c.wave, XtWaveEncode { encode, 64, {} });
    XtWaveEdited all;
    XtWaveFile opened;
    const bool read = xtFwWaveEdit({ &file }, { XtWaveFunction::copy, 0, c.wave.last(), 0, 0 }, all) && all.clipboard &&
                      xtWaveRead(all.clipboard->data(), all.clipboard->size(), opened);
    if (!read || opened.pcm.size() != c.wave.pcm.size()) return judged(a, t, c, "encoded", "not opened");
    int moved = 0;
    for (size_t i = 0; i < opened.pcm.size(); ++i) moved = std::max(moved, std::abs(opened.pcm[i] - c.wave.pcm[i]));
    t.moved = std::max(t.moved, moved);
    judged(a, t, c, "encoded", moved > kMostMoved ? "opened with a sample off by " + std::to_string(moved) : "");
    c.wave.pcm = opened.pcm;
    for (int f = 0; f < kXtWaveFunctions; ++f) {
        c.op = { static_cast<XtWaveFunction>(f), 5000, 21000, 9000, 50 };
        ++t.encoded;
        judged(a, t, c, "encoded", caseDiffers(c, file, t, encode));
        if (a.stop && t.different > 0) return;
    }
}

// The fewest frames a wave can be left with or made of: a Cut that leaves 0 to 20, a Region of as many
void shortCases(const XtHarnessArgs& a, EditTally& t) {
    constexpr long kFrames = 100, kMostLeft = 20;
    XtLawCase c;
    for (const int channels : { 1, 2 }) {
        c.wave = xtLawWave(channels, std::vector<int16_t>(static_cast<size_t>(kFrames * channels), 1000));
        const std::vector<uint8_t> file = lawWaveFile(c.wave);
        for (long left = 0; left <= kMostLeft; ++left) {
            c.op = { XtWaveFunction::cut, 0, kFrames - 1 - left, 0, 0 };
            judged(a, t, c, "short", caseDiffers(c, file, t));
            c.op = { XtWaveFunction::region, 10, 9 + left, 0, 0 };
            judged(a, t, c, "short", caseDiffers(c, file, t));
        }
    }
}

// Five minutes of stereo, the longest take: saved as its samples, then cut
void longTake(const XtHarnessArgs& a, EditTally& t) {
    Rng r(3);
    std::vector<int16_t> pcm(static_cast<size_t>(kLongSeconds) * kRate * 2);
    for (int16_t& s : pcm) s = static_cast<int16_t>(r() >> 18);
    XtLawCase c;
    c.wave = xtLawWave(2, std::move(pcm));
    c.op = { XtWaveFunction::cut, kRate, 200L * kRate, 0, 0 };
    const std::vector<uint8_t> file = lawWaveFile(c.wave);
    const std::string saved = waveDiffers(file, c.wave);
    ++t.longTakes;
    judged(a, t, c, "five minutes", saved.empty() ? caseDiffers(c, file, t) : saved);
}
} // namespace

int main(int argc, char** argv) {
    const auto args = xtHarnessArgs(argc, argv, "xt_waveedit", 240, "XT_WAVEEDIT_FIRST", "XT_WAVEEDIT_STOP");
    if (!args) return 2;
    if (!xtFwOpen(args->rom)) return xtHarnessNoImage("xt_waveedit");
    Rng r(args->seed);
    EditTally t;
    xtHarnessCases(*args, t, [&](long n) {
        const XtLawCase c = drawnCase(r, static_cast<XtWaveFunction>(n % kXtWaveFunctions));
        judged(*args, t, c, "case", caseDiffers(c, lawWaveFile(c.wave), t));
    });
    const auto going = [&] { return !(args->stop && t.different > 0); };
    for (const int encode : kEncodes)
        for (const int channels : { 1, 2 })
            if (going()) encodedCases(*args, t, encode, channels);
    if (going()) shortCases(*args, t);
    if (going()) longTake(*args, t);
    std::printf("waveedit: %ld cases of the 12 functions, %ld refused, %ld truncated as a saved wave is; ", t.cases,
                t.refused, t.truncated);
    std::printf("%ld on encoded waves, a sample moved by up to %d as they open; %ld of five minutes\n", t.encoded,
                t.moved, t.longTakes);
    return xtHarnessVerdict("xt_waveedit", t, "");
}
#endif
