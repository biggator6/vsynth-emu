// xt_fx <rom.4> vc2's mic pre-effect (v805; HARDWARE_FIRMWARE.md {#vc2-mic-driver}):
// - What the driver is handed: rom.4's own set-up (0x8935a450) and the events it posts run by hand on drawn
//   settings, against XtFxControl::mic's: the gain, the type and the twenty bytes in the driver's memory, and every byte
//   on the chip's bus and every wait, in order.
// - Its sound by what the manual says each setting does (pp. 25, 26), a tone on the input's right side, the mic's, read
//   from the slot of the word the part reads as the mic.  There is no recording of the XT's to hold it to.
// - The unit against the reference chip on the same driver, whole states each sample, noise on the input.
// XT_FX_MAIN only.
#ifdef XT_FX_MAIN
#include "Vc2MicSetting.h"
#include "XtFxCheckUnit.h"
#include "XtFxCheckVc2.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace xtfxcheck {
namespace {
// [FW] the set-up, the routines of the two events it posts, the OS's timer and its wait, then what else it calls of its
// object's and the OS's; the driver's memory it writes
constexpr uint32_t kSetUp = 0x8935a450, kRoutingEvent = 0x893620e0, kPreEffectEvent = 0x8938f390;
constexpr uint32_t kTimer = 0x89301800, kTimerWait = 0x893017f0, kOutputRate = 44100;
constexpr uint32_t kElsewhere[] = { 0x8930edb0, 0x893206f0, 0x89320e50, 0x893956c0, 0x89301500, 0x893015e0,
                                    0x8938f380, 0x89395740, 0x893958b0, 0x89395920, 0x893959e0,
                                    0x89395820, 0x89395870 };
constexpr uint32_t kGainAt = 0x89980fa9 + 2, kTypeAt = 0x899818d9, kBytesAt = 0x899818ef;
// Every byte the set-up leaves its driver: the gain, the type, then the values
constexpr auto kHanded = [] {
    std::array<uint32_t, 2 + XtFxMic::kBytes> at { kGainAt, kTypeAt };
    for (uint32_t i = 0; i < XtFxMic::kBytes; ++i) at[2 + i] = kBytesAt + i;
    return at;
}();
constexpr uint32_t kObject = 0x8C080000;
constexpr int kSettings = 400;

// The sampling screen's Type and Input Source, which choose what is sampled (the set-up's 0x89362290 and 0x89362270): no
// VC-2 screen shows them, the factory's settings have them at 0, the mic, and the port leaves them there
constexpr int kSampled[] = { 0x4ff, 0x500 };

// A setting drawn from the parameters' ranges, the mic its source
Vc2MicSetting drawnMic(const XtFxControl& ranges, Rng& r) {
    Vc2MicSetting s;
    for (int id = Vc2MicSetting::kFirst; id <= Vc2MicSetting::kLast; ++id) {
        const int low = ranges.lowest(id), high = ranges.highest(id);
        s.at(id) = static_cast<int16_t>(low + r.below(high - low + 1));
    }
    for (const int id : kSampled) s.at(id) = 0;
    return s;
}

// rom.4's driver by hand with its set-up run on a setting, then the two events it posts, as the effect task runs them
struct SetUp {
    std::vector<uint32_t> log;
    HandDriver hand;
    explicit SetUp(const char* rom) : hand(rom, handRom4(), &log) {
        for (const uint32_t fn : kElsewhere) hand.c.hook(fn, [](Sh4& m) { m.ret(0); });
        // The timer set to a time is the wait; set to 0 after it, none
        hand.c.hook(kTimer, [this](Sh4& m) {
            const uint32_t ms = m.r[4] & 0xffff;
            if (ms) log.push_back(kWaitMark | ((ms * kOutputRate + 999) / 1000));
            m.ret(0);
        });
        hand.c.hook(kTimerWait, [](Sh4& m) { m.ret(0); });
    }
    void run(const Vc2MicSetting& s) {
        for (int id = Vc2MicSetting::kFirst; id <= Vc2MicSetting::kLast; ++id)
            hand.store[static_cast<size_t>(id)] = static_cast<int16_t>(s.at(id));
        log.clear();
        hand.call(kSetUp, { kObject });
        hand.call(kRoutingEvent);
        hand.call(kPreEffectEvent);
    }
};

void micHanded(const char* rom, uint32_t seed) {
    const auto firmware = std::make_unique<SetUp>(rom);
    const auto bus = std::make_unique<BusBytes>();
    XtFxControl port(rom, bus.get(), vc2Fx());
    Rng r(seed + 805);
    int different = 0;
    size_t sent = 0;
    for (int k = 0; k < kSettings; ++k) {
        const Vc2MicSetting s = drawnMic(port, r);
        firmware->run(s);
        bus->log.clear();
        port.mic(vc2MicAsked(s));
        port.update();
        const LogsApart logs = logsApart(firmware->log, bus->log);
        const auto apart = std::ranges::find_if(kHanded, [&](uint32_t at) {
            return firmware->hand.c.rd8(at) != port.driverByte(at);
        });
        const bool off = !port.ok() || apart != kHanded.end() || logs.different != 0;
        if (off && !different && xtSwitch("XT_FX_FIRST"))
            std::printf("  the mic's set-up: case %d, handed %x, sent %zu apart of %zu from %zu %s\n", k,
                        apart != kHanded.end() ? *apart : 0u, logs.different, firmware->log.size(), logs.first,
                        port.error().c_str());
        different += off;
        sent += firmware->log.size();
    }
    if (sent == 0) different = kSettings;   // nothing sent holds nothing
    std::printf("vc2 mic's set-up against rom.4's: %d samples, %d different\n", kSettings, different);
}

constexpr int kLead = 22050, kRead = 5880;      // samples played, then read: half a second, then 2/15 s
constexpr double kRate = 44100.0, kFull = 2147483000.0;
constexpr double kNear = 0.2;                   // dB: the chip's gains are 16-bit words
constexpr int kFlat = 15;                      // the EQ's gains, 0 to 30, at 0 dB
constexpr double kLoud = -1.0, kMiddle = -20.0, kQuiet = -50.0;
constexpr double kMid = 1000.0, kLow = 60.0, kHigh = 15000.0;
constexpr unsigned kMicSlot = 0x93;             // word 1's, 0x92, which reads one on once the chip has rotated

struct Tone {
    double hertz = kMid, dB = kMiddle;
    bool left = false;                          // on the input's left side, the carrier's
};

struct MicLevels {
    using Sets = std::initializer_list<std::pair<int, int>>;
    const char* rom;
    Vc2MicSetting flat;                         // rom.4's defaults with the EQ flat
    int tried = 0, different = 0;
    explicit MicLevels(const char* image) : rom(image) {
        const XtFxControl defaults(rom, nullptr, vc2Fx());
        for (int id = Vc2MicSetting::kFirst; id <= Vc2MicSetting::kLast; ++id)
            flat.at(id) = static_cast<int16_t>(defaults.get(id));
        for (const int gain : { 0x512, 0x515, 0x517 }) flat.at(gain) = kFlat;
    }
    void send(XtFxUnit& u, const Sets& sets) const {
        Vc2MicSetting s = flat;
        for (const auto& [id, value] : sets) s.at(id) = static_cast<int16_t>(value);
        u.control().mic(vc2MicAsked(s));
        u.control().update();
        u.settle();
    }
    // The level handed back for the settings asked, after `before`'s where given, in dB over the tone's own
    double back(const Sets& sets, const Tone& t, const Sets* before = nullptr) const {
        const auto u = settledUnit(rom, vc2Fx(), {});
        if (before) send(*u, *before);
        send(*u, sets);
        const double amplitude = std::pow(10.0, t.dB / 20.0) * kFull;
        double sum = 0.0;
        for (int i = 0; i < kLead + kRead; ++i) {
            const auto x = static_cast<int32_t>(amplitude * std::sin(2.0 * std::numbers::pi * t.hertz * i / kRate));
            const int32_t in[2] = { t.left ? x : 0, t.left ? 0 : x };
            playInput(*u, in);
            const double y = u->chip().gram(kMicSlot) * 256.0 / kFull;
            if (i >= kLead) sum += y * y;
        }
        return 10.0 * std::log10(2.0 * sum / kRead + 1e-20) - t.dB;
    }
    void holds(bool good, const char* what, double have) {
        ++tried;
        different += !good;
        if (!good && xtSwitch("XT_FX_FIRST")) std::printf("  the mic: %s, at %.2f dB\n", what, have);
    }
    void near(const char* what, const Sets& sets, const Tone& t, double want) {
        const double have = back(sets, t);
        holds(std::abs(have - want) < kNear, what, have);
    }
    void under(const char* what, const Sets& sets, const Tone& t, double most) {
        const double have = back(sets, t);
        holds(have < most, what, have);
    }
    void over(const char* what, const Sets& sets, const Tone& t, double least) {
        const double have = back(sets, t);
        holds(have > least, what, have);
    }
    // A loud tone handed back nearer a middling one than it went in
    void squeezes(const char* what, const Sets& sets) {
        const double by = back(sets, {}) - back(sets, { kMid, kLoud });
        holds(by > 4.0, what, by);
    }
    // A loud tone, which the settings asked last must hand back otherwise than `from`
    void changed(const char* what, const Sets& from, const Sets& to, const Sets& then = {}) {
        const Tone loud { kMid, kLoud };
        const double by = (then.size() ? back(then, loud, &to) : back(to, loud)) - back(from, loud);
        holds(std::abs(by) > 1.0, what, by);
    }
};
} // namespace

