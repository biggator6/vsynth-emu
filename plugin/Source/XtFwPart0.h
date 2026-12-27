#pragma once
// Part 0's stores one patch at kSamp, for the checks that run the XT's own screens and edits on it
// (XT_ARP_MAIN's edits, v468, and records, v741; XT_MSM_MAIN's graphs, v742, when it moved here from
// XtArpPatternEditCheck.cpp)
#include "XtFwMachine.h"
#include <initializer_list>
#include <vector>

namespace xtfw {
inline constexpr uint32_t kPart0 = 0x897a0fc8;   // part 0's object, its flag and stores [FW 0x8947b5b0]
// Answered with nothing: the OS's semaphores; the screen's lock and drawing; Rec's tables, ALL CLEAR's last call
// (0x893057f0), after its writes
inline constexpr uint32_t kQuiet[] = {
    0x89301920, 0x89301930, 0x893c37d0, 0x8932cdb0, 0x89323670, 0x89323910, 0x893241a0, 0x89323660,
    0x893240d0, 0x89323d00, 0x89323800, 0x89323f30, 0x89323970, 0x8932ce20, 0x893fabd0, 0x893057f0 };

class Part0 {
public:
    explicit Part0(const std::string& rom) : m(rom) {
        if (!m.ok) return;
        const uint32_t part = m.cpu.rd32(kPart0);
        m.cpu.wr8(part, 1);
        for (const uint32_t at : { 4u, 8u, 0x10u }) m.cpu.wr32(part + at, kSamp);
        for (const uint32_t a : kQuiet) answerNothing(a);
    }
    bool ok() const { return m.ok && failed.empty(); }
    void call(uint32_t addr, std::initializer_list<uint32_t> args) {
        if (failed.empty() && !m.cpu.call(addr, args, kStack)) failed = m.cpu.error();
    }
    void load(const std::vector<uint8_t>& s) {
        bytes = s.size();
        m.cpu.write(kSamp, s.data(), bytes);
    }
    std::vector<uint8_t> store() {
        std::vector<uint8_t> s(bytes);
        m.cpu.read(kSamp, s.data(), bytes);
        return s;
    }
    // The system store's setter, which clamps: (store, id, part, index, value), the index a pattern ID's
    // line in r7, the value on the stack [FW 0x8937ced0]
    void set(int id, int line, int value) {
        m.cpu.wr32(kStack, (uint32_t)value);
        call(0x8937ced0, { 0x89968728, (uint32_t)id, 0xffffffffu, (uint32_t)line });
    }
    std::string failed;

protected:
    void answerNothing(uint32_t addr) {
        m.cpu.hook(addr, [](Sh4& c) { c.ret(0); });
    }
    Machine m;

private:
    size_t bytes = 0;
};
} // namespace xtfw
