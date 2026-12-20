// xt_vc2synth's outside clock alone (v712), as xt_tone's "outside clock alone" holds rom.2's (v125): rom.4's clock object
// on the MIDI IN ring (Clock Source on MIDI through the clock task's own 0x40 pass, 0x89313d50), each side given the
// same real-time bytes told the ring (0x893112d0, every node's +0x20: the hub's a bare return, the clock object's
// 0x89313210) between its ms (0x89312f50), the object's 0x50 bytes compared after each. A case is a tempo of its own
// (10 to 400 BPM, so past the readers' limits both ways): F8s its ms apart, now and then several in no time, a byte
// that isn't F8 (start, continue, stop, sensing and the rest, which the object passes over), an F8 given the object on
// Clock Source INT, the count held by its +0xe, or a silence; the run's last silence past 65,535 ms, where the count is
// given up. The clock object, the ring and the system are put back after, so no later part's draws meet another state.
// XT_VC2SYNTH_FIRST=1 says what differs. XT_VC2SYNTH_MAIN only.
#ifdef XT_VC2SYNTH_MAIN
#include "Vc2SynthCheck.h"
#include "Vc2SystemStore.h"

namespace {
constexpr uint32_t kMsAt = 0x89312f50, kTellAt = 0x893112d0, kRingAt = 0x899598a0;        // [FW]
constexpr uint32_t kSourceAt = 0x89313d50, kTempoAt = 0x89313e10, kByteAt = 0x89313210;   // [FW]
constexpr uint8_t kClockByte = Vc2SynthClock::kClockByte;
constexpr uint32_t kOtherBytes = 7;   // [FW] MIDI's real-time bytes past F8: 0xf9…0xff
// The check's own: a case's events, its tempos in BPM, the most ms of a silence, the last one's (past the since count's
// end), the most F8s at once
constexpr int kEvents = 60, kLastSilence = 65600;
constexpr uint32_t kSlowest = 10, kTempos = 391, kSilence = 2500, kMostAtOnce = 14;
constexpr double kClockMs = 2500.0;   // a 24th of a quarter at 1 BPM, in ms

void systemGiven(Vc2Fw& fw, Vc2Synth& s, const Vc2System& system) {
    for (const Vc2System::Area& a : Vc2System::kAreas) fw.cpu.write(a.at, system.bytes.data() + a.from, a.size);
    s.giveSystem(system);
}
void objectGiven(Vc2Fw& fw, const Vc2ClockObject& o) { fw.cpu.write(Vc2SynthClock::kAt, &o, sizeof o); }
void ringGiven(Vc2Fw& fw, Vc2Synth& s, uint32_t head) {
    s.midiPath.ring = head;
    fw.cpu.wr32(kRingAt, head);
}

struct Clock {
    Vc2Fw& fw;
    Vc2Synth& s;
    std::mt19937 rng;
    double gap = 0.0, due = 0.0;   // the case's ms between F8s, and those owed the next
    long f8s = 0, others = 0, ms = 0, held = 0, off = 0, sixes = 0;

    std::string faulted(const char* what) { return std::string(what) + " faults: " + fw.cpu.error(); }
    std::string difference(const char* after) {
        const auto object = vc2SynthRegion(Vc2SynthClock::kAt, s.clockObject, "the clock object");
        const std::string d = vc2SynthBytesDifference(fw, object);
        return d.empty() ? "" : std::string(after) + ": " + d;
    }
    // Clock Source in both sides' systems, then the clock task's 0x40 pass's two routines on each
    std::string source(int value) {
        vc2SynthClockSource(fw, s, value);
        if (!fw.call(kSourceAt, {}) || !fw.call(kTempoAt, {})) return faulted("the clock's settings");
        s.clockPass(Vc2SynthClock::kSettingsEvent);
        return difference("the clock's settings");
    }
    std::string waited(uint32_t count) {
        for (; count > 0; --count, ++ms) {
            if (!fw.call(kMsAt, {})) return faulted("the clock's ms");
            s.clockMs();
            if (const std::string d = difference("a ms"); !d.empty()) return d;
        }
        return "";
    }
    std::string told(uint8_t byte) {
        ++(byte == kClockByte ? f8s : others);
        if (!fw.call(kTellAt, { kRingAt, byte })) return faulted("the ring's tell");
        const bool sixth = s.clockObject.seen == Vc2SynthClock::kSixClocks - 1;
        s.tempoClock().realTimeTold(byte);
        sixes += sixth && s.clockObject.seen == 0 ? 1 : 0;
        return difference(byte == kClockByte ? "an F8" : "a real-time byte");
    }

