// xt_sampler (XT_SAMPLER_MAIN, v721): XtSampler against rom.2's own recorder in the interpreter.  Each case draws a
// SAMPLING screen's settings and runs the firmware's set-up (0x894a7100) on them, its parameter reader hooked to answer
// from the case, the wave store's getters for a take in sample memory; what it asks of the effect chip's routing is
// kept and compared with what the plugin asks for RESAMPL and for its input (ANALOG).  Then block after block, as the
// audio task does, the recorder (0x894a6e80) on random int32 words, quiet and loud and at the ends of the range, with
// START (0x894a6a10), which a trigger's message and the count-in's end also call, and STOP (0x894a6ad0) at any block,
// and (v722) MIDI messages into its handler (0x894a7e20), against the port's.  Each block compares the state, the
// frames recorded and the four peaks; a stop compares the whole take.  The take's capacity is made small in some cases,
// so that the recorder stops itself.
// xt_sampler <rom> [cases] [seed]; XT_SAMPLER_FIRST=1 says where the first cases differ, XT_SAMPLER_STOP=1 stops there.
#ifdef XT_SAMPLER_MAIN
#include "XtFwMachine.h"
#include "XtHarnessRun.h"
#include "XtSampler.h"
#include "XtSamplerLevels.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <iterator>
#include <map>
#include <random>
#include <vector>

namespace {
constexpr uint32_t kRecorder = 0x89ceb8f4;                             // [FW 0x894daac0] the recorder object
constexpr uint32_t kSetup = 0x894a7100, kBlock = 0x894a6e80;          // [FW] its set-up and the audio task's call
constexpr uint32_t kStart = 0x894a6a10, kStop = 0x894a6ad0;           // [FW] START and STOP
constexpr uint32_t kMessage = 0x894a7e20;                              // [FW 0x894a8110] (recorder, bytes, an argument)
constexpr uint32_t kScreenOpen = 0x1b8;                                // [FW] a message is dropped without it
constexpr uint32_t kBytes = xtfw::kHeap - 0x100;                       // the message's, below the heap
constexpr uint32_t kParameter = 0x8947d310;                           // [FW 0x894a738c] (block, ID) → the value
constexpr uint32_t kSizeOf = 0x8949ea30, kChunkOf = 0x8949ed70;       // [FW 0x894a73a4] [FW 0x894a73ac] the take's memory
constexpr uint32_t kWords = 0x89cf76f8;                               // [FW 0x894db232] the words the audio task copies
constexpr uint32_t kSource = 0x894af1e0, kType = 0x894af200;          // [FW 0x894a74b8] [FW 0x894a7820] the routing's
constexpr uint32_t kGain = 0x894af290, kOn = 0x894af2b0;              // [FW 0x894a7824] [FW 0x894a7828]
constexpr uint32_t kPreEffect = 0x894d3ed0;                           // [FW 0x894a7830]
// [FW] What the two routines call outside the recorder: the parameter block's object, the monitors, the metronome, the
// events' posts, the pre-effect's parameters, and at a stop the take's size, loop, stereo flag and store
constexpr uint32_t kOutside[] = { 0x894792e0, 0x894792f0, 0x89479bf0, 0x894da6d0, 0x894aee70, 0x894d3ee0, 0x894d3b70,
                                  0x894da750, 0x894da8b0, 0x894da920, 0x894da9e0, 0x894da820, 0x894da870, 0x894da850,
                                  0x894a1770, 0x894a27c0, 0x894a1960, 0x894a2560, 0x894a3250, 0x894a11f0 };
constexpr uint32_t kThreshold = 0x114, kCapacity = 0x118, kRecorded = 0x11c, kRing = 0x124;                    // [FW]
constexpr uint32_t kPeaks = 0x130, kState = 0x148, kSourceHeld = 0x150, kRingMemory = 0x12c;                   // [FW]
constexpr int kTypeId = 0x4f8, kSourceId = 0x4f9, kTriggerId = 0x4fa, kLevelId = 0x4fb, kPreId = 0x4fc;        // [FW]
constexpr int kGainId = 0x4fd, kMetronomeId = 0x50a, kCountInId = 0x50c;                                       // [FW]
constexpr int kAnalog = 0, kResample = 3;                             // [MAN] Input Source's first and fourth
constexpr int kAnalogCode = 0, kResampleCode = 4;                     // [FW 0x894a7446] [FW 0x894a7464] their routing's
constexpr long kTakeSamples = 0x100000;                               // more than any case records
constexpr int kBlockWords = XtSampler::kFrames * XtSampler::kWords;
constexpr int kSaid = 20;

struct Draws {
    std::mt19937 r;
    long in(long lo, long hi) { return lo + static_cast<long>(r() % static_cast<uint32_t>(hi - lo + 1)); }
    bool one(long of) { return in(1, of) == 1; }
};

struct Tally {
    long cases = 0, blocks = 0, takes = 0, itself = 0, level = 0, midi = 0, compared = 0, different = 0;
    bool failed = false;
};

struct Fw {
    xtfw::Machine m;
    XtSamplerLevels levels;                         // the port's reading of the same image
    std::map<int, int> settings;                    // the screen's, by parameter ID; 0 for the rest
    std::map<uint32_t, int> asked;                  // the routing's calls and their value
    explicit Fw(const std::string& rom) : m(rom) {
        levels.load(rom);
        for (const uint32_t a : kOutside) m.cpu.hook(a, [](Sh4& c) { c.ret(0); });
        m.cpu.hook(kParameter, [this](Sh4& c) {
            const auto at = settings.find(static_cast<int>(c.r[5]));
            c.ret(at == settings.end() ? 0u : static_cast<uint32_t>(at->second));
        });
        m.cpu.hook(kSizeOf, [](Sh4& c) { c.ret(static_cast<uint32_t>(kTakeSamples * 2)); });
        m.cpu.hook(kChunkOf, [](Sh4& c) { c.ret(xtfw::kSamp); });
        for (const uint32_t a : { kSource, kType, kGain, kOn, kPreEffect })
            m.cpu.hook(a, [this, a](Sh4& c) {
                asked[a] = static_cast<int8_t>(c.r[4]);
                c.ret(0);
            });
    }
    bool call(uint32_t addr, std::initializer_list<uint32_t> args) { return m.cpu.call(addr, args, xtfw::kStack); }
    int32_t field(uint32_t at) { return static_cast<int32_t>(m.cpu.rd32(kRecorder + at)); }
    void put(uint32_t at, long v) { m.cpu.wr32(kRecorder + at, static_cast<uint32_t>(v)); }
    std::vector<int16_t> take(long samples) {
        std::vector<int16_t> out(static_cast<size_t>(samples));
        m.cpu.read(xtfw::kSamp, out.data(), out.size() * sizeof(int16_t));
        return out;
    }
};

struct Case {
    Fw& fw;
    Draws& d;
    Tally& t;
    bool first;
    long n;
    XtSampler port {};
    std::vector<int16_t> take = std::vector<int16_t>(static_cast<size_t>(kTakeSamples)), ring {};

