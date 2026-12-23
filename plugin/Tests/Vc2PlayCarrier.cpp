// VSynthEmuVc2PlayTest's checks of the carrier's input (v800; PluginBuses.h, research/VC2_FEATURES_PLAN.md step 1), on
// the disk image's Processor patches (Patch Category 10 and 11), whose carrier is the outside sound: with a saw a fifth
// above the mic's on the sidechain, the processor against the part driven directly with the same frames in word 4, bit
// for bit; heard, and nothing allocated; a silent carrier, or none, the part's output with word 4 at 0, as before v800;
// the MIC IN card's level and NO CARRIER.  A keyboard patch plays the same whatever the sidechain has.  A host block
// longer than the input holds, a mono sidechain, 48 kHz; the buses each mode has and the layouts taken.
#include "TestAllocations.h"
#include "TestPatches.h"
#include "Vc2PlayDirect.h"
#include "Vc2PlayRig.h"
#include "../Source/PluginBuses.h"
#include "../Source/UiVc2Mic.h"
#include "../Source/Vc2PatchFile.h"
#include "../Source/Vc2PatchStore.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <numbers>

namespace {
constexpr double kRate = 44100.0, kOtherRate = 48000.0;
constexpr int kCategory = 0x12c, kProcessorOne = 10, kProcessorTwo = 11;   // [FW] Patch Category, Processor Type 1, 2
constexpr int kFrames = 87 * kVc2PlayBlock;       // a second
constexpr int kLongBlock = 8192;                  // past what the input takes at a time
constexpr int kCarrierLine = 6;                   // the MIC IN card's Carrier level
constexpr double kSilent = 1e-9, kClearly = 10.0;   // a power heard; one over another, 10 dB

enum class Carrier { stereo, mono, silent, off };

// The sidechain's sound: the rig's saw a fifth up, by reading it at three frames for two
float carrierSaw(int frame, int side) { return vc2PlayInput(frame + frame / 2, side); }

struct Played {
    std::vector<float> out;   // L and R a frame
    int64_t allocations = 0;
    double power() const {
        double sum = 0.0;
        for (const float x : out) sum += (double)x * x;
        return sum / (double)out.size();
    }
    bool finite() const {
        return std::ranges::all_of(out, [](float x) { return std::isfinite(x); });
    }
};

// `frames` of the saw on the mic and `c` on the sidechain through processBlock, `block` at a time,
// `before(at, midi)` ahead of each block, for its MIDI (none without) and a patch loaded
Played play(VSynthEmuProcessor& p, Carrier c, int frames, int block,
            const std::function<void(int, juce::MidiBuffer&)>& before = {}) {
    Played r;
    const int sides = c == Carrier::off ? 0 : c == Carrier::mono ? 1 : 2;
    const auto sidechain = [c](int frame, int s) { return c == Carrier::silent ? 0.0f : carrierSaw(frame, s); };
    juce::AudioBuffer<float> buf(2 + sides, block);
    r.out.reserve((size_t)(2 * frames));
    for (int at = 0; at < frames; at += block) {
        for (int i = 0; i < block; ++i) {
            for (int s = 0; s < 2; ++s) buf.setSample(s, i, vc2PlayInput(at + i, s));
            for (int s = 0; s < sides; ++s) buf.setSample(2 + s, i, sidechain(at + i, s));
        }
        juce::MidiBuffer midi;
        if (before) before(at, midi);
        Allocations::counting() = true;
        p.processBlock(buf, midi);
        Allocations::counting() = false;
        for (int i = 0; i < block; ++i)
            for (int s = 0; s < 2; ++s) r.out.push_back(buf.getSample(s, i));
    }
    r.allocations = Allocations::made().exchange(0);
    return r;
}

// The same frames through the part driven directly, `c`'s carrier in word 4 or none; or `then`'s
struct Then {
    std::vector<Vc2PlayDirect::Message> messages;   // its MIDI
    const std::vector<uint8_t>* next = nullptr;     // the patch given in the first's place, at frame `from`
    int from = 0;
    long ahead = 0;                                 // answered: the blocks made in waits
};
std::vector<float> directly(const std::vector<uint8_t>& store, Carrier c, int frames, int block,
                            Then* then = nullptr) {
    Vc2PlayDirect direct(&store);
    std::vector<float> l((size_t)block), r(l), cl(l), cr(l), outL(l), outR(l), out;
    const std::vector<Vc2PlayDirect::Message> none;
    const juce::ScopedNoDenormals flushed;
    for (int at = 0; at < frames; at += block) {
        for (int i = 0; i < block; ++i) {
            l[(size_t)i] = vc2PlayInput(at + i, 0);
            r[(size_t)i] = vc2PlayInput(at + i, 1);
            cl[(size_t)i] = carrierSaw(at + i, 0);
            cr[(size_t)i] = carrierSaw(at + i, c == Carrier::mono ? 0 : 1);
        }
        if (then != nullptr && at == then->from) direct.give(*then->next);
        const bool sound = c == Carrier::stereo || c == Carrier::mono;
        direct.host(l.data(), r.data(), block, then != nullptr ? then->messages : none, outL.data(), outR.data(),
                    sound ? Vc2PartPlayer::Sides { cl.data(), cr.data() } : Vc2PartPlayer::Sides {});
        for (int i = 0; i < block; ++i) {
            out.push_back(std::isfinite(outL[(size_t)i]) ? outL[(size_t)i] : 0.0f);
            out.push_back(std::isfinite(outR[(size_t)i]) ? outR[(size_t)i] : 0.0f);
        }
    }
    if (then != nullptr) then->ahead = direct.ahead;
    return out;
}

// The left side's power at `hertz`, by one bin of a Fourier sum
double powerAt(const Played& played, double hertz, double rate) {
    double re = 0.0, im = 0.0;
    const size_t frames = played.out.size() / 2;
    for (size_t i = 0; i < frames; ++i) {
        const double turn = 2.0 * std::numbers::pi * hertz * (double)i / rate;
        re += (double)played.out[2 * i] * std::cos(turn);
        im += (double)played.out[2 * i] * std::sin(turn);
    }
    return (re * re + im * im) / ((double)frames * (double)frames);
}

long differ(const std::vector<float>& a, const std::vector<float>& b) {
    long n = a.size() == b.size() ? 0 : 1;
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) n += a[i] != b[i] ? 1 : 0;
    return n;
}

