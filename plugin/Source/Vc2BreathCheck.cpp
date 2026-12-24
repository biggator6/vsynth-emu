// xt_vc2in's Breath part (v813): rom.4's peak of a block (0x8935ae70) and its 50 ms sender (0x8935a180) in Sh4Interp
// against Vc2Breath, on frames of noise at drawn levels, silences and the int32's ends.  The getter (0x89324350) is a
// hook that gives the case's controller, drawn past the parameter's range too; the hub (0x89311290) one that keeps the
// message.  MIDI OUT's channel is none.  After each: the peak, the average and the last sent.
#ifdef XT_VC2IN_MAIN
#include "Vc2BreathCheck.h"
#include "Vc2Breath.h"
#include <array>
#include <limits>

namespace {
constexpr uint32_t kPeak = 0x8935ae70, kSend = 0x8935a180, kGetter = 0x89324350, kHub = 0x89311290;   // [FW]
constexpr uint32_t kSelf = 0x8997f630, kPeakAt = kSelf + 0x148, kCopy = 0x89989d00;                   // [FW]
constexpr uint32_t kLevel = 0x8993452c, kLast = 0x89934528, kGuard = 0x89954134, kKeyboard = 0x89953c88;   // [FW]
constexpr int kChannelAt = 0xc, kOutAt = 0xe, kWords = 4, kTicks = 60, kMostBlocks = 70;
constexpr uint8_t kController = 0xb0;

struct BreathSent {
    int count = 0, asked = -1;
    std::array<uint8_t, 4> bytes {};
};

struct BreathCase {
    std::mt19937 rng;
    Vc2Breath port;
    BreathSent sent;
    int number = 0, channel = 0;
    long messages = 0;
    std::array<int32_t, Vc2Breath::kBlock * kWords> frames {};

    // A frame's four words, each its own noise, so that a neighbour's read for word 3 shows
    void drawFrames(int shift) {
        for (int32_t& w : frames) w = shift > 31 ? 0 : (int32_t)rng() >> shift;
        if (rng() % 64 == 0) frames[(rng() % frames.size())] = std::numeric_limits<int32_t>::min();
    }
    std::string blockOnBoth(Vc2Fw& fw) {
        fw.cpu.write(kCopy, frames.data(), sizeof frames);
        if (!fw.call(kPeak, { kSelf, kCopy })) return "the peak faults: " + fw.cpu.error();
        port.block(frames.data(), kWords);
        return fw.cpu.rd32(kPeakAt) == (uint32_t)port.peak ? "" : "the peak";
    }
    std::string tickOnBoth(Vc2Fw& fw) {
        sent = BreathSent {};
        if (!fw.call(kSend, { kSelf })) return "the sender faults: " + fw.cpu.error();
        const std::optional<uint8_t> v = port.tick(number);
        messages += v ? 1 : 0;
        if (sent.asked >= 0 && sent.asked != Vc2Breath::kAssign) return "the setting asked for";
        if (sent.count != (v ? 1 : 0)) return "a message sent";
        const std::array<uint8_t, 4> mine { (uint8_t)(kController | channel), (uint8_t)number, v.value_or(0),
                                            Vc2Breath::kSource };
        if (v && sent.bytes != mine) return "the message's bytes";
        const bool same = fw.cpu.rd32(kPeakAt) == (uint32_t)port.peak && fw.cpu.rd32(kLevel) == (uint32_t)port.level
                          && fw.cpu.rd32(kLast) == (uint32_t)port.last;
        return same ? "" : "the peak, the average or the last sent";
    }
};

// The `k`th case's setting (each kind in turn) and channel, and rom.4's words as at its start
void startBreath(Vc2Fw& fw, BreathCase& c, int k) {
    constexpr std::array<int, 5> kNumbers { 2, 0, 32, 95, -1 };   // -1: any byte
    const int pick = kNumbers[(size_t)k % kNumbers.size()];
    c.number = pick < 0 ? (int)(c.rng() % 256) : pick;
    c.channel = (int)(c.rng() % 16);
    for (const uint32_t at : { kPeakAt, kLevel, kLast }) fw.cpu.wr32(at, 0);
    fw.cpu.wr32(kGuard, 1);
    const uint8_t channel = (uint8_t)c.channel, none = 0xff;
    fw.cpu.write(kKeyboard + kChannelAt, &channel, 1);
    fw.cpu.write(kKeyboard + kOutAt, &none, 1);
}

// A case's 50 ms after 50 ms, one block or two each and now and then as many as the XT has: what differs first
std::string breathTicks(Vc2Fw& fw, BreathCase& c, int k) {
    startBreath(fw, c, k);
    std::string what;
    int shift = 0;
    for (int t = 0; t < kTicks && what.empty(); ++t) {
        if (c.rng() % 4 == 0) shift = (int)(c.rng() % 10);
        if (c.rng() % 12 == 0) shift = 32;   // silence
        const int blocks = (int)(c.rng() % 8 == 0 ? c.rng() % kMostBlocks : 1 + c.rng() % 2);
        for (int b = 0; b < blocks && what.empty(); ++b) {
            c.drawFrames(shift);
            what = c.blockOnBoth(fw);
        }
        if (what.empty()) what = c.tickOnBoth(fw);
    }
    return what;
}
} // namespace

long vc2BreathCheck(Vc2Fw& fw, int cases, int seed, bool first) {
    long different = 0, messages = 0;
    BreathCase* now = nullptr;
    fw.cpu.hook(kGetter, [&now](Sh4& s) {
        now->sent.asked = (int)s.r[5];
        s.ret((uint32_t)now->number);
    });
    fw.cpu.hook(kHub, [&now](Sh4& s) {
        ++now->sent.count;
        s.read(s.r[5], now->sent.bytes.data(), now->sent.bytes.size());
        s.ret(0);
    });
    for (int k = 0; k < cases; ++k) {
        BreathCase c;
        c.rng.seed((uint32_t)seed * 40503u + (uint32_t)k);
        now = &c;
        const std::string what = breathTicks(fw, c, k);
        messages += c.messages;
        if (what.empty()) continue;
        if (different++ == 0 && first) std::printf("  breath case %d: %s\n", k, what.c_str());
    }
    fw.cpu.unhook(kGetter);
    fw.cpu.unhook(kHub);
    std::printf("breath: %d cases of %d ticks (%ld messages), %ld different\n", cases, kTicks, messages, different);
    return different;
}
#endif
