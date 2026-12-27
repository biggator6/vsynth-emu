// xt_arp's records section (XT_ARP_MAIN; v741): the XT's Real Rec and Step Rec in the interpreter (XtArpRecorderRig.h)
// against XtArpRecorder.  Each case goes by the task's own routines: the mode switch (0x8930d970) between playing, Real
// Rec and Step Rec, the settings read from the patch (0x8930c190), the pattern laid out (0x8930ca30) after whatever
// wrote it, the tempo timer (0x8930eb00) and its steps, and each recorder's own key, controller and cursor methods.
// After each: the store's pattern, what every line is for and holds, the step, the messages sent and the metronome's
// state.  One thing is set by hand: Step Rec's count of held keys, which the firmware leaves standing when a recording
// ends under a held key, starts at 0 here as the port's does (HARDWARE_FIRMWARE.md {#arp-record}).
#ifdef XT_ARP_MAIN
#include "XtArpRecorderRig.h"
#include "XtArpeggioPatch.h"
#include "XtSwitches.h"
#include <cstdio>
#include <random>

namespace {
using Mode = XtArpRecorder::Mode;
constexpr uint32_t kCtrlAt = 0xd35, kNumberAt = 0xd45, kBeganAt = 0xd55, kPendingAt = 0xd66, kEndsAt = 0xd86;
constexpr int kCellIds = 0x44b, kStateId = 0x44a;               // step n's cell the ID kCellIds + 2(n + 1), by line
constexpr int kSwitchId = 0x42e, kLongestMs = 300;
constexpr int kOpsACase = 160, kSaidMost = 20;

// Each recorder's object, its methods and where its step is
struct Side {
    uint32_t object, on, off, control, stepAt;
};
constexpr Side kReals { arprec::kReal, 0x893058c0, 0x89305a90, 0x89305bf0, 0xe0 };
constexpr Side kSteps { arprec::kStepRec, 0x89305d70, 0x89305ec0, 0x89305f00, 0xe3 };
constexpr uint32_t kForward = 0x89303da0, kBack = 0x89306040;

struct RecordCase {
    arprec::Fw& fw;
    XtArpTally& t;
    std::mt19937& r;
    bool first;
    XtArpRecorder port {};
    std::vector<int> down {};                    // the keys held
    int ticksAMs = 1;

    int pick(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(r); }
    void same(const char* what, long fwValue, long portValue) {
        ++t.values;
        if (fwValue == portValue) return;
        if (++t.different <= kSaidMost && first)
            std::printf("records case %ld, operation %ld: %s: firmware %ld, port %ld\n", t.cases, t.steps, what,
                        fwValue, portValue);
    }
    const Side& side() const { return port.playing() ? kReals : kSteps; }

    void comparePattern() {
        xtArpEachAlike(xtArpPatternOf(fw.store()), port.pattern(),
                       [this](const char* what, int a, int b) { same(what, a, b); });
    }
    void compareLines() {
        const uint32_t at = side().object;
        for (uint32_t i = 0; i < XtArpRecorder::kLines; ++i) {
            const XtArpRecLine& l = port.lines()[i];
            same("a line's number", fw.byte(at + kNumberAt + i), l.number);
            if (l.number != XtArpRecorder::kNone) same("its kind", fw.byte(at + kCtrlAt + i), l.ctrl ? 1 : 0);
            same("its note's step", fw.byte(at + kBeganAt + i), l.began);
            same("its waiting cell", fw.word(at + kPendingAt + 2 * i), l.pending);
            same("its waiting end", fw.word(at + kEndsAt + 2 * i) >= 0 ? 1 : 0, l.ends ? 1 : 0);
        }
        same("the step", fw.byte(at + side().stepAt), port.step());
        if (port.stepping()) same("the keys held", fw.byte(at + arprec::kHeldAt), port.held());
    }
    void compareMessages() {
        const XtArpeggio& p = port.player();
        same("messages", (long)fw.sent.size(), p.eventCount());
        const size_t both = std::min(fw.sent.size(), (size_t)p.eventCount());
        const auto whole = [](const XtArpEvent& e) { return e.status << 16 | e.d1 << 8 | e.d2; };
        for (size_t i = 0; i < both; ++i) same("a message", whole(fw.sent[i]), whole(p.events()[i]));
        fw.sent.clear();
        port.player().clearEvents();
    }
    void compareClick() {
        const XtMetronomeNow a = fw.click(), b = port.metronome().now();
        same("the click heard", a.mixed, b.mixed);
        if (!a.mixed) return;
        same("the click going", a.on, b.on);
        if (!a.on) return;
        same("which click", a.accented, b.accented);
        same("its place", a.place, b.place);
        same("its length", a.frames, b.frames);
    }