void micPreEffect(const char* rom, int events, uint32_t seed) {
    micHanded(rom, seed);
    MicLevels v(rom);
    constexpr std::pair<int, int> kComp { kVc2MicType, 1 }, kLimit { kVc2MicType, 2 }, kSuppress { kVc2MicType, 3 };
    v.near("OFF and flat changes the mic", {}, {}, 0.0);
    v.under("the left input is in the mic's word", {}, { kMid, kLoud, true }, -80.0);
    v.near("Pre Gain isn't in decibels", { { kVc2MicGain, 12 } }, {}, 12.0);
    v.near("OFF's level at 64 isn't half", { { 0x51e, 64 } }, {}, -5.95);
    v.near("OFF takes the suppressor's level", { { 0x51f, 0 } }, {}, 0.0);
    v.under("NS has no level of its own", { kSuppress, { 0x51f, 0 } }, {}, -80.0);
    // A shelf's whole gain is far from its Freq, so its lift at the tone is only bounded
    v.over("EQ Low Gain doesn't lift the low", { { 0x511, 6 }, { 0x512, 27 } }, { kLow, kMiddle }, 8.0);
    v.near("EQ Low Gain moves the high", { { 0x511, 6 }, { 0x512, 27 } }, { kHigh, kMiddle }, 0.0);
    v.near("EQ Mid Gain isn't its own at its Freq", { { 0x513, 13 }, { 0x515, 3 } }, {}, -12.0);
    v.over("EQ High Gain doesn't lift the high", { { 0x516, 3 }, { 0x517, 27 } }, { kHigh, kMiddle }, 8.0);
    // The chip loses a fifth of a dB at 60 Hz with everything flat, so this is held to the flat setting's own level
    const Tone low { kLow, kMiddle };
    v.near("EQ High Gain moves the low", { { 0x516, 3 }, { 0x517, 27 } }, low, v.back({}, low));
    v.squeezes("COMP keeps a loud tone and a quiet one as far apart", { kComp, { 0x506, 64 } });
    v.under("LIMIT leaves a loud tone", { kLimit }, { kMid, kLoud }, -4.0);
    v.under("LIMIT's Level at 0 isn't silent", { kLimit, { 0x50e, 0 } }, {}, -80.0);
    v.changed("LIMIT's Threshold is without effect", { kLimit, { 0x50b, 0 } }, { kLimit, { 0x50b, -40 } });
    v.changed("LIMIT's Ratio is without effect", { kLimit, { 0x50a, 0 } }, { kLimit, { 0x50a, 3 } });
    v.changed("LIMIT's Ratio, chosen before it, is without effect", { kLimit, { 0x50a, 0 } }, { { 0x50a, 3 } },
              { kLimit, { 0x50a, 3 } });
    v.under("NS leaves a tone under its threshold", { kSuppress, { 0x50f, -20 } }, { kMid, kQuiet }, -10.0);
    v.near("NS changes a tone over its threshold", { kSuppress, { 0x50f, -40 } }, {}, 0.0);
    std::printf("vc2 mic's levels: %d samples, %d different\n", v.tried, v.different);
    const XtFxControl ranges(rom, nullptr, vc2Fx());
    unitAgainstReference(rom, events, seed, vc2Way(), "mic", [&ranges](XtFxControl& a, XtFxControl& b, Rng& r) {
        const XtFxMic m = vc2MicAsked(drawnMic(ranges, r));
        for (XtFxControl* c : { &a, &b }) {
            c->mic(m);
            c->update();
        }
    });
}
} // namespace xtfxcheck
#endif
