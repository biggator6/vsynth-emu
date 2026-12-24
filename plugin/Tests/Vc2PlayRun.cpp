// VSynthEmuVc2PlayTest's run (Vc2PlayRig.h; v455's moved here in v458, so the dry runs and the effects run are one): the
// host's MIDI and input through the processor's processBlock, beside the part driven directly, and what processBlock
// allocated, counted by this program's own operator new and delete (TestAllocations.h, v664).
#include "TestAllocations.h"
#include "Vc2PlayDirect.h"
#include "Vc2PlayRig.h"
#include "../Source/Vc2PatchSave.h"
#include "../Source/Vc2PatchStore.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace {
constexpr int kBlock = kVc2PlayBlock;
using Message = Vc2PlayDirect::Message;

// The host's MIDI: a chord, a controller, a bend, the chord let go, single notes, then a burst past the voices; v458
// CC 91 and 93, which the effects' driver keeps as well
std::vector<Message> hostMessages() {
    std::vector<Message> m = { { 700, 0x90, 60, 100 },  { 1500, 0x90, 64, 90 },  { 2300, 0x90, 67, 80 },
                               { 30001, 0xb0, 1, 64 },   { 45013, 0xe0, 0, 80 },  { 52003, 0xb0, 91, 40 },
                               { 60000, 0x80, 60, 0 },   { 60007, 0x80, 64, 0 },  { 60011, 0x80, 67, 0 },
                               { 61000, 0x91, 62, 110 }, { 66001, 0xb0, 93, 20 }, { 70100, 0x81, 62, 64 } };
    for (int k = 0; k < 40; ++k) m.push_back({ 72000 + 97 * k, 0x90, (uint8_t)(48 + k % 24), (uint8_t)(40 + k) });
    for (int k = 0; k < 40; ++k) m.push_back({ 80000 + 53 * k, 0x80, (uint8_t)(48 + k % 24), 0 });
    return m;
}
} // namespace

int vc2PlayMove(VSynthEmuProcessor& p, const juce::String& id) {
    auto* prm = p.apvts.getParameter(id);
    const int now = (int)std::lround(prm->convertFrom0to1(prm->getValue()));
    const int lo = (int)prm->getNormalisableRange().start, hi = (int)prm->getNormalisableRange().end;
    const int v = (now + lo) / 2 != now ? (now + lo) / 2 : hi;
    prm->setValueNotifyingHost(prm->convertTo0to1((float)v));
    return v;
}

double vc2PlayBlocks(VSynthEmuProcessor& p, int n, const juce::MidiMessage* first, bool input) {
    juce::AudioBuffer<float> buf(2, kBlock);
    double sum = 0.0;
    for (int b = 0; b < n; ++b) {
        for (int i = 0; i < kBlock; ++i)
            for (int ch = 0; ch < 2; ++ch) buf.setSample(ch, i, input ? vc2PlayInput(b * kBlock + i, ch) : 0.0f);
        juce::MidiBuffer midi;
        if (b == 0 && first != nullptr) midi.addEvent(*first, 0);
        p.processBlock(buf, midi);
        for (int ch = 0; ch < 2; ++ch) sum += std::pow((double)buf.getRMSLevel(ch, 0, kBlock), 2.0);
    }
    return std::sqrt(sum / (2.0 * n));
}

juce::File vc2PlayPatch(TestChecks& check, const juce::File& work, const juce::String& name,
                        std::initializer_list<std::pair<int, int>> sets) {
    std::vector<uint8_t> store = vc2DefaultStore(), bytes;
    for (const auto& [id, value] : sets) vc2StorePut(store, id, value);
    std::string why;
    check(vc2PatchWrite(store, bytes, &why), name.toStdString() + ": the patch should write: " + why);
    const juce::File file = work.getChildFile(name + ".p02");
    writeTestFile(file, bytes);
    return file;
}

Vc2KeyHeard vc2KeyHeard(VSynthEmuProcessor& p, int key) {
    constexpr int kBlocks = 60;
    Vc2KeyHeard h;
    juce::AudioBuffer<float> buf(2, kBlock);
    for (int b = 0; b < kBlocks; ++b) {
        buf.clear();
        juce::MidiBuffer midi;
        if (b == 0 && key >= 0) midi.addEvent(juce::MidiMessage::noteOn(1, key, juce::uint8(100)), 0);
        p.processBlock(buf, midi);
        for (int i = 0; i < kBlock; ++i) {
            const float x = buf.getSample(0, i), last = h.out.empty() ? 0.0f : h.out.back();
            h.peak = std::max(h.peak, std::abs(x));
            h.crossings += (last < 0.0f) != (x < 0.0f) ? 1 : 0;
            h.out.push_back(x);
        }
    }
    return h;
}

Vc2Played vc2PlayRun(VSynthEmuProcessor& p, Vc2PlayDirect* direct, const std::function<void(int)>& before) {
    Vc2Played r;
    const std::vector<Message> messages = hostMessages();
    juce::AudioBuffer<float> buf(2, kBlock);
    std::vector<float> wantL(kBlock), wantR(kBlock), inL(kBlock), inR(kBlock);
    for (int b = 0; b < kVc2PlayBlocks; ++b) {
        const int from = b * kBlock;
        before(b);
        juce::MidiBuffer midi;
        for (const Message& m : messages)
            if (m.frame >= from && m.frame < from + kBlock)
                midi.addEvent(juce::MidiMessage(m.status, m.data1, m.data2), m.frame - from);
        for (int i = 0; i < kBlock; ++i) {
            inL[(size_t)i] = vc2PlayInput(from + i, 0);
            inR[(size_t)i] = vc2PlayInput(from + i, 1);
        }
        buf.copyFrom(0, 0, inL.data(), kBlock);
        buf.copyFrom(1, 0, inR.data(), kBlock);
        const auto began = std::chrono::steady_clock::now();
        Allocations::counting() = true;
        p.processBlock(buf, midi);
        Allocations::counting() = false;
        r.seconds += std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        if (direct != nullptr) {   // denormals flushed, as the SH-4 and processBlock have them
            const juce::ScopedNoDenormals flushed;
            direct->host(inL.data(), inR.data(), kBlock, messages, wantL.data(), wantR.data());
        }
        for (int i = 0; i < kBlock; ++i)
            for (int ch = 0; ch < 2; ++ch) {
                const float got = buf.getSample(ch, i), want = (ch ? wantR : wantL)[(size_t)i];
                r.finite = r.finite && std::isfinite(got);
                r.peak = std::max(r.peak, (double)std::fabs(got));
                r.sumSquares += (double)got * got;
                if (direct == nullptr || got == (std::isfinite(want) ? want : 0.0f)) continue;
                if (r.first < 0) r.first = from + i;
                ++r.differ;
            }
    }
    r.allocations = Allocations::made().exchange(0);
    return r;
}
