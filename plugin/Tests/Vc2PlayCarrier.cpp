// VSynthEmuVc2PlayTest's checks of the carrier's input (v800; PluginBuses.h, research/VC2_FEATURES_PLAN.md step 1), on
// the disk image's Processor patches (Patch Category 10 and 11), whose carrier is the outside sound: with a saw a fifth
// above the mic's on the sidechain, the processor against the part driven directly with the same frames in word 4, bit
// for bit; heard, and nothing allocated; a silent carrier, or none, the part's output with word 4 at 0, as before v800;
// the MIC IN card's level and NO CARRIER.  A keyboard patch plays the same whatever the sidechain has.  A host block
// longer than the input holds, a mono sidechain, 48 kHz; the buses each mode has and the layouts taken.
#include "TestPatches.h"
#include "Vc2PlayBuses.h"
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

using namespace Vc2Buses;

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
void afterStolenVoices(TestChecks& check, const Loaded& keys, const Loaded& processor, const std::string* fxRom) {
    constexpr int kFrom = 40 * kVc2PlayBlock, kNotes = 40, kFirst = 700, kApart = 97, kLowest = 48;
    constexpr uint8_t kNoteOn = 0x90, kVelocity = 100;
    Then then { {}, &processor.store, kFrom };
    for (int i = 0; i < kNotes; ++i)
        then.messages.push_back({ kFirst + kApart * i, kNoteOn, (uint8_t)(kLowest + i), kVelocity });
    then.fxRom = fxRom;
    const auto want = directly(keys.store, Carrier::stereo, kFrames, kVc2PlayBlock, &then);
    check(then.ahead > 0, "stolen voices should have blocks run ahead");
    auto p = fxRom != nullptr ? vc2ProcessorWithEffects(check, keys.file, kRate)
                              : with(check, keys.file, Carrier::stereo);
    const Played got = play(*p, Carrier::stereo, kFrames, kVc2PlayBlock, [&](int at, juce::MidiBuffer& midi) {
        for (const auto& m : then.messages)
            if (m.frame >= at && m.frame < at + kVc2PlayBlock)
                midi.addEvent(juce::MidiMessage(m.status, m.data1, m.data2), m.frame - at);
        if (at == kFrom)
            check(p->loadVc2Patch(processor.file), "the Processor patch should load over the Keyboard one");
        if (at == kFrom || fxRom != nullptr) p->vc2Play().tick();   // the effects' driver, ticked before each block
    });
    const long unlike = differ(got.out, want);
    std::printf("vc2play carrier: loaded after stolen voices%s, %ld blocks ahead, %ld samples differ\n",
                fxRom != nullptr ? " with the effects" : "", then.ahead, unlike);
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
            if (category == kProcessorOne) vc2PlayMicChecks(check, file, read.store);   // v806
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
    if (!keyboard || types[0] + types[1] == 0) return;
    const std::string rom4 = xtSynthVc2RomPath();
    afterStolenVoices(check, keys, processors, nullptr);
    afterStolenVoices(check, keys, processors, &rom4);   // v806: what the chip gave back is heard once
}
