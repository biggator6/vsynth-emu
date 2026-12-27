// xt_metronome (XT_METRONOME_MAIN, v723): XtMetronome and XtSampler together against rom.2's own metronome and recorder
// in the interpreter.  Each case draws the SAMPLING screen's metronome settings, Count In and trigger, runs the
// recorder's set-up on them, then block after block as the XT's tasks do: a millisecond or two of tempo ticks into the
// timers' dispatch (0x8930eb00), whose click calls the recorder's count-in (0x894a6710) and its START; the recorder's
// block, silent or loud enough for LEVEL; the audio task's 32 frames of the click (0x894dab5a to 0x894dac9a).  START,
// STOP and MIDI messages come at any block.  Compared each block: the recorder's state and frames, whether there is a
// click, and its 32 words.
// xt_metronome <rom> [cases] [seed]; XT_METRONOME_FIRST=1 says where the first cases differ, XT_METRONOME_STOP=1 stops.
#ifdef XT_METRONOME_MAIN
#include "XtHarnessRun.h"
#include "XtMetronome.h"
#include "XtSamplerRig.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <vector>

namespace {
using namespace samplerrig;
constexpr uint32_t kMetronome = 0x89cf7eac, kMethods = 0x89833dd8;    // [FW 0x894da88c] the object, its class's methods
constexpr uint32_t kObjectBytes = 0x58, kMethodsAt = 0x18;            // [FW 0x8930eb3a]
constexpr uint32_t kDueAt = 0x8;                                      // [FW 0x8930ea10]
constexpr uint32_t kTimers = 0x898586ec, kNow = 0x898586f0, kEarliest = 0x898586f4;    // [FW 0x8930eb5c]
constexpr uint32_t kDispatch = 0x8930eb00;                            // [FW] (ticks passed)
constexpr uint32_t kNever = 0x7fffffff;                               // [FW 0x8930eb68]
constexpr uint32_t kRender = 0x894dab5a, kRendered = 0x894dac9a;      // [FW] in the audio task's loop
constexpr uint32_t kClick = 0x89cf79f8;                               // [FW 0x894dac00] its 32 words
constexpr uint32_t kMetroTypeHeld = 0x194, kRecorded = 0x11c;         // [FW 0x894a7840] the recorder's
constexpr int32_t kLoud = 0x7fff0000;
constexpr int kBlockWords = XtSampler::kFrames * XtSampler::kWords;

struct Tally : Counts {
    long clicks = 0, counted = 0, always = 0;
};

struct Case : SideBySide {
    Case(Fw& f, Draws& draws, Tally& tally, const std::shared_ptr<const XtMetronomeSound>& s, bool say, long number)
        : SideBySide { f, tally, say, number }, d(draws), t(tally), sound(s) {}
    Draws& d;
    Tally& t;
    const std::shared_ptr<const XtMetronomeSound>& sound;
    XtSampler recorder;
    XtMetronome port;
    int level = 0;
    std::vector<int16_t> take = std::vector<int16_t>(static_cast<size_t>(kTakeSamples)), ring;

