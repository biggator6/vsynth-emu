// The V-Synth's controls read from the parameters (v664), which processBlock makes every block, by a list of the
// parameters looked up once (PluginControlReads.h):
// - nothing allocated or freed by it, counted by this program's own operator new and delete (TestAllocations.h); before
//   v664 each read made 2134 news and deletes;
// - the list is the readers' own lookups by name, in their order, every one found;
// - at settings drawn over every V-Synth parameter's range, the read by the list equals the read by name, and differs
//   from the one before it (so the draws reach the controls);
// - a MIDI edit not yet handed on is read the same by both.
// Said, not judged: how long each read takes.
#include "ControlsReadTest.h"
#include "TestAllocations.h"
#include "TestControls.h"
#include "TestMidi.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginProcessor.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>
#include <string>

namespace {
constexpr double kRate = 48000.0;
constexpr int kBlock = 480;
constexpr int kDraws = 6;
constexpr int kTimed = 2000;

// What one read of the controls allocates and frees
long readAllocates(const VSynthEmuProcessor& p) {
    Allocations::take();
    {
        const CountingAllocations counting;
        const XtSynth::Controls c = p.currentControls();
        (void)c;
    }
    return Allocations::take();
}

// Every V-Synth parameter but the encode settings (a change of those encodes a wave) to a value drawn over its range
void drawParameters(VSynthEmuProcessor& p, std::mt19937& rng) {
    const auto encode = Params::encodeParamIds();
    std::uniform_real_distribution<float> any(0.0f, 1.0f);
    for (auto* base : p.getParameters()) {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*>(base);
        if (ranged == nullptr || std::ranges::find(encode, ranged->paramID) != encode.end()) continue;
        ranged->setValueNotifyingHost(any(rng));
    }
}

// A read's time in nanoseconds, the mean of kTimed
template <class Read> double nanoseconds(const Read& read) {
    const auto from = std::chrono::steady_clock::now();
    for (int i = 0; i < kTimed; ++i) read();
    return std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - from).count() / kTimed;
}
}  // namespace

void controlsRead(TestChecks& check, const juce::File& rom) {
    VSynthEmuProcessor p;
    p.setRomFile(rom);
    setParam(p, Params::kOscType, 0);   // ANALOG, so the XT's path plays with no wave
    p.prepareToPlay(kRate, kBlock);
    const long made = readAllocates(p);
    check(made == 0, "the controls' read should allocate nothing: " + std::to_string(made) + " news and deletes");
    check(p.controlReadsInOrder(), "the list the controls are read by should be the readers' own lookups, in order");

    std::mt19937 rng(664);
    XtSynth::Controls before = p.currentControls();
    int unlike = 0, unmoved = 0;
    for (int d = 0; d < kDraws; ++d) {
        drawParameters(p, rng);
        const XtSynth::Controls listed = p.currentControls();
        unlike += listed == p.controlsByName() ? 0 : 1;
        unmoved += listed == before ? 1 : 0;
        before = listed;
    }
    check(unlike == 0, "the read by the list should equal the read by name at every drawn setting: " +
                           std::to_string(unlike) + " of " + std::to_string(kDraws) + " unlike");
    check(unmoved == 0, "and each draw should reach the controls");
    check(readAllocates(p) == 0, "nothing allocated at drawn settings either");

    playMessages(p, { controller(5, 100) });   // CC 5, Portamento Time: pending until the message thread hands it on
    const XtSynth::Controls edited = p.currentControls();
    check(edited.portaTime == 100 && edited == p.controlsByName(), "a MIDI edit not handed on, read the same by both");

    const double listNs = nanoseconds([&p] { return p.currentControls().portaTime; });
    const double nameNs = nanoseconds([&p] { return p.controlsByName().portaTime; });
    std::printf("midi: the controls' read, by the list %.0f ns, by name (as before v664) %.0f ns\n", listNs, nameNs);
}
