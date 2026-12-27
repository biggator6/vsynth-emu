// xt_sampler (XT_SAMPLER_MAIN, v721): XtSampler against rom.2's own recorder in the interpreter.  Each case draws a
// SAMPLING screen's settings and runs the firmware's set-up (0x894a7100) on them, its parameter reader hooked to answer
// from the case, the wave store's getters for a take in sample memory; what it asks of the effect chip's routing is
// kept and compared with what the plugin asks for RESAMPL and for its input (ANALOG), and what it hands the pre-effects'
// driver with XtPreEffect.h's bytes (v724).  Then block after block, as the
// audio task does, the recorder (0x894a6e80) on random int32 words, quiet and loud and at the ends of the range, with
// START (0x894a6a10), which a trigger's message and the count-in's end also call, and STOP (0x894a6ad0) at any block,
// and (v722) MIDI messages into its handler (0x894a7e20), against the port's.  Each block compares the state, the
// frames recorded and the four peaks; a stop compares the whole take.  The take's capacity is made small in some cases,
// so that the recorder stops itself.
// xt_sampler <rom> [cases] [seed]; XT_SAMPLER_FIRST=1 says where the first cases differ, XT_SAMPLER_STOP=1 stops there.
#ifdef XT_SAMPLER_MAIN
#include "XtHarnessRun.h"
#include "XtSampler.h"
#include "XtSamplerLevels.h"
#include "XtSamplerRig.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <iterator>
#include <vector>

namespace {
using namespace samplerrig;
constexpr uint32_t kThreshold = 0x114, kCapacity = 0x118, kRecorded = 0x11c, kRing = 0x124;                    // [FW]
constexpr int kAnalog = 0, kResample = 3;                             // [MAN] Input Source's first and fourth
constexpr int kAnalogCode = 0, kResampleCode = 4;                     // [FW 0x894a7446] [FW 0x894a7464] their routing's
constexpr int kBlockWords = XtSampler::kFrames * XtSampler::kWords;

struct Tally : Counts {
    long takes = 0, itself = 0, level = 0, midi = 0;
};

struct Case : SideBySide {
    Case(Fw& f, Draws& draws, Tally& tally, bool say, long number)
        : SideBySide { f, tally, say, number }, d(draws), t(tally) {}
    Draws& d;
    Tally& t;
    XtSampler port;
    std::vector<int16_t> take = std::vector<int16_t>(static_cast<size_t>(kTakeSamples)), ring;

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
        const XtPreEffect pre = preEffect();
        for (size_t i = 0; i < pre.size(); ++i) fw.settings[kPreEffectId + static_cast<int>(i)] = pre[i];
        fw.preEffectBytes = {};
        t.failed |= !fw.setUp();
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
        same("the pre-effect", fw.asked[kPreEffect], pre[0]);
        const auto bytes = xtPreEffectBytes(pre);
        for (size_t i = 0; i < bytes.size(); ++i) same("a pre-effect's byte", fw.preEffectBytes[i], bytes[i]);
        places();
    }
    // Its settings (v724), of draws of their own so the rest of the case is what it was
    XtPreEffect preEffect() const {
        static constexpr std::array<std::array<int, 2>, std::tuple_size_v<XtPreEffect>> kRanges {   // [MAN] pp. 110-111
            { { 0, 3 }, { 0, 127 }, { 0, 127 }, { -50, 50 }, { 0, 24 }, { 0, 3 }, { -60, 0 }, { 0, 127 }, { -50, 50 },
              { 0, 24 }, { -60, 0 }, { 0, 127 } }
        };
        Draws own { std::mt19937(static_cast<uint32_t>(n) + 1) };
        XtPreEffect pre {};
        for (size_t i = 0; i < pre.size(); ++i) pre[i] = static_cast<int8_t>(own.in(kRanges[i][0], kRanges[i][1]));
        return pre;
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
    // [FW] the metronome's calls: xt_metronome's to check
    Fw fw(args->rom, { 0x894da750, 0x894da8b0, 0x894da920, 0x894da9e0, 0x894da820, 0x894da870, 0x894da850 });
    if (!fw.whole()) return xtHarnessNoImage("xt_sampler");
    Draws d { std::mt19937(args->seed) };
    Tally t;
    xtHarnessCases(*args, t, [&](long n) {
        Case c(fw, d, t, args->first, n);
        c.play();
    });
    std::printf("sampler: %ld cases, %ld blocks, %ld takes, %ld stopped full, %ld by level, %ld messages, ",
                t.cases, t.blocks, t.takes, t.itself, t.level, t.midi);
    std::printf("%ld compared, %ld different\n", t.compared, t.different);
    return xtHarnessVerdict("xt_sampler", t, fw.m.cpu.error());
}
#endif
