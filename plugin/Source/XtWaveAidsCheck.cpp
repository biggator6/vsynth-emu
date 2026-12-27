// xt_waveaids (v729; XtFwWaveAids.h), XT_WAVEAIDS_MAIN only: the SAMPLE screens' aids.  Each case is Adjust and Zero
// Cross Search on seeded points and a seeded wave, on one of the three screens, each way, locked or not, and Original
// Tempo both ways, all run by rom.2 and held to the law in our own words (XtWaveAidsLaw.h); and Length Lock on a point
// set to a frame, xtWaveLocked held to the screens' own setters.  `xt_waveaids <rom> [cases] [seed]`;
// XT_WAVEAIDS_FIRST=1 says where each differs, XT_WAVEAIDS_STOP=1 stops at the first.
#ifdef XT_WAVEAIDS_MAIN
#include "XtFirmware.h"
#include "XtFwMachine.h"
#include "XtFwWaveScreen.h"
#include "XtHarnessRun.h"
#include "XtWaveAidsLaw.h"
#include <algorithm>
#include <memory>
#include <random>

namespace {
constexpr long kShortestLoop = 16, kLeastFrames = 3, kMostFrames = 300, kLongest = 13'230'000;   // five minutes
using Rng = std::mt19937;

long within(Rng& r, long from, long to) {
    return std::uniform_int_distribution<long>(from, to)(r);
}

struct AidsTally {
    long cases = 0, different = 0, stood = 0, moved = 0, sets = 0;
    bool failed = false;
};

struct AidsCase {
    XtWavePoints at;
    XtWaveMove move;
    std::vector<int16_t> pcm;
    int channels = 1;
    XtWaveMeter meter;
    long length = 0, tempo = 0;
};

// Two frames of the wave, the earlier first, `apart` or more where the wave has room; on one another now and then
std::array<long, 2> drawnEnds(Rng& r, long last, long apart) {
    const long gap = last >= apart ? apart : 0;
    const long first = within(r, 0, last - gap);
    return { first, within(r, 0, 5) == 0 ? first + gap : within(r, first + gap, last) };
}

AidsCase drawnAids(Rng& r) {
    AidsCase c;
    c.channels = static_cast<int>(within(r, 1, 2));
    const long frames = within(r, kLeastFrames, within(r, 0, 3) == 0 ? 20 : kMostFrames);
    const long peak = within(r, 0, 3), silence = within(r, 0, 60);   // few values, so zeros and runs of them
    for (long i = 0; i < frames * c.channels; ++i)
        c.pcm.push_back(static_cast<int16_t>(within(r, 0, 100) < silence ? 0 : within(r, -peak, peak)));
    c.at.last = frames - 1;
    const auto region = drawnEnds(r, c.at.last, 0);
    c.at.from = region[0];
    c.at.to = region[1];
    c.at.forward = drawnEnds(r, c.at.last, kShortestLoop);
    c.at.backward = drawnEnds(r, c.at.last, kShortestLoop);
    const std::array<long, 4> others { region[0], c.at.forward[0], c.at.backward[1], 0 };
    c.at.current = within(r, 0, 2) == 0 ? others[static_cast<size_t>(within(r, 0, 3))] : within(r, 0, c.at.last);
    c.move.screen = static_cast<XtWaveScreen>(static_cast<long>(XtWaveScreen::edit) + within(r, 0, 2));
    c.move.chosen = static_cast<XtWaveChosen>(within(r, 0, 2));
    c.move.earlier = within(r, 0, 1) == 1;
    c.move.locked = within(r, 0, 1) == 1;
    c.meter = { static_cast<int>(within(r, 1, 16)), static_cast<int>(within(r, 0, 3)),
                static_cast<int>(within(r, 0, 99)), static_cast<int>(within(r, -15, 30)) };
    c.length = within(r, 0, within(r, 0, 1) == 0 ? 500'000 : kLongest);
    c.tempo = within(r, 200'000, 2'500'000);
    return c;
}

std::string pointsSaid(const XtWavePoints& p) {
    std::string out;
    for (const long f : { p.from, p.to, p.current, p.forward[0], p.forward[1], p.backward[0], p.backward[1], p.last })
        out += std::to_string(f) + " ";
    return out;
}

// What an aid did to the points, held to the law's
std::string pointsDiffer(const AidsCase& c, AidsTally& t, const std::optional<XtWavePoints>& got,
                         const XtWavePoints& want) {
    if (!got) return "not run";
    ++(want == c.at ? t.stood : t.moved);
    return *got == want ? std::string() : pointsSaid(c.at) + "to " + pointsSaid(*got) + "not " + pointsSaid(want);
}

std::string tempoDiffers(const AidsCase& c) {
    const auto tempo = xtFwWaveTempo(c.length, c.meter);
    const long want = xtWaveTempoLaw(c.length, c.meter);
    if (tempo != want) return std::to_string(tempo.value_or(-1)) + ", not " + std::to_string(want);
    const auto meter = xtFwWaveMeasures(c.length, c.meter, c.tempo);
    const XtWaveMeter counted = xtWaveMeasuresLaw(c.length, c.meter, c.tempo);
    if (meter == counted) return {};
    return "measures " + std::to_string(meter ? meter->measures : -1) + ", not " + std::to_string(counted.measures);
}

// ── Length Lock on a set point: the screens' setters ─────────────────────────────────────────────────────────────────
// [FW] each point's own routine (a record: 0 to read or 1 to set, its ID, …, the value set at +0xc), which moves
// it from where the screen last read it, as drawing them reads them all; and the plain reads and sets it makes
struct PointSetter {
    int id;
    uint32_t routine;
    std::array<int, 2> ends;   // the region's, the earlier first
};
constexpr std::array<PointSetter, 6> kSetters { {
    { 0x13a1, 0x89382300, { 0x13a1, 0x13a2 } }, { 0x13a2, 0x893823a0, { 0x13a1, 0x13a2 } },
    { 0x139d, 0x89382560, { 0x139d, 0x139e } }, { 0x139e, 0x893825f0, { 0x139d, 0x139e } },
    { 0x139f, 0x893827c0, { 0x13a0, 0x139f } }, { 0x13a0, 0x89382850, { 0x13a0, 0x139f } },
} };
constexpr uint32_t kPlainGet = 0x8937a7c0, kPlainSet = 0x8937b1a0;

class Setters {
public:
    explicit Setters(const char* rom) {
        ok_ = cpu_->loadRom(rom);
        cpu_->mapRam(xtfw::kRam, xtfw::kSamp - xtfw::kRam);
        cpu_->hook(kPlainGet, [this](Sh4& s) { s.ret(static_cast<uint32_t>(values_[static_cast<int16_t>(s.r[5])])); });
        cpu_->hook(kPlainSet, [this](Sh4& s) {
            const uint32_t value = s.rd32(s.r[15]);
            values_[static_cast<int16_t>(s.r[5])] = static_cast<int32_t>(value);
            s.ret(value);
        });
    }
    // The region's ends once `p` is set to `to`, locked; none if a call failed
    std::optional<std::pair<long, long>> set(const PointSetter& p, std::pair<long, long> ends, long to, long last) {
        constexpr int kLastId = 0x13a3, kLockId = 0x13a4;
        values_ = { { p.ends[0], ends.first }, { p.ends[1], ends.second }, { kLastId, last }, { kLockId, 1 } };
        const auto read = [this](const PointSetter& point) { return called(point, 0, 0); };
        if (!ok_ || !std::ranges::all_of(kSetters, read) || !called(p, 1, to)) return std::nullopt;
        return std::pair { values_[p.ends[0]], values_[p.ends[1]] };
    }

private:
    std::unique_ptr<Sh4> cpu_ = std::make_unique<Sh4>();
    xtwavescreen::Values values_;
    bool ok_ = false;
    bool called(const PointSetter& p, int what, long value) {
        cpu_->wr16(xtfw::kEv, static_cast<uint16_t>(what));
        cpu_->wr16(xtfw::kEv + 2, static_cast<uint16_t>(p.id));
        cpu_->wr32(xtfw::kEv + 12, static_cast<uint32_t>(value));
        return cpu_->call(p.routine, { xtfw::kEv }, xtfw::kStack);
    }
};

std::string locksDiffer(Setters& setters, Rng& r, const XtWavePoints& at, AidsTally& t) {
    for (const PointSetter& p : kSetters) {
        const auto ends = drawnEnds(r, at.last, 0);
        const std::pair region { ends[0], ends[1] };
        const long to = within(r, 0, at.last);
        const auto want = setters.set(p, region, to, at.last);
        ++t.sets;
        const auto got = xtWaveLocked(region, p.id == p.ends[0], to, at.last);
        if (want == got) continue;
        return "lock of " + std::to_string(p.id) + " to " + std::to_string(to) + ": " + std::to_string(got.first) +
               " " + std::to_string(got.second);
    }
    return {};
}
} // namespace

int main(int argc, char** argv) {
    const auto args = xtHarnessArgs(argc, argv, "xt_waveaids", 600, "XT_WAVEAIDS_FIRST", "XT_WAVEAIDS_STOP");
    if (!args) return 2;
    if (!xtFwOpen(args->rom)) return xtHarnessNoImage("xt_waveaids");
    Rng r(args->seed);
    AidsTally t;
    Setters setters(args->rom);
    const auto judge = [&](const AidsCase& c, const char* what, const std::string& d) {
        if (d.empty()) return;
        ++t.different;
        if (!args->first) return;
        std::printf("case %ld, %s, screen %x point %d%s%s: %s\n", t.cases, what, static_cast<unsigned>(c.move.screen),
                    static_cast<int>(c.move.chosen), c.move.earlier ? " left" : " right",
                    c.move.locked ? " locked" : "", d.c_str());
    };
    xtHarnessCases(*args, t, [&](long) {
        const AidsCase c = drawnAids(r);
        const XtWaveSamples wave { c.pcm, c.channels };
        judge(c, "Adjust", pointsDiffer(c, t, xtFwWaveAdjust(c.at, c.move), xtWaveAdjustLaw(c.at, c.move)));
        judge(c, "ZeroX", pointsDiffer(c, t, xtFwWaveZeroCross(c.at, c.move, wave),
                                       xtWaveZeroCrossLaw(c.at, c.move, wave)));
        judge(c, "Tempo", tempoDiffers(c));
        judge(c, "Lock", locksDiffer(setters, r, c.at, t));
    });
    std::printf("waveaids: %ld cases of Adjust and Zero Cross, %ld moved, %ld stood; Original Tempo both ways; ",
                t.cases, t.moved, t.stood);
    std::printf("%ld locked sets\n", t.sets);
    return xtHarnessVerdict("xt_waveaids", t, "");
}
#endif
