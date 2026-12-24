// xt_preview (XT_PREVIEW_MAIN, v696): XtPreview against rom.2's own sample preview in the interpreter.  Each case puts
// a wave at kSamp and gives the player object (0x89ce8e84) a wave (state 1, mode 0, forward), with the wave store's four
// getters hooked to answer for it, then runs the Encode screen's start (0x894a55d0) from a Current to an end as the
// screen passes them (0x894a9180's event after Current); then block after block, as the audio task does, the render
// (0x894a5900) while the flag is up and the whole mix (0x894db3e0) on a block of random int32 words that stands for
// the tones' truncated bus, against the port's block() and mix().  Each block compares the 256 words, the flag, whether
// it plays and, while it plays, its place.  Now and then a stop between blocks (0x894a58d0, the screen's second press),
// and after an end a start again on the same wave, the screen's update having turned state 7 back to 1 (0x8943e300).
// xt_preview <rom> [cases] [seed]; XT_PREVIEW_FIRST=1 says where the first case to differ does, XT_PREVIEW_STOP=1
// stops there.  v810: XT_PREVIEW_VC2=1 and rom.4 for <rom> hold it to the VC-2's instead, the same player and the same
// mix at rom.4's own addresses.
#ifdef XT_PREVIEW_MAIN
#include "XtFwMachine.h"
#include "XtHarnessRun.h"
#include "XtPreview.h"
#include "XtSwitches.h"
#include <cstdio>
#include <iterator>
#include <random>
#include <vector>