// A processor with the patch at `file`, its sidechain as `c` has it
std::unique_ptr<VSynthEmuProcessor> with(TestChecks& check, const juce::File& file, Carrier c, double rate = kRate) {
    auto p = vc2Processor(check, file, rate);
    if (c != Carrier::mono && c != Carrier::off) return p;
    auto layout = p->getBusesLayout();
    layout.inputBuses.getReference(kCarrierBus) =
        c == Carrier::mono ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::disabled();
    check(p->setBusesLayout(layout), "the sidechain should go mono or off");
    return p;
}

// The MIC IN card on a Processor patch: with the carrier sounding its level and its check ticked; silent for more
// than a second, NO CARRIER and the sidechain named
void card(TestChecks& check, VSynthEmuProcessor& p, const std::string& name) {
    using Vc2Mic::State;
    const auto carrier = [&p] { return Vc2Mic::checks(p)[Vc2Mic::kCarrierCheck]; };
    check(carrier().state == State::ok && !Vc2Mic::stateLines(p)[kCarrierLine].startsWith("-inf"),
          name + "with a carrier the MIC IN card should tick it and show its level");
    play(p, Carrier::silent, kFrames + 4 * kVc2PlayBlock, kVc2PlayBlock);
    check(carrier().state == State::silent && carrier().why.contains("sidechain") &&
              Vc2Mic::stateLines(p)[kCarrierLine] == "-inf dBFS",
          name + "a second without a carrier should fail its check and name the sidechain");
    const auto all = Vc2Mic::checks(p);
    const bool first = all[0].state == State::ok && all[1].state == State::ok && all[2].state == State::ok;
    const juce::String chip = Vc2Mic::chipWord(p);
    check(!first || chip == "NO CARRIER", name + "the chip should say NO CARRIER, not " + chip.toStdString());
}