    void settings() {
        if (pick(0, 1) == 0) fw.set(kSwitchId, 0, pick(0, 1));   // the player's alone
        for (const XtArpSettingId& id : kXtArpSettingIds)
            if (pick(0, 2) == 0) fw.set(id.id, 0, pick(-1, 101));
        fw.settle();
    }
    void begin(const std::vector<uint8_t>& patch) {
        fw.begin(patch);
        for (int n = pick(0, 40); n > 0; --n) {
            const int id = kCellIds + 2 * pick(1, XtArpPattern::kSteps);
            fw.set(id, pick(0, 15), pick(0, 2) > 0 ? 1 : pick(0, 128));
        }
        for (int n = pick(0, 6); n > 0; --n) fw.set(kStateId, pick(0, 15), pick(0, 1));
        for (int n = pick(0, 12); n > 0; --n) fw.set(kCellIds, pick(0, 15), pick(0, 127));
        ticksAMs = pick(1, 3);
        settings();
        fw.layOut();
    }

    void restart(Mode to) {
        while (!down.empty()) release(0);
        fw.mode(to);
        const std::vector<uint8_t> store = fw.store();
        if (to == Mode::off) port.stop();
        else port.start(to, xtArpPatternOf(store), xtArpSettingsOf(store));
    }
    void press(int key) {
        if (std::ranges::find(down, key) != down.end()) return;
        const int velocity = pick(1, 127);
        down.push_back(key);
        fw.call(side().on, { side().object, (uint32_t)key, (uint32_t)velocity });
        port.noteOn(key, velocity);
    }
    void release(int which) {
        const int key = down[(size_t)which];
        down.erase(down.begin() + which);
        fw.call(side().off, { side().object, (uint32_t)key });
        port.noteOff(key);
    }

    // The operations, each on both sides, with how often each is drawn in a hundred
    void play() { press(pick(36, 55)); }
    void letGo() {
        if (!down.empty()) release(pick(0, (int)down.size() - 1));
    }
    void turn() {
        const int cc = pick(98, 101) - 97 * pick(0, 1);
        const int value = pick(0, 127);
        fw.call(side().control, { side().object, (uint32_t)cc, (uint32_t)value });
        port.controller(cc, value);
    }
    void move() {
        if (!port.stepping()) return;
        const bool on = pick(0, 2) > 0;
        fw.call(on ? kForward : kBack, { arprec::kStepRec });
        if (on) port.forward();
        else port.back();
    }
    void wait() {
        for (int n = pick(1, 90); n > 0; --n) {
            const int32_t ticks = pick(0, ticksAMs);
            fw.tick(ticks);
            port.tick(ticks);
        }
    }
    // A key let go, or pressed, just after a step begins, which chance seldom gives: a step's own end
    void meet() {
        const int before = port.step();
        for (int n = 0; n < kLongestMs && port.playing() && port.step() == before; ++n) {
            fw.tick(ticksAMs);
            port.tick(ticksAMs);
        }
        if (pick(0, 3) > 0) letGo();
        else play();
    }
    void change() {
        settings();
        port.setSettings(xtArpSettingsOf(fw.store()));
    }
    // By Stop, as the screen goes: with one recorder on, its buttons don't start the other [FW 0x893f8200]
    void again() {
        restart(Mode::off);
        compareClick();
        restart(pick(0, 1) > 0 ? Mode::real : Mode::step);
    }
    struct Kind {
        int often;
        void (RecordCase::*run)();
    };
    static constexpr Kind kKinds[] = { { 26, &RecordCase::play }, { 24, &RecordCase::letGo },
                                       { 8, &RecordCase::turn },  { 8, &RecordCase::move },
                                       { 27, &RecordCase::wait }, { 2, &RecordCase::change },
                                       { 4, &RecordCase::meet },
                                       { 1, &RecordCase::again } };
    void operate() {
        int draw = pick(0, 99);
        const Kind* k = kKinds;
        for (; draw >= k->often; ++k) draw -= k->often;
        (this->*k->run)();
        fw.layOut();
        ++t.steps;
        comparePattern();
        compareLines();
        compareMessages();
        compareClick();
    }
};
} // namespace

XtArpTally xtArpRecorderCheck(const std::string& rom, long cases, unsigned seed, bool first) {
    XtArpTally t;
    arprec::Fw fw(rom);
    const std::vector<uint8_t> patch = xtArpDefaultStore();
    t.failed = !fw.ok() || patch.empty();
    if (t.failed) return t;
    std::mt19937 r(seed + 741);   // its own draws, so no other section's cases move
    const bool stop = xtSwitchIs("XT_ARP_STOP", "1");
    for (; t.cases < cases && fw.ok() && !(stop && t.different); ++t.cases) {
        RecordCase c { fw, t, r, first };
        c.begin(patch);
        c.again();
        for (int o = 0; o < kOpsACase && fw.ok(); ++o) c.operate();
        c.restart(Mode::off);
        c.comparePattern();
        c.compareMessages();
        c.compareClick();
    }
    t.failed = !fw.ok();
    if (t.failed) std::printf("records: a routine failed: %s\n", fw.failed.c_str());
    return t;
}
#endif
