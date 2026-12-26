#pragma once
// The XT's Real Rec and Step Rec in the interpreter, for xt_arp's records section (XT_ARP_MAIN; v741;
// XtArpRecorderCheck.cpp): the arpeggio's three objects as their constructors make them, part 0's store a patch
// (xtArpPart0), and the arpeggio task's own routines.
#ifdef XT_ARP_MAIN
#include "XtArpRecorder.h"
#include "XtArpeggioCheck.h"
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace arprec {
constexpr uint32_t kPlayer = 0x8987cef8, kReal = 0x8987dc40, kStepRec = 0x8987e9f8;   // [FW 0x8930c44c]
constexpr uint32_t kCurrent = 0x8987f7b4, kMode = 0x8987cef4, kSwitch = 0x8930d970;   // which is, and the switch
constexpr uint32_t kSettings = 0x8930c190, kLay = 0x8930ca30, kLaid = 0x89880f83, kPatternAt = 0xb8;
constexpr uint32_t kSet = 0x8937ced0, kSystem = 0x89968728;
constexpr uint32_t kTempoTimer[] = { 0x898586ec, 0x898586f0, 0x898586f4, 0x898586cc };
constexpr uint32_t kDispatch = 0x8930eb00, kRunStep = 0x89302570, kNextAt = 0xfc, kFlag = 0x200;
constexpr uint32_t kMs = 0x89301940, kFlagSet = 0x893018a0;
constexpr uint32_t kUnused[] = { 0x893018b0, 0x894d9920, 0x894d9930, 0x8952ff3c };    // the flag's clear, the MSM's
constexpr uint32_t kClicks = 0x894daa90, kMixed = 0x89cf7e94, kClick = 0x89cf7eac;
constexpr int kAccent = (int)0x897c4a38;                        // [FW 0x894daa38] the accent's sound
constexpr uint32_t kTables = 0x893057f0;                        // the recorder's reset, which xtArpPart0 answers
// The router the mode switch lets go of the keys through (slot 0x21c): one of ours, which does nothing
constexpr uint32_t kRouter = 0x8988094c, kOurRouter = 0x8c0f8000, kOurSlots = 0x8c0f8100, kOurReset = 0x8c0f8400;
constexpr uint32_t kSlot = 0x21c;
constexpr uint32_t kHeldAt = 0xdb8;
constexpr int kFirstMs = 21;

// The objects as they're made [FW 0x89306090]: where, by which constructor, how long, and its class's methods, which the
// recorders' own constructors put in after the one they share
struct Made {
    uint32_t object, ctor, bytes, methods;
};
constexpr uint32_t kMethodsAt = 0x18;
constexpr Made kMade[] = { { kPlayer, 0x89304960, 0xd48, 0x897f0488 },
                           { kReal, 0x89304bb0, 0xdb8, 0x897f0680 },
                           { kStepRec, 0x89304bb0, 0xdbc, 0x897f077c } };
constexpr uint32_t kOn = 0x89304920;

class Fw {
public:
    explicit Fw(const std::string& rom) : m(rom) {
        if (!m.ok) return;
        xtArpPart0(m);
        m.cpu.unhook(kTables);
        xtArpKeepPosted(m, sent);
        m.cpu.hook(kFlagSet, [this](Sh4& c) {
            due = due || (c.r[5] & kFlag) != 0;
            c.ret(0);
        });
        m.cpu.hook(kMs, [this](Sh4& c) { c.ret(ms); });
        for (const uint32_t a : kUnused) answerNothing(a);
        answerNothing(kOurReset);
        m.cpu.wr32(kOurRouter + 4, kOurSlots);
        m.cpu.wr32(kOurSlots + kSlot, 0);
        m.cpu.wr32(kOurSlots + kSlot + 8, kOurReset);
    }
    bool ok() const { return m.ok && failed.empty(); }
    void call(uint32_t addr, std::initializer_list<uint32_t> args) {
        if (failed.empty() && !m.cpu.call(addr, args, xtfw::kStack)) failed = m.cpu.error();
    }
    void begin(const std::vector<uint8_t>& store) {
        bytes = store.size();
        m.cpu.write(xtfw::kSamp, store.data(), bytes);
        for (const uint32_t a : kTempoTimer) m.cpu.wr32(a, 0);
        for (const Made& o : kMade) make(o);
        m.cpu.wr32(kCurrent, kPlayer);
        m.cpu.wr32(kRouter, kOurRouter);
        call(kClicks, { 1 });
        ms = kFirstMs;
        due = false;
        sent.clear();
    }
    void set(int id, int line, int value) {
        m.cpu.wr32(xtfw::kStack, (uint32_t)value);
        call(kSet, { kSystem, (uint32_t)id, 0xffffffffu, (uint32_t)line });
    }
    std::vector<uint8_t> store() {
        std::vector<uint8_t> s(bytes);
        m.cpu.read(xtfw::kSamp, s.data(), bytes);
        return s;
    }
    void settle() { call(kSettings, { 0 }); }
    void layOut() { call(kLay, { 0, 0 }); }
    void mode(XtArpRecorder::Mode to) {
        m.cpu.wr8(kStepRec + kHeldAt, 0);
        m.cpu.wr16(kMode, (uint16_t)to);
        call(kSwitch, {});
    }
    // A millisecond's: a step's writes are laid out after it, on the task's flag 0x40
    void tick(int32_t ticks) {
        ++ms;
        call(kDispatch, { (uint32_t)ticks });
        if (!due) return;
        due = false;
        const uint32_t now = m.cpu.rd32(kCurrent);
        if ((int32_t)m.cpu.rd32(now + kNextAt) < XtArpeggio::kNever) call(kRunStep, { now });
        layOut();
    }
    int byte(uint32_t at) { return (int8_t)m.cpu.rd8(at); }
    int word(uint32_t at) { return (int16_t)m.cpu.rd16(at); }
    XtMetronomeNow click() {
        const auto field = [this](uint32_t at) { return (int)m.cpu.rd32(kClick + at); };
        return { m.cpu.rd32(kMixed) != 0, field(0x1c) != 0, field(0x2c) == kAccent, field(0x3c), field(0x40) };
    }
    std::vector<XtArpEvent> sent;
    std::string failed;

private:
    void answerNothing(uint32_t addr) {
        m.cpu.hook(addr, [](Sh4& c) { c.ret(0); });
    }
    void make(const Made& o) {
        const std::vector<uint8_t> zero(o.bytes, 0);
        m.cpu.write(o.object, zero.data(), o.bytes);
        call(o.ctor, { o.object });
        m.cpu.wr32(o.object + kMethodsAt, o.methods);
        call(kOn, { o.object, 1 });
        m.cpu.wr32(o.object + kPatternAt, kLaid);
    }
    xtfw::Machine m;
    size_t bytes = 0;
    uint32_t ms = 0;
    bool due = false;
};
} // namespace arprec
#endif