    // The events
    std::string onTempo() {
        due += gap;
        const auto whole = (uint32_t)due;
        due -= whole;
        const std::string d = waited(whole);
        return d.empty() ? told(kClockByte) : d;
    }
    std::string other() { return told((uint8_t)(kClockByte + 1 + rng() % kOtherBytes)); }
    std::string atOnce() {
        std::string d;
        for (uint32_t k = 1 + rng() % kMostAtOnce; k > 0 && d.empty(); --k) d = told(kClockByte);
        return d;
    }
    std::string silence() { return waited(rng() % kSilence); }
    // With Clock Source on INT the object is off the ring: its method given the F8 itself, its +0x40 keeping it out
    std::string onInt() {
        ++off;
        std::string d = source(0);
        if (d.empty() && !fw.call(kByteAt, { Vc2SynthClock::kAt, kClockByte })) d = faulted("the object's F8");
        s.tempoClock().realTime(kClockByte);
        if (d.empty()) d = difference("an F8 on INT");
        return d.empty() ? source(1) : d;
    }
    // Its +0xe set (the song player's): the count its own whatever +0x40 says, the F8 passed over
    std::string countHeld() {
        ++held;
        const auto set = [this](uint16_t on) {
            s.clockObject.sync = on;
            objectGiven(fw, s.clockObject);
        };
        set(1);
        std::string d = told(kClockByte);
        if (d.empty()) d = waited(1);
        set(0);
        return d;
    }
    std::string event() {
        using Event = std::string (Clock::*)();
        constexpr Event kRare[] = { &Clock::other, &Clock::other, &Clock::atOnce, &Clock::silence, &Clock::onInt,
                                    &Clock::countHeld };
        constexpr uint32_t kOneIn = 24;   // each of them one event in 24, the rest on the tempo
        const uint32_t pick = rng() % kOneIn;
        return pick < std::size(kRare) ? (this->*kRare[pick])() : onTempo();
    }
    std::string oneCase() {
        std::string d = source(0);
        if (d.empty()) d = source(1);   // a count begun again
        gap = kClockMs / (double)(kSlowest + rng() % kTempos);
        due = 0.0;
        for (int e = 0; e < kEvents && d.empty(); ++e) d = event();
        return d;
    }
    // A count under way, then given up (0x893131aa)
    std::string givenUp() {
        std::string d = told(kClockByte);
        if (d.empty()) d = waited(kLastSilence);
        return d.empty() && s.clockObject.seen != -1 ? "the count should be given up after 65,536 ms" : d;
    }
};
} // namespace

void vc2SynthClockSource(Vc2Fw& fw, Vc2Synth& s, int source) {
    Vc2System system = s.system;
    vc2SystemPut(system, Vc2SystemArea::kB, Vc2SynthClock::kClockSource, source);
    systemGiven(fw, s, system);
}

long vc2SynthClockPart(Vc2Fw& fw, Vc2Synth& s, const Vc2Run& run, Vc2SynthPosts& posts) {
    const Vc2ClockObject object = s.clockObject;
    const Vc2System system = s.system;
    const uint32_t ring = s.midiPath.ring, waiting = posts.clock;
    Clock c { fw, s, std::mt19937((uint32_t)run.seed + 16) };
    // The object as row 20 builds it and the ring empty: an earlier part's noise may have it external, on no ring
    Vc2SynthClock::build(s.clockObject);
    objectGiven(fw, s.clockObject);
    ringGiven(fw, s, 0);
    std::string d;
    int n = 0;
    for (; n < vc2SynthCaseCount(run) && d.empty(); ++n) d = c.oneCase();
    if (d.empty()) d = c.givenUp();
    if (!d.empty() && xtSwitch("XT_VC2SYNTH_FIRST"))
        std::printf("  the outside clock: case %d: %s\n", n - 1, d.c_str());
    systemGiven(fw, s, system);
    s.clockObject = object;
    objectGiven(fw, object);
    ringGiven(fw, s, ring);
    posts.clock = s.clockEvents = waiting;
    std::printf("synth clock: the outside clock alone, %d cases: %ld F8s (%ld counts of six), %ld other real-time "
                "bytes, %ld ms, %ld F8s on INT, %ld with the count held\n",
                n, c.f8s, c.sixes, c.others, c.ms, c.off, c.held);
    return d.empty() ? 0 : 1;
}
#endif