// A Processor patch, each way its sidechain can be
void processorPatch(TestChecks& check, const juce::File& file, const std::vector<uint8_t>& store, bool every) {
    const std::string name = file.getFileName().toStdString() + " with a carrier: ";
    auto p = with(check, file, Carrier::stereo);
    const Played heard = play(*p, Carrier::stereo, kFrames, kVc2PlayBlock);
    check(differ(heard.out, directly(store, Carrier::stereo, kFrames, kVc2PlayBlock)) == 0,
          name + "the processor's sound isn't the part's own with it in word 4");
    check(heard.finite() && heard.allocations == 0, name + "not finite, or allocations in processBlock");
    const std::vector<float> without = directly(store, Carrier::off, kFrames, kVc2PlayBlock);
    check(differ(heard.out, without) > 0, name + "it changes nothing");
    card(check, *p, name);
    for (const Carrier c : { Carrier::silent, Carrier::off })
        check(differ(play(*with(check, file, c), c, kFrames, kVc2PlayBlock).out, without) == 0,
              name + (c == Carrier::off ? "off" : "silent") + ", it should play as with word 4 at 0");
    std::printf("vc2play carrier: %s power %.3g with a carrier, %.3g without\n", file.getFileName().toRawUTF8(),
                heard.power(), Played { without }.power());
    if (!every) return;
    check(differ(play(*with(check, file, Carrier::mono), Carrier::mono, kFrames, kVc2PlayBlock).out,
                 directly(store, Carrier::mono, kFrames, kVc2PlayBlock)) == 0,
          name + "a mono one should be on both its sides");
    auto big = with(check, file, Carrier::stereo);
    big->prepareToPlay(kRate, kLongBlock);
    check(differ(play(*big, Carrier::stereo, 4 * kLongBlock, kLongBlock).out,
                 directly(store, Carrier::stereo, 4 * kLongBlock, kLongBlock)) == 0,
          name + "a long host block's isn't the part's own");
    auto other = with(check, file, Carrier::stereo, kOtherRate);
    const Played there = play(*other, Carrier::stereo, kFrames, kVc2PlayBlock);
    check(there.finite() && there.allocations == 0 && there.power() > kSilent, name + "at 48 kHz it isn't heard");
    // The host's frames are the same saw, at 48 kHz so much higher; taken as 44.1 kHz ones it would come back lower
    constexpr double kFifthUp = 330.0 * kOtherRate / kRate, kUnmoved = 330.0;
    const double right = powerAt(there, kFifthUp, kOtherRate), wrong = powerAt(there, kUnmoved, kOtherRate);
    std::printf("vc2play carrier: at 48 kHz power %.3g at %.1f Hz, %.3g at %.1f Hz\n", right, kFifthUp, wrong,
                kUnmoved);
    check(right > kClearly * wrong, name + "at 48 kHz it isn't at its own pitch");
}

