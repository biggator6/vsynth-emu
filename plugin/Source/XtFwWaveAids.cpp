// The SAMPLE screens' aids run on a wave's points: XtFwWaveAids.h (v729).
#include "XtFwWaveAids.h"
#include "XtFirmware.h"
#include "XtFwMachine.h"
#include "XtFwWaveScreen.h"
#include <algorithm>
#include <memory>

namespace {
using namespace xtwavescreen;
// [FW] the buttons: each screen's Adjust (1 for left), in XtWaveScreen's order, and ZeroX (screen, 1 for left)
constexpr std::array<uint32_t, 3> kAdjust { 0x893813d0, 0x893817b0, 0x89381bc0 };
constexpr uint32_t kZeroCross = 0x8943ba60;
// [FW] what they redraw: the points' bars and the window
constexpr std::array<uint32_t, 2> kRedraws { 0x8943cbf0, 0x89372480 };
// [FW] the screen shown and the point its cursor is on, a word each; whether the wave is drawn as two channels', each a
// view of its own (their samples are the one wave's, both looked at); and the one view
constexpr uint32_t kScreenAt = 0x89873014, kChosenAt = 0x89873108, kTwoViewsAt = 0x89873104, kViewAt = 0x89970f0c;
// [FW] in a view the wave drawn, and in that its frames, whether it is stereo and its samples
constexpr uint32_t kDrawnIn = 0xac, kFramesIn = 0x504, kStereoIn = 0x50c, kSamplesIn = 0x510;
// [FW] the last frame, Length Lock, Original Tempo, Sign's unit and beats, Meas and Beat
constexpr int kLastId = 0x13a3, kLockId = 0x13a4, kTempoId = 0x13ae, kUnitId = 0x13af, kBeatsId = 0x13b0;
constexpr int kMeasuresId = 0x13b5, kBeatId = 0x13b6;
// [FW] Original Tempo worked out from them, and Meas and Beat from it
constexpr uint32_t kTempoOf = 0x8943b690, kMeasuresOf = 0x8943b530;
// Where the view and the wave drawn lie in the machine, and the samples, silence past them: the search reads a frame
// before them and two past
constexpr uint32_t kView = xtfw::kInfo, kDrawn = xtfw::kSamp, kSamples = kDrawn + 0x1000, kPastBytes = 0x1000;
constexpr uint64_t kStepsPerFrame = 100;   // four times what the search takes a stereo frame

// rom.2 with memory for the stack and `bytes` of samples, its screens' values answered from `values`; none, and why,
// with no image
std::unique_ptr<Sh4> screenMachine(Values& values, std::string* why, size_t bytes = 0) {
    auto c = std::make_unique<Sh4>();
    if (!c->loadRom(xtFwRomPath().c_str())) {
        if (why) *why = c->error();
        return nullptr;
    }
    c->mapRam(xtfw::kRam, kSamples - xtfw::kRam + static_cast<uint32_t>(bytes) + kPastBytes);
    c->stepLimit = xtfw::kCallSteps;
    c->hook(kGet, [&values](Sh4& s) { s.ret(static_cast<uint32_t>(values[static_cast<int16_t>(s.r[5])])); });
    c->hook(kSet, [&values](Sh4& s) {
        const int id = static_cast<int16_t>(s.r[5]);
        const long value = static_cast<int32_t>(s.rd32(s.r[15]));
        const bool point = id >= kCurrentId && id < kLastId;   // held to its range; the sums hold the others themselves
        values[id] = point ? std::clamp(value, 0L, values[kLastId]) : value;
        s.ret(static_cast<uint32_t>(values[id]));
    });
    for (const uint32_t at : kRedraws) c->hook(at, [](Sh4& s) { s.ret(0); });
    return c;
}

Values screenValues(const XtWavePoints& p, bool locked) {
    return { { kFromId, p.from }, { kToId, p.to }, { kCurrentId, p.current }, { kLastId, p.last }, { kLockId, locked },
             { kLoopIds, p.forward[0] }, { kLoopIds + 1, p.forward[1] },
             { kLoopIds + 2, p.backward[1] }, { kLoopIds + 3, p.backward[0] } };
}

XtWavePoints pointsAfter(Values& v) {
    return { v[kFromId], v[kToId], v[kCurrentId], { v[kLoopIds], v[kLoopIds + 1] },
             { v[kLoopIds + 3], v[kLoopIds + 2] }, v[kLastId] };
}

// `routine` run on `c`; false, and why, if it fails
bool ran(Sh4& c, uint32_t routine, std::initializer_list<uint32_t> args, std::string* why) {
    if (c.call(routine, args, xtfw::kStack)) return true;
    if (why) *why = "the firmware's aid failed: " + c.error();
    return false;
}

Values loopValues(long length, const XtWaveMeter& meter) {
    return { { kLoopIds, 0 }, { kLoopIds + 1, length }, { kBeatsId, meter.beats }, { kUnitId, meter.unit } };
}
} // namespace