    // The timers as they start, with none waiting, and the object as its class makes it
    void power() {
        Sh4& cpu = fw.m.cpu;
        for (uint32_t at = 0; at < kObjectBytes; at += 4) cpu.wr32(kMetronome + at, 0);
        cpu.wr32(kMetronome + kMethodsAt, kMethods);
        cpu.wr32(kMetronome + kDueAt, kNever);
        cpu.wr32(kTimers, 0);
        cpu.wr32(kNow, 0);
        cpu.wr32(kEarliest, kNever);
        fw.put(kMetroTypeHeld, -1);
    }
    void setUp() {
        power();
        XtMetronome::Setup s;
        s.type = static_cast<XtMetronome::Type>(d.in(0, 2));
        s.beats = static_cast<uint8_t>(d.one(4) ? d.in(1, 31) : d.in(1, 4));   // [MAN] p. 111
        s.unit = static_cast<uint8_t>(d.in(0, 4));
        XtSampler::Setup r;
        r.trigger = d.one(2) ? XtSampler::Trigger::manual : static_cast<XtSampler::Trigger>(d.in(1, 3));
        const int measures = static_cast<int>(d.in(0, 2));
        level = static_cast<int>(d.in(0, 127));
        const int trigger = static_cast<int>(r.trigger), type = static_cast<int>(s.type);
        fw.settings = { { kTriggerId, trigger }, { kLevelId, 0 }, { kMetronomeId, type }, { kClickLevelId, level },
                        { kCountInId, measures }, { kBeatsId, s.beats }, { kUnitId, s.unit } };
        t.failed |= !fw.setUp();
        t.always += s.type == XtMetronome::Type::always;
        r.threshold = fw.levels.threshold(0);
        r.countIn = s.type == XtMetronome::Type::off ? 0 : measures;
        ring.assign(static_cast<size_t>(XtSampler::ringFrames(0) * XtSampler::channelsOf(r.type)), 0);
        recorder.arm(r, { take.data(), kTakeSamples, ring.data() });
        port.setUp(s, measures, sound);
    }
    // The port's recorder moved by `act`, its metronome following
    template <class Act>
    void moved(Act&& act) {
        const XtSampler::State was = recorder.state();
        act();
        port.follow(was, recorder.state());
    }
    void ticks() {
        const auto passed = static_cast<int32_t>(d.one(40) ? d.in(0, 700) : d.in(0, 9));   // a jump of the clock now and then
        run(kDispatch, { static_cast<uint32_t>(passed) });
        if (port.tick(passed)) {
            recorder.start();
            ++t.counted;
        }
    }
    void record(bool loud) {
        std::array<int32_t, kBlockWords> words {};
        if (loud) words.fill(kLoud);
        fw.m.cpu.write(kWords, words.data(), sizeof words);
        run(kBlock, { kRecorder, kWords });
        moved([&] { recorder.block(words.data()); });
    }
    void message() {
        static constexpr std::array<uint8_t, 4> kStatuses { 0x90, 0xfa, 0xfc, 0xf8 };
        const uint8_t status = kStatuses[static_cast<size_t>(d.in(0, 3))];
        fw.m.cpu.wr32(kBytes, status);
        run(kMessage, { kRecorder, kBytes, kBytes });
        moved([&] { recorder.message(status); });
    }
    void render() {
        std::array<int32_t, XtMetronome::kFrames> want {}, have {};
        Sh4& cpu = fw.m.cpu;
        cpu.write(kClick, want.data(), sizeof want);   // silent unless it writes them
        cpu.r[11] = 0;                                 // [FW 0x894daae0]
        cpu.r[13] = kMetronome;                        // [FW 0x894dab16]
        run(kRender, {});
        cpu.read(kClick, want.data(), sizeof want);
        if (port.block(have.data(), level)) ++t.clicks;
        for (size_t i = 0; i < want.size(); ++i) same("a word of the click", want[i], have[i]);
    }
    void play() {
        setUp();
        const long blocks = d.in(100, 500), startAt = d.in(0, 80), again = d.one(3) ? startAt + d.in(1, 200) : -1;
        const long stopAt = d.one(2) ? d.in(100, 500) : -1;
        for (long b = 0; b < blocks && !t.failed; ++b) {
            for (long ms = d.in(0, 2); ms > 0; --ms) ticks();
            if (b == startAt || b == again) {
                run(kStart, { kRecorder });
                moved([&] { recorder.start(); });
            }
            if (b == stopAt && recorder.state() != XtSampler::State::stopped) {
                run(kStop, { kRecorder });
                moved([&] { recorder.stop(); });
            }
            if (d.one(30)) message();
            record(d.one(60));
            render();
            same("the recorder's state", fw.field(kState), static_cast<long>(recorder.state()));
            same("its frames", fw.field(kRecorded), recorder.recorded());
            ++t.blocks;
        }
    }
};
}  // namespace

int main(int argc, char** argv) {
    const auto args = xtHarnessArgs(argc, argv, "xt_metronome", 300, "XT_METRONOME_FIRST", "XT_METRONOME_STOP");
    if (!args) return 2;
    Fw fw(args->rom);
    const auto sound = XtMetronomeSound::load(args->rom);
    if (!fw.whole() || !sound) return xtHarnessNoImage("xt_metronome");
    fw.m.cpu.hook(kRendered, [](Sh4& c) { c.ret(0); });   // the rest of the audio task's loop
    Draws d { std::mt19937(args->seed) };
    Tally t;
    xtHarnessCases(*args, t, [&](long n) { Case(fw, d, t, sound, args->first, n).play(); });
    std::printf("metronome: %ld cases, %ld ALWAYS, %ld blocks, %ld with a click, %ld counted in, ", t.cases, t.always,
                t.blocks, t.clicks, t.counted);
    std::printf("%ld compared, %ld different\n", t.compared, t.different);
    return xtHarnessVerdict("xt_metronome", t, fw.m.cpu.error());
}
#endif