// A Processor patch loaded after a Keyboard one whose voices were stolen: a steal's wait has the part's blocks run
// ahead of the host, so what the inputs hold for those is passed over, the carrier's beside the mic's, and stays so
struct Loaded {
    juce::File file;
    std::vector<uint8_t> store;
};
void afterStolenVoices(TestChecks& check, const Loaded& keys, const Loaded& processor) {
    constexpr int kFrom = 40 * kVc2PlayBlock, kNotes = 40, kFirst = 700, kApart = 97, kLowest = 48;
    constexpr uint8_t kNoteOn = 0x90, kVelocity = 100;
    Then then { {}, &processor.store, kFrom };
    for (int i = 0; i < kNotes; ++i)
        then.messages.push_back({ kFirst + kApart * i, kNoteOn, (uint8_t)(kLowest + i), kVelocity });
    const auto want = directly(keys.store, Carrier::stereo, kFrames, kVc2PlayBlock, &then);
    check(then.ahead > 0, "stolen voices should have blocks run ahead");
    auto p = with(check, keys.file, Carrier::stereo);
    const Played got = play(*p, Carrier::stereo, kFrames, kVc2PlayBlock, [&](int at, juce::MidiBuffer& midi) {
        for (const auto& m : then.messages)
            if (m.frame >= at && m.frame < at + kVc2PlayBlock)
                midi.addEvent(juce::MidiMessage(m.status, m.data1, m.data2), m.frame - at);
        if (at != kFrom) return;
        check(p->loadVc2Patch(processor.file), "the Processor patch should load over the Keyboard one");
        p->vc2Play().tick();
    });
    const long unlike = differ(got.out, want);
    std::printf("vc2play carrier: loaded after stolen voices, %ld blocks ahead, %ld samples differ\n", then.ahead,
                unlike);
    check(unlike == 0, "after blocks that ran ahead the carrier isn't at its own place");
}

void buses(TestChecks& check) {
    VSynthEmuProcessor synth(PluginMode::vsynth), vc2(PluginMode::vc2);
    const auto has = [](VSynthEmuProcessor& p, int in, int out) {
        return p.getBusCount(true) == in && p.getBusCount(false) == out;
    };
    check(has(synth, 1, 1), "the V-Synth should have one input and one output");
    check(has(vc2, 2, 1), "the VC-2 should have a sidechain beside its input");
    auto layout = vc2.getBusesLayout();
    layout.inputBuses.getReference(0) = juce::AudioChannelSet::disabled();
    check(vc2.setBusesLayout(layout) && !vc2.hasInput(), "a sidechain alone should not count as the mic's input");
    layout.inputBuses.getReference(kCarrierBus) = juce::AudioChannelSet::create5point1();
    check(!vc2.checkBusesLayoutSupported(layout), "a 5.1 sidechain should be refused");
}
} // namespace

void vc2PlayCarrierChecks(TestChecks& check, const std::vector<DiskPatch>& patches, const juce::File& work) {
    buses(check);
    int types[2] = {};
    bool keyboard = false;
    Loaded keys, processors;
    for (const DiskPatch& patch : patches) {
        Vc2PatchFile read;
        if (!vc2PatchRead(patch.bytes.data(), patch.bytes.size(), read)) continue;
        const int category = xtStoreValue(vc2Store(), read.store, kCategory);
        const bool processor = category == kProcessorOne || category == kProcessorTwo;
        if (processor ? types[category - kProcessorOne]++ > 0 : keyboard) continue;   // the first of each kind
        const juce::File file = work.getChildFile(patch.name);
        writeTestFile(file, patch.bytes);
        if (processor) {
            processorPatch(check, file, read.store, category == kProcessorOne);
            processors = { file, read.store };
            continue;
        }
        keyboard = true;
        keys = { file, read.store };
        auto p = with(check, file, Carrier::stereo);
        check(differ(play(*p, Carrier::stereo, kFrames, kVc2PlayBlock).out,
                     directly(read.store, Carrier::off, kFrames, kVc2PlayBlock)) == 0,
              patch.name + ": a keyboard patch should play the same whatever the sidechain has");
        check(Vc2Mic::chipWord(*p) != "NO CARRIER", patch.name + ": a keyboard patch has no carrier to miss");
    }
    std::printf("vc2play carrier: %d patches of Processor Type 1, %d of Type 2\n", types[0], types[1]);
    check(types[0] > 0 && types[1] > 0 && keyboard, "the disk image should hold a patch of each Processor Type");
    if (keyboard && types[0] + types[1] > 0) afterStolenVoices(check, keys, processors);
}
