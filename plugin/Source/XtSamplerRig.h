#pragma once
// What the sampler's checks share (xt_sampler's, v721, and xt_metronome's, v723, moved here from the first): rom.2's
// recorder in the interpreter, its parameter reader hooked to answer from the case and the wave store's getters for a
// take in sample memory, what it asks of the effect chip's routing kept, a case's draws, and the two sides compared.
// XT_*_MAIN only.
#include "XtFwMachine.h"
#include "XtPreEffect.h"
#include "XtSamplerLevels.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace samplerrig {
inline constexpr uint32_t kRecorder = 0x89ceb8f4;                       // [FW 0x894daac0] the recorder object
inline constexpr uint32_t kSetup = 0x894a7100, kBlock = 0x894a6e80;     // [FW] its set-up and the audio task's call
inline constexpr uint32_t kStart = 0x894a6a10, kStop = 0x894a6ad0;      // [FW] START and STOP
inline constexpr uint32_t kMessage = 0x894a7e20;                        // [FW 0x894a8110] (recorder, bytes, an argument)
inline constexpr uint32_t kScreenOpen = 0x1b8;                          // [FW] a message is dropped without it
inline constexpr uint32_t kState = 0x148, kPeaks = 0x130, kSourceHeld = 0x150, kRingMemory = 0x12c;   // [FW]
inline constexpr uint32_t kBytes = xtfw::kHeap - 0x100;                 // the message's, below the heap
inline constexpr uint32_t kParameter = 0x8947d310;                      // [FW 0x894a738c] (block, ID) → the value
inline constexpr uint32_t kSizeOf = 0x8949ea30, kChunkOf = 0x8949ed70;  // [FW 0x894a73a4] [FW 0x894a73ac] the memory
inline constexpr uint32_t kWords = 0x89cf76f8;                          // [FW 0x894db232] the words the audio task copies
inline constexpr uint32_t kSource = 0x894af1e0, kType = 0x894af200;     // [FW 0x894a74b8] [FW 0x894a7820] the routing's
inline constexpr uint32_t kGain = 0x894af290, kOn = 0x894af2b0;         // [FW 0x894a7824] [FW 0x894a7828]
inline constexpr uint32_t kPreEffect = 0x894d3ed0;                      // [FW 0x894a7830] its type
inline constexpr uint32_t kPreEffectBytes = 0x894d3ee0;                 // [FW 0x894a7834] and its values (v724)
// [FW] What the recorder calls outside itself and its metronome: the parameter block's object, the monitors, the
// events' posts, and at a stop the take's size, loop, stereo flag and store
inline constexpr uint32_t kOutside[] = { 0x894792e0, 0x894792f0, 0x89479bf0, 0x894da6d0, 0x894aee70, 0x894d3b70,
                                         0x894a1770, 0x894a27c0, 0x894a1960, 0x894a2560, 0x894a3250,
                                         0x894a11f0 };
inline constexpr int kTypeId = 0x4f8, kSourceId = 0x4f9, kTriggerId = 0x4fa, kLevelId = 0x4fb, kPreId = 0x4fc;   // [FW]
inline constexpr int kGainId = 0x4fd, kMetronomeId = 0x50a, kClickLevelId = 0x50b, kCountInId = 0x50c;           // [FW]
inline constexpr int kBeatsId = 0x50e, kUnitId = 0x50f;                 // [FW]
inline constexpr int kPreEffectId = 0x4fe;                              // [FW 0x894a7516] Type, the values after it
inline constexpr long kTakeSamples = 0x100000;                          // more than any case records
inline constexpr int kSaid = 20;

struct Draws {
    std::mt19937 r;
    long in(long lo, long hi) { return lo + static_cast<long>(r() % static_cast<uint32_t>(hi - lo + 1)); }
    bool one(long of) { return in(1, of) == 1; }
};

struct Fw {
    xtfw::Machine m;
    XtSamplerLevels levels;                         // the port's reading of the same image
    std::map<int, int> settings;                    // the screen's, by parameter ID; 0 for the rest
    std::map<uint32_t, int> asked;                  // the routing's calls and their value
    std::array<uint8_t, kXtPreEffectValues> preEffectBytes {};   // the pre-effect's
    // `idle`: what else its check has no part in, doing nothing
    explicit Fw(const std::string& rom, std::initializer_list<uint32_t> idle = {}) : m(rom) {
        levels.load(rom);
        const auto nothing = [](Sh4& c) { c.ret(0); };
        for (const uint32_t a : kOutside) m.cpu.hook(a, nothing);
        for (const uint32_t a : idle) m.cpu.hook(a, nothing);
        m.cpu.hook(kParameter, [this](Sh4& c) {
            const auto at = settings.find(static_cast<int>(c.r[5]));
            c.ret(at == settings.end() ? 0u : static_cast<uint32_t>(at->second));
        });
        m.cpu.hook(kSizeOf, [](Sh4& c) { c.ret(static_cast<uint32_t>(kTakeSamples * 2)); });
        m.cpu.hook(kChunkOf, [](Sh4& c) { c.ret(xtfw::kSamp); });
        m.cpu.hook(kPreEffectBytes, [this](Sh4& c) {
            c.read(c.r[4], preEffectBytes.data(), preEffectBytes.size());
            c.ret(0);
        });
        for (const uint32_t a : { kSource, kType, kGain, kOn, kPreEffect })
            m.cpu.hook(a, [this, a](Sh4& c) {
                asked[a] = static_cast<int8_t>(c.r[4]);
                c.ret(0);
            });
    }
    bool whole() { return m.ok && m.cpu.ptr(kRecorder, 0x1bc) && m.cpu.ptr(kWords, 4); }
    bool call(uint32_t addr, std::initializer_list<uint32_t> args) { return m.cpu.call(addr, args, xtfw::kStack); }
    int32_t field(uint32_t at) { return static_cast<int32_t>(m.cpu.rd32(kRecorder + at)); }
    void put(uint32_t at, long v) { m.cpu.wr32(kRecorder + at, static_cast<uint32_t>(v)); }
    // The set-up as the screen's opening runs it, on `settings`; false if it failed
    bool setUp() {
        asked.clear();
        m.heap = xtfw::kHeap;
        put(kRingMemory, 0);
        put(kSourceHeld, -1);
        for (uint32_t w = 0; w < 4; ++w) put(kPeaks + 4 * w, 0);
        if (!call(kSetup, { kRecorder })) return false;
        put(kScreenOpen, 1);
        return true;
    }
    std::vector<int16_t> take(long samples) {
        std::vector<int16_t> out(static_cast<size_t>(samples));
        m.cpu.read(xtfw::kSamp, out.data(), out.size() * sizeof(int16_t));
        return out;
    }
};

struct Counts {
    long cases = 0, blocks = 0, compared = 0, different = 0;
    bool failed = false;
};

// One case's firmware and port, value against value
struct SideBySide {
    Fw& fw;
    Counts& counts;
    bool first;   // says where they differ
    long n;
    void same(const char* what, long want, long have) {
        ++counts.compared;
        if (want == have) return;
        ++counts.different;
        if (!first || counts.different > kSaid) return;
        std::printf("  case %ld: %s: firmware %ld, port %ld\n", n, what, want, have);
    }
    void run(uint32_t addr, std::initializer_list<uint32_t> args) {
        if (!fw.call(addr, args)) counts.failed = true;
    }
};
}  // namespace samplerrig