    void same(const char* what, long want, long have) {
        ++t.compared;
        if (want == have) return;
        ++t.different;
        if (first && t.different <= kSaid) std::printf("  case %ld: %s: firmware %ld, port %ld\n", n, what, want, have);
    }
    void run(uint32_t addr, std::initializer_list<uint32_t> args) {
        if (!fw.call(addr, args)) t.failed = true;
    }

    void setUp() {
        XtSampler::Setup s;
        s.type = static_cast<int>(d.in(0, 3));
        s.trigger = static_cast<XtSampler::Trigger>(d.in(0, 3));
        s.preTrigger = static_cast<int>(d.one(3) ? d.in(0, 100) : d.in(0, 3));   // [MAN] 0 to 1000 ms
        s.countIn = static_cast<int>(d.one(3) ? d.in(1, 2) : 0);
        const int gain = static_cast<int>(d.in(-12, 36));                         // [MAN] Pre Gain's range
        const bool input = d.one(2);
        const int level = static_cast<int>(d.in(0, 127));
        fw.settings = { { kTypeId, s.type }, { kSourceId, input ? kAnalog : kResample },
                        { kTriggerId, static_cast<int>(s.trigger) }, { kLevelId, level }, { kPreId, s.preTrigger }, { kGainId, gain },
                        { kMetronomeId, s.countIn ? 1 : 0 }, { kCountInId, s.countIn } };
        fw.asked.clear();
        fw.m.heap = xtfw::kHeap;
        fw.put(kRingMemory, 0);
        fw.put(kSourceHeld, -1);
        for (uint32_t w = 0; w < XtSampler::kWords; ++w) fw.put(kPeaks + 4 * w, 0);
        run(kSetup, { kRecorder });
        fw.put(kScreenOpen, 1);
        s.threshold = fw.levels.threshold(level);
        same("the threshold", fw.field(kThreshold), s.threshold);
        const int channels = XtSampler::channelsOf(s.type);
        ring.assign(static_cast<size_t>(XtSampler::ringFrames(s.preTrigger) * channels), 0);
        long samples = kTakeSamples;
        if (d.one(3)) {   // a take soon full
            samples = (XtSampler::ringFrames(s.preTrigger) + d.in(1, 1200)) * channels;
            fw.put(kCapacity, samples / channels);
        }
        const bool armed = port.arm(s, { take.data(), samples, ring.data() });
        same("armed", 1, armed);
        same("the ring's frames", fw.field(kRing), port.frames());
        same("the routing's source", fw.asked[kSource], input ? kAnalogCode : kResampleCode);
        same("the routing's type", fw.asked[kType], s.type);
        same("the routing's gain", fw.asked[kGain], gain);
        same("the routing's switch", fw.asked[kOn], 1);
        same("the pre-effect", fw.asked[kPreEffect], 0);
        places();
    }
    void places() {
        same("the state", fw.field(kState), static_cast<long>(port.state()));
        same("the frames recorded", fw.field(kRecorded), port.recorded());
        for (uint32_t w = 0; w < XtSampler::kWords; ++w)
            same("a peak", fw.field(kPeaks + 4 * w), port.peak(static_cast<int>(w)));
    }
    void block(int shift) {
        std::array<int32_t, kBlockWords> words {};
        static constexpr int32_t kEdges[] = { INT32_MIN, INT32_MAX, -1, 0, 0xffff, -0x10000 };
        for (int32_t& w : words)
            w = d.one(200) ? kEdges[d.in(0, static_cast<long>(std::size(kEdges)) - 1)]
                           : static_cast<int32_t>(d.r()) >> shift;
        if (d.one(6)) {   // a block as loud as LEVEL's threshold and no louder
            for (int32_t& w : words) w >>= 16;
            words[static_cast<size_t>(d.in(0, 31) * XtSampler::kWords + d.in(0, 1))] = fw.field(kThreshold);
        }
        const bool waited = port.state() == XtSampler::State::waiting;
        const bool going = port.state() == XtSampler::State::recording;
        fw.m.cpu.write(kWords, words.data(), sizeof words);
        run(kBlock, { kRecorder, kWords });
        port.block(words.data());
        t.level += waited && port.state() == XtSampler::State::recording;
        t.itself += going && port.state() == XtSampler::State::stopped;
        ++t.blocks;
        places();
    }
    // A MIDI message, those the handler knows more often, into both; true if it stopped the take
    bool message() {
        static constexpr int kStatuses[] = { 0x90, 0x9f, 0xfa, 0xfc, 0x80, 0xb0, 0xf8, 0xfb };
        const int status = d.one(4) ? static_cast<int>(d.in(0x80, 0xff)) : kStatuses[d.in(0, 7)];
        const bool going = port.state() == XtSampler::State::recording;
        const std::array<uint8_t, 4> bytes { static_cast<uint8_t>(status), static_cast<uint8_t>(d.in(0, 127)),
                                             static_cast<uint8_t>(d.in(0, 127)), 0 };
        fw.m.cpu.write(kBytes, bytes.data(), bytes.size());
        run(kMessage, { kRecorder, kBytes, kBytes });
        port.message(bytes[0]);
        ++t.midi;
        places();
        return going && port.state() == XtSampler::State::stopped;
    }
    void whole() {
        port.finish();
        ++t.takes;
        const long samples = port.frames() * port.channels();
        const std::vector<int16_t> want = fw.take(samples);
        t.compared += samples;
        for (long i = 0; i < samples; ++i)
            if (want[static_cast<size_t>(i)] != take[static_cast<size_t>(i)]) {
                --t.compared;
                same("a sample of the take", want[static_cast<size_t>(i)], take[static_cast<size_t>(i)]);
            }
    }
    void stop() {
        run(kStop, { kRecorder });
        port.stop();
        whole();
    }
    void play() {
        setUp();
        const long blocks = d.in(1, 160), startAt = d.in(0, 60), again = startAt + d.in(0, 20), stopAt = d.in(20, 160);
        int shift = static_cast<int>(d.in(1, 16));
        for (long b = 0; b < blocks && !t.failed; ++b) {
            if (b == startAt || b == again) {
                run(kStart, { kRecorder });
                port.start();
            }
            if (b == stopAt && port.state() != XtSampler::State::stopped) stop();
            if (d.one(12) && message()) whole();
            if (d.one(20)) shift = static_cast<int>(d.in(0, 16));
            if (d.one(10)) {   // the screen's meter read
                for (uint32_t w = 0; w < XtSampler::kWords; ++w) fw.put(kPeaks + 4 * w, 0);
                port.clearPeaks();
            }
            const bool stopped = port.state() == XtSampler::State::stopped;
            block(shift);
            if (!stopped && port.state() == XtSampler::State::stopped) whole();
        }
        if (port.state() == XtSampler::State::stopped || t.failed) return;
        stop();
        places();
    }
};
}  // namespace

int main(int argc, char** argv) {
    const auto args = xtHarnessArgs(argc, argv, "xt_sampler", 400, "XT_SAMPLER_FIRST", "XT_SAMPLER_STOP");
    if (!args) return 2;
    Fw fw(args->rom);
    if (!fw.m.ok || !fw.m.cpu.ptr(kRecorder, 0x1bc) || !fw.m.cpu.ptr(kWords, 4)) return xtHarnessNoImage("xt_sampler");
    Draws d { std::mt19937(args->seed) };
    Tally t;
    xtHarnessCases(*args, t, [&](long n) {
        Case c { .fw = fw, .d = d, .t = t, .first = args->first, .n = n };
        c.play();
    });
    std::printf("sampler: %ld cases, %ld blocks, %ld takes, %ld stopped full, %ld by level, %ld messages, ",
                t.cases, t.blocks, t.takes, t.itself, t.level, t.midi);
    std::printf("%ld compared, %ld different\n", t.compared, t.different);
    return xtHarnessVerdict("xt_sampler", t, fw.m.cpu.error());
}
#endif
