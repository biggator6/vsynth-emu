// VSynthEmuVc2PlayTest's checks of the mic's path with the Effects on (v806; HARDWARE_FIRMWARE.md {#vc2-mic-path}), on a
// Processor patch, whose carrier comes by the chip too: the processor against the part driven directly through a Vc2Fx
// of its own, bit for bit, the mic and the carrier both sounding.  Then the mic's samples as the part itself hears them,
// apart from the reference: through the chip a block and the pre-effect's look-ahead later than round it, alike and
// at its level, and a loud sidechain not in them.
#include "Vc2PlayBuses.h"
#include "../Source/XtEncoded.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace {
using namespace Vc2Buses;
constexpr double kRate = 44100.0;
constexpr int kFrames = 87 * kVc2PlayBlock;               // a second
constexpr int kPart = Vc2PartPlayer::kBlock, kHeard = 512;   // blocks of the part's own
constexpr double kNear = 0.2;                             // dB: the chip's EQ, flat, is that much down at 60 Hz
constexpr double kSame = 0.998;                           // the two's correlation where they line up: its lows' phase turns
constexpr size_t kSettled = 8192;                         // frames past the chip's fade in as the unit starts, 70 ms
// The delays tried, under a cycle of the saw's; and the pre-effect's look-ahead, its impulse's delay on the chip
constexpr int kMostLate = 6 * kPart, kLookAhead = 137;
constexpr int kEqMid = 1, kDown = -6;                     // v807: the factory's second setting; a Pre Gain in dB
constexpr float kInTune= 0.003f;                         // the tracked period's, 5 cents
constexpr float kSilent = 0x1p-20f;                      // and what its rounding may leave

// The mic as the part hears it, over a saw on the mic (`mic`) and on the sidechain (`carrier`)
std::vector<float> heardMic(VSynthEmuProcessor& p, bool mic, bool carrier) {
    p.prepareToPlay(kRate, kPart);
    std::vector<float> heard;
    juce::AudioBuffer<float> buf(4, kPart);
    for (int b = 0; b < kHeard; ++b) {
        for (int i = 0; i < kPart; ++i)
            for (int s = 0; s < 4; ++s)
                buf.setSample(s, i, (s < 2 ? mic : carrier) ? vc2PlayInput(b * kPart + i, s % 2) : 0.0f);
        juce::MidiBuffer midi;
        p.vc2Play().tick();   // v807: a setting moved reaches the chip
        p.processBlock(buf, midi);
        const float* block = p.vc2Play().player()->part().mixer.b.mic;
        heard.insert(heard.end(), block, block + kPart);
    }
    return heard;
}

// Where `late` lines up with `now` best: how many frames later, how alike there, and how much louder in dB
struct Lined {
    int frames = 0;
    double alike = 0.0, dB = 0.0;
};
Lined lined(const std::vector<float>& now, const std::vector<float>& late) {
    Lined best;
    for (int by = 0; by <= kMostLate; ++by) {
        double both = 0.0, a = 0.0, b = 0.0;
        for (size_t i = kSettled; i < now.size(); ++i) {
            const double x = now[i - (size_t)by], y = late[i];
            both += x * y;
            a += x * x;
            b += y * y;
        }
        const double alike = a > 0.0 && b > 0.0 ? both / std::sqrt(a * b) : 0.0;
        if (alike > best.alike) best = { by, alike, 10.0 * std::log10(b / a) };
    }
    return best;
}
} // namespace

void vc2PlayMicChecks(TestChecks& check, const juce::File& file, const std::vector<uint8_t>& store) {
    const std::string name = file.getFileName().toStdString() + ", the mic through the chip: ";
    const std::string rom4 = xtSynthVc2RomPath();
    auto p = vc2ProcessorWithEffects(check, file, kRate);
    const auto tick = [&p](int, juce::MidiBuffer&) { p->vc2Play().tick(); };
    const Played got = play(*p, Carrier::stereo, kFrames, kVc2PlayBlock, tick);
    Then through;
    through.fxRom = &rom4;
    const long unlike = differ(got.out, directly(store, Carrier::stereo, kFrames, kVc2PlayBlock, &through));
    check(unlike == 0, name + std::to_string(unlike) + " samples aren't the part's own with the chip's words");
    check(got.finite() && got.allocations == 0, name + "not finite, or allocations in processBlock");
    auto alone = vc2ProcessorWithEffects(check, file, kRate);
    const Played without = play(*alone, Carrier::silent, kFrames, kVc2PlayBlock,
                                [&alone](int, juce::MidiBuffer&) { alone->vc2Play().tick(); });
    check(differ(got.out, without.out) > 0, name + "the carrier changes nothing");

    auto dry = vc2Processor(check, file, kRate);
    auto wet = vc2ProcessorWithEffects(check, file, kRate);
    const Lined mic = lined(heardMic(*dry, true, false), heardMic(*wet, true, false));
    std::printf("vc2play mic: through the chip %d frames later than round it, %.5f alike, %+.2f dB\n", mic.frames,
                mic.alike, mic.dB);
    const auto period = [](VSynthEmuProcessor& q) { return q.vc2Play().player()->part().tracker.period(); };
    check(period(*dry) > 0.0f && std::fabs(period(*wet) / period(*dry) - 1.0f) < kInTune,
          name + "the pitch tracker doesn't hear the mic's pitch");
    check(mic.frames == kPart + kLookAhead, name + "it should be a block and the look-ahead later than round it");
    check(mic.alike > kSame && std::fabs(mic.dB) < kNear, name + "flat, it should be the mic as it came");
    // v807: a setting moved in play is heard, and one chosen after it: the first's Pre Gain at −6 dB, then the second,
    // the factory's EQ MID, whose Pre Gain is still at 0 and whose EQ is not flat
    PluginVc2Mics& mics = wet->vc2Play().mics();
    mics.set(kVc2MicGain, kDown);
    const Lined quieter = lined(heardMic(*dry, true, false), heardMic(*wet, true, false));
    std::printf("vc2play mic: Pre Gain %d dB, %+.2f dB heard\n", kDown, quieter.dB);
    check(std::fabs(quieter.dB - kDown) < kNear, name + "Pre Gain moved in play should be heard");
    mics.choose(kEqMid);
    const Lined shaped = lined(heardMic(*dry, true, false), heardMic(*wet, true, false));
    std::printf("vc2play mic: EQ MID, %+.2f dB heard, %.5f alike\n", shaped.dB, shaped.alike);
    check(shaped.dB > kDown + 1.0 && shaped.alike < mic.alike - 0.001, name + "another setting chosen should be heard");
    auto other = vc2ProcessorWithEffects(check, file, kRate);
    const std::vector<float> none = heardMic(*other, false, true);
    check(std::ranges::all_of(none, [](float x) { return std::fabs(x) <= kSilent; }),
          name + "the sidechain is in the mic");
}
