// The VC-2's run with a sidechain: see Vc2PlayBuses.h (v800; its own file from v806).
#include "Vc2PlayBuses.h"
#include "TestAllocations.h"
#include <algorithm>
#include <cmath>

namespace Vc2Buses {
namespace {
// The sidechain's sound: the rig's saw a fifth up, by reading it at three frames for two
float carrierSaw(int frame, int side) { return vc2PlayInput(frame + frame / 2, side); }
} // namespace

double Played::power() const {
    double sum = 0.0;
    for (const float x : out) sum += (double)x * x;
    return sum / (double)out.size();
}

bool Played::finite() const {
    return std::ranges::all_of(out, [](float x) { return std::isfinite(x); });
}

Played play(VSynthEmuProcessor& p, Carrier c, int frames, int block,
            const std::function<void(int, juce::MidiBuffer&)>& before) {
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

std::vector<float> directly(const std::vector<uint8_t>& store, Carrier c, int frames, int block, Then* then) {
    Vc2PlayDirect direct(&store, then != nullptr ? then->fxRom : nullptr);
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
        if (then != nullptr && then->next != nullptr && at == then->from) direct.give(*then->next);
        direct.fxTick();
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

long differ(const std::vector<float>& a, const std::vector<float>& b) {
    long n = a.size() == b.size() ? 0 : 1;
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) n += a[i] != b[i] ? 1 : 0;
    return n;
}

} // namespace Vc2Buses