std::optional<XtWavePoints> xtFwWaveAdjust(const XtWavePoints& at, const XtWaveMove& move, std::string* why) {
    Values values = screenValues(at, move.locked);
    const auto c = screenMachine(values, why);
    if (!c) return std::nullopt;
    c->wr16(kChosenAt, static_cast<uint16_t>(move.chosen));
    const auto screen = static_cast<size_t>(move.screen) - static_cast<size_t>(XtWaveScreen::edit);
    if (!ran(*c, kAdjust.at(screen), { move.earlier }, why)) return std::nullopt;
    return pointsAfter(values);
}

std::optional<XtWavePoints> xtFwWaveZeroCross(const XtWavePoints& at, const XtWaveMove& move, const XtWaveSamples& wave,
                                              std::string* why) {
    Values values = screenValues(at, move.locked);
    const size_t bytes = wave.pcm.size() * sizeof(int16_t), frames = static_cast<size_t>(at.last) + 1;
    if (wave.pcm.size() != frames * static_cast<size_t>(wave.channels)) {
        if (why) *why = "the wave isn't its points'";
        return std::nullopt;
    }
    const auto c = screenMachine(values, why, bytes);
    if (!c) return std::nullopt;
    c->write(kSamples, wave.pcm.data(), bytes);
    c->stepLimit += kStepsPerFrame * frames;
    c->wr16(kScreenAt, static_cast<uint16_t>(move.screen));
    c->wr16(kChosenAt, static_cast<uint16_t>(move.chosen));
    c->wr32(kTwoViewsAt, 0);
    c->wr32(kViewAt, kView);
    c->wr32(kView + kDrawnIn, kDrawn);
    c->wr32(kDrawn + kFramesIn, static_cast<uint32_t>(frames));
    c->wr32(kDrawn + kStereoIn, wave.channels == 2);
    c->wr32(kDrawn + kSamplesIn, kSamples);
    if (!ran(*c, kZeroCross, { static_cast<uint32_t>(move.screen), move.earlier }, why)) return std::nullopt;
    return pointsAfter(values);
}

std::optional<long> xtFwWaveTempo(long length, const XtWaveMeter& meter, std::string* why) {
    Values values = loopValues(length, meter);
    values[kMeasuresId] = meter.measures;
    values[kBeatId] = meter.beat;
    const auto c = screenMachine(values, why);
    if (!c || !ran(*c, kTempoOf, {}, why)) return std::nullopt;
    return values[kTempoId];
}

std::optional<XtWaveMeter> xtFwWaveMeasures(long length, const XtWaveMeter& meter, long tempo, std::string* why) {
    Values values = loopValues(length, meter);
    values[kTempoId] = tempo;
    const auto c = screenMachine(values, why);
    if (!c || !ran(*c, kMeasuresOf, {}, why)) return std::nullopt;
    return XtWaveMeter { meter.beats, meter.unit, static_cast<int>(values[kMeasuresId]),
                         static_cast<int>(values[kBeatId]) };
}

std::pair<long, long> xtWaveLocked(std::pair<long, long> ends, bool earlier, long to, long last) {
    const long by = std::clamp(to - (earlier ? ends.first : ends.second), -ends.first, last - ends.second);
    return { ends.first + by, ends.second + by };
}