namespace {
// Where a firmware keeps its preview: the player object, its start and stop, the audio task's render and mix, the task's
// flags, the preview's buffer, the bus's block, the DMA's index, who listens to the player, and the store's four getters
struct Addresses {
    uint32_t player, start, stop, render, mix, task, buffer, block, dmaIndex, listener;
    uint32_t stereoOf, framesOf, chunkOf, byteOf;
};
// [FW] each from where rom.2 reads it: 0x8943e0ce, 0x8943e0d2, 0x8943dd72, 0x894dab54 (the task's two), 0x894da73e,
// 0x894dab52, 0x894db2ce, 0x894db60e, 0x894a5fce; the getters the start's, 0x894a55ec, …f4, …fe, 0x894a5606
constexpr Addresses kRom2 { 0x89ce8e84, 0x894a55d0, 0x894a58d0, 0x894a5900, 0x894db3e0, 0x89cf7e78, 0x89cf78f8,
                            0x89cf7a78, 0x89cf76e8, 0x89ceb8f0, 0x8949e740, 0x8949e790, 0x8949ed70, 0x8949e800 };
// [FW] v810: and rom.4: its wave screens' 0x8948211c and 0x89482120, 0x8947f2e8, the audio task's 0x89395b5e to
// 0x89395b74 and 0x89396310 to 0x8939637e, the update's 0x89359340, the start's 0x893588cc to 0x893588e6
constexpr Addresses kRom4 { 0x8997cbc0, 0x893588b0, 0x89358bb0, 0x89358be0, 0x89396300, 0x8998a480, 0x89989f00,
                            0x8998a080, 0x89989cf0, 0x8997f62c, 0x893519c0, 0x89351a10, 0x89351ff0, 0x89351a80 };
constexpr uint32_t kMixArg = 0x8C0F4000;                             // the mix's r4, read only by a flag left down
constexpr uint32_t kState = 0x18, kWaveId = 0x1c, kPlace = 0x40, kWay = 0x44, kMode = 0x4c;   // [FW] the player's
constexpr uint32_t kFlag = 0x18;                                     // [FW 0x894da740] the preview's, of the task's
constexpr int kWords = 256, kStatePlaying = 3, kMostBlocks = 400, kSaid = 20;

struct Draws {
    std::mt19937 r;
    long in(long lo, long hi) { return lo + (long)(r() % (uint32_t)(hi - lo + 1)); }
};

struct Tally {
    long cases = 0, starts = 0, blocks = 0, heard = 0, compared = 0, different = 0;
    bool failed = false;
};

// The case's wave as the firmware's getters give it, and its samples, interleaved
struct Wave {
    int channels = 1;
    long frames = 0;
    std::vector<int16_t> samples;
};

// A wave of every length that matters to a block of 32: none past one, about a block, about two, and longer; samples
// over the whole range, the extremes often
Wave drawWave(Draws& d) {
    static const long kLengths[] = { 1, 2, 31, 32, 33, 63, 64, 65, 100, 2000, 20000 };
    Wave w;
    w.channels = (int)d.in(1, 2);
    const long pick = d.in(0, (long)std::size(kLengths));
    w.frames = pick < (long)std::size(kLengths) - 2 ? kLengths[pick] : d.in(66, kLengths[std::size(kLengths) - 1]);
    w.samples.resize((size_t)(w.frames * w.channels));
    static const int16_t kEdges[] = { 32767, -32768, 0, 1, -1 };
    for (int16_t& s : w.samples) s = d.in(0, 9) < 2 ? kEdges[d.in(0, 4)] : (int16_t)d.in(-32768, 32767);
    return w;
}

// The end the screen passes with Current, as the event after it (0x894a9180) can be, each kind by its weight: an event
// past Current, one close past it, the wave's end, past the end, and (no event after Current) the last before it or
// Current itself
struct EndKind {
    int weight;
    long (*end)(Draws&, const Wave&, long from);
};
constexpr EndKind kEnds[] = {
    { 5, [](Draws& d, const Wave& w, long from) { return d.in(from + 1, w.frames); } },
    { 2, [](Draws& d, const Wave&, long from) { return d.in(from + 1, from + 40); } },
    { 1, [](Draws&, const Wave& w, long) { return w.frames; } },
    { 1, [](Draws& d, const Wave& w, long) { return w.frames + d.in(1, 100); } },
    { 1, [](Draws& d, const Wave&, long from) { return d.in(0, from); } },
};
std::pair<long, long> drawSpan(Draws& d, const Wave& w) {
    const long from = d.in(0, w.frames - 1);
    long pick = d.in(0, 9);
    for (const EndKind& k : kEnds) {
        if (pick < k.weight) return { from, k.end(d, w, from) };
        pick -= k.weight;
    }
    return { from, w.frames };
}

struct Fw {
    xtfw::Machine m;
    const Addresses& at;
    const Wave* wave = nullptr;
    Fw(const std::string& rom, const Addresses& a) : m(rom), at(a) {
        m.cpu.hook(at.stereoOf, [this](Sh4& c) { c.ret(wave && wave->channels == 2 ? 1 : 0); });
        m.cpu.hook(at.framesOf, [this](Sh4& c) { c.ret(wave ? (uint32_t)wave->frames : 0); });
        m.cpu.hook(at.chunkOf, [](Sh4& c) { c.ret(xtfw::kSamp); });
        m.cpu.hook(at.byteOf, [](Sh4& c) { c.ret(0); });
    }
    bool call(uint32_t addr, std::initializer_list<uint32_t> args, uint32_t* r0 = nullptr) {
        return m.cpu.call(addr, args, xtfw::kStack, r0);
    }
    uint32_t player(uint32_t field) { return m.cpu.rd32(at.player + field); }
    bool flag() { return m.cpu.rd32(at.task + kFlag) != 0; }
    // The wave given: its samples in sample memory, the player idle on it in mode 0, walking forward, no one listening
    void give(const Wave& w) {
        wave = &w;
        m.cpu.write(xtfw::kSamp, w.samples.data(), w.samples.size() * sizeof(int16_t));
        for (const uint32_t field : { kState, kWaveId, kPlace, kWay, kMode }) m.cpu.wr32(at.player + field, 0);
        m.cpu.wr32(at.player + kState, 1);
        m.cpu.wr32(at.player + kWaveId, 1);
        m.cpu.wr32(at.listener, 0);
        m.cpu.wr32(at.dmaIndex, 0);
        for (uint32_t o = 0x10; o <= 0x1c; o += 4) m.cpu.wr32(at.task + o, 0);
    }
};

struct Case {
    Fw& fw;
    XtPreview& port;
    Tally& t;
    bool first;
    long n;
    void differs(const char* what, long want, long have) {
        ++t.different;
        if (first && t.different <= kSaid) std::printf("  case %ld: %s: firmware %ld, port %ld\n", n, what, want, have);
    }
    void start(const Wave& w, long from, long to) {
        uint32_t r0 = 0;
        // [FW 0x8943e300] the screen's update: a finished preview idle again
        fw.m.cpu.wr32(fw.at.player + kState, 1);
        if (!fw.call(fw.at.start, { fw.at.player, (uint32_t)from, (uint32_t)to }, &r0)) t.failed = true;
        const bool started = port.start({ w.samples.data(), w.channels, w.frames }, from, to);
        ++t.starts;
        ++t.compared;
        if ((r0 != 0) != started) differs("started", r0 != 0, started);
    }
    // One block of the audio task: the render while the flag is up, then the mix on the tones' words
    void block(Draws& d) {
        if (fw.flag() && !fw.call(fw.at.render, { fw.at.player, fw.at.buffer })) t.failed = true;
        port.block();
        std::vector<int32_t> words(kWords);
        for (int32_t& w : words) w = (int32_t)d.r();
        fw.m.cpu.write(fw.at.block, words.data(), words.size() * sizeof(int32_t));
        if (!fw.call(fw.at.mix, { kMixArg })) t.failed = true;
        port.mix(words.data());
        for (int i = 0; i < kWords; ++i, ++t.compared) {
            const int32_t want = (int32_t)fw.m.cpu.rd32(fw.at.block + 4* (uint32_t)i);
            if (want != words[(size_t)i]) differs(i % 8 ? "a word past MAIN L" : "MAIN L", want, words[(size_t)i]);
        }
        const bool playing = fw.player(kState) == kStatePlaying;
        t.compared += 3;
        if (fw.flag() != port.heard()) differs("the flag", fw.flag(), port.heard());
        if (playing != port.playing()) differs("playing", playing, port.playing());
        if (playing && (long)(int32_t)fw.player(kPlace) != port.place())
            differs("the place", (int32_t)fw.player(kPlace), port.place());
        ++t.blocks;
        t.heard += port.heard();
    }
    // A start from a Current to an end, its blocks until it ends (a second press now and then), and one after
    void play(Draws& d, const Wave& w) {
        const auto [from, to] = drawSpan(d, w);
        start(w, from, to);
        const long stopAt = d.in(0, 3) == 0 ? d.in(0, 20) : -1;   // the second press, after so many blocks
        for (long b = 0; b < kMostBlocks && !t.failed && (port.playing() || b == 0); ++b) {
            if (b == stopAt) {
                if (!fw.call(fw.at.stop, { fw.at.player })) t.failed = true;
                port.stop();
            }
            block(d);
        }
        block(d);   // one after the end: nothing heard
    }
};
}  // namespace

int main(int argc, char** argv) {
    const auto args = xtHarnessArgs(argc, argv, "xt_preview", 400, "XT_PREVIEW_FIRST", "XT_PREVIEW_STOP");
    if (!args) return 2;
    const Addresses& at = xtSwitch("XT_PREVIEW_VC2") != nullptr ? kRom4 : kRom2;
    Fw fw(args->rom, at);
    const bool mapped = fw.m.ok && fw.m.cpu.ptr(at.task, 0x20) && fw.m.cpu.ptr(xtfw::kSamp, 4);
    if (!mapped) return xtHarnessNoImage("xt_preview");
    Draws d { std::mt19937(args->seed) };
    Tally t;
    xtHarnessCases(*args, t, [&](long n) {
        const Wave w = drawWave(d);
        fw.give(w);
        XtPreview port;
        Case c { fw, port, t, args->first, n };
        c.play(d, w);
        if (!t.failed) c.play(d, w);   // again on the same wave, from where the first left the player
    });
    std::printf("preview: %ld cases, %ld starts, %ld blocks, %ld heard, %ld compared, %ld different\n", t.cases,
                t.starts, t.blocks, t.heard, t.compared, t.different);
    return xtHarnessVerdict("xt_preview", t, fw.m.cpu.error());
}
#endif
