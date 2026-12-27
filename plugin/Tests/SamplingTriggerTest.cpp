// VSynthEmuSamplingTest's third part (SamplingRig.h; v722; HARDWARE_FIRMWARE.md {#sampler-triggers}): what starts a take.
// - Start with a trigger waits, and Start again records;
// - NOTE's is a note-on, not its end nor a controller; MIDI's the host's transport starting, or a MIDI start, whose stop
//   ends the take, and not one already going when it is armed;
// - LEVEL's is the input at Trigger Level, not under it; and the take then holds Pre Trigger's frames before it, the
//   sound's first where the XT's ring puts it;
// - no block allocates.
#include "SamplingRig.h"
#include "TestPlayHead.h"
#include <algorithm>
#include <cmath>

namespace {
using namespace SamplingRig;
using Trigger = XtSampler::Trigger;
constexpr int kWait = 10;            // blocks nothing should start in
constexpr int kLevel = 63;           // -12 dB
constexpr float kAt = 0.2512f;       // that
constexpr int kPre = 25;             // 250 ms
constexpr int kOneBlock = 32;        // the XT's
const juce::MidiMessage kNoteOff = juce::MidiMessage::noteOff(1, kKey);

struct Waits {
    TestChecks& check;
    Rig& r;
    TestPlayHead& head;
    std::string what;
    long made = 0;

    PluginSampling& s() const { return r.p.sampling(); }
    void block(std::initializer_list<juce::MidiMessage> messages = {}) {
        r.block(messages);
        made += r.made;
    }
    void is(Phase want, const char* when) const {
        check(s().phase() == want, what + ": " + when + " it is in phase " +
                                       std::to_string(static_cast<int>(s().phase())));
    }
    void armedAndStarted(Trigger trigger, const std::string& name) {
        what = name;
        s().set(PluginSampling::kTrigger, static_cast<int>(trigger));
        check(armed(r), what + ": not armed");
        s().start();
        for (int b = 0; b < kWait; ++b) block();
        is(Phase::waiting, "after Start");
    }
};

void byHand(Waits& w) {
    for (const Trigger t : { Trigger::midi, Trigger::level, Trigger::note }) {
        w.armedAndStarted(t, "by hand");
        w.s().start();
        w.block();
        w.is(Phase::recording, "after Start again");
        w.s().cancel();
    }
}

void byNote(Waits& w) {
    w.armedAndStarted(Trigger::note, "NOTE");
    w.block({ kNoteOff, juce::MidiMessage::noteOn(1, kKey, 0.0f), juce::MidiMessage::controllerEvent(1, 1, 64),
              juce::MidiMessage::midiStart() });
    w.is(Phase::waiting, "after what isn't a note");
    w.block({ juce::MidiMessage::noteOn(5, kKey, 0.5f) });
    w.is(Phase::recording, "after a note");
    w.block({ juce::MidiMessage::midiStop() });
    w.is(Phase::recording, "after a stop that isn't its own");
    w.s().cancel();
    w.block({ kNoteOff });
}

void byTransport(Waits& w) {
    w.head.moving = true;
    w.block();
    w.armedAndStarted(Trigger::midi, "MIDI");   // the transport going already
    w.block({ juce::MidiMessage::noteOn(1, kKey, 0.5f), kNoteOff });
    w.is(Phase::waiting, "after a note");
    w.head.moving = false;
    w.block();
    w.is(Phase::waiting, "after the transport's stop");
    w.head.moving = true;
    w.block();
    w.is(Phase::recording, "after the transport's start");
    w.head.moving = false;
    w.block();
    w.block();
    w.is(Phase::done, "after its stop");
    w.armedAndStarted(Trigger::midi, "MIDI's messages");
    w.block({ juce::MidiMessage::midiContinue() });
    w.is(Phase::waiting, "after a continue");
    w.block({ juce::MidiMessage::midiStart() });
    w.is(Phase::recording, "after a start");
    w.block({ juce::MidiMessage::midiStop() });
    w.block();
    w.is(Phase::done, "after a stop");
    w.s().cancel();
}

// A square at `level` into the input from the next block's first frame
void sound(Rig& r, float level) {
    r.input = [level](juce::AudioBuffer<float>& b) {
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < kBlock; ++i) b.setSample(ch, i, i / 50 % 2 ? -level : level);
    };
}

void byLevel(Waits& w, const juce::File& work, bool effects) {
    w.s().set(PluginSampling::kSource, PluginSampling::kInput);
    w.s().set(PluginSampling::kLevel, kLevel);
    w.s().set(PluginSampling::kPreTrigger, kPre);
    w.armedAndStarted(Trigger::level, "LEVEL");
    sound(w.r, kAt * 0.45f);   // its first swing across is twice its level, as the DC is taken out: under it still
    for (int b = 0; b < kWait; ++b) w.block();
    w.is(Phase::waiting, "under its level");
    w.r.input = nullptr;
    for (int b = 0; b < 3 * kWait * kPre / 10; ++b) w.block();   // the ring silent again
    w.is(Phase::waiting, "in silence");
    sound(w.r, kAt * 1.2f);
    for (int b = 0; b < kWait; ++b) w.block();
    w.is(Phase::recording, "over its level");
    w.s().stop();
    w.block();
    const long ring = XtSampler::ringFrames(kPre);
    const juce::File folder = work.getChildFile(effects ? "Level on" : "Level off");
    folder.createDirectory();
    w.check(kept(w.s(), folder, 0) == Phase::off, "LEVEL: not kept");
    const juce::AudioBuffer<float> wave = readWav(folder.getChildFile("001 Input.wav"));
    int first = 0;
    while (first < wave.getNumSamples() && std::abs(wave.getSample(0, first)) < kAt) ++first;
    w.check(first >= ring && first < ring + kOneBlock, "LEVEL: the sound begins at frame " + std::to_string(first) +
                                                           ", Pre Trigger's end is " + std::to_string(ring));
    const int left = wave.getNumSamples() - static_cast<int>(ring);
    w.check(left > (kWait - 2) * kBlock && left <= (kWait + 1) * kBlock,
            "LEVEL: " + std::to_string(left) + " frames after it");
    w.s().set(PluginSampling::kPreTrigger, 0);
    w.s().set(PluginSampling::kSource, PluginSampling::kResample);
}
} // namespace

void samplingTriggers(TestChecks& check, const juce::File& rom, const juce::File& work) {
    for (const bool effects : { false, true }) {
        TestPlayHead head;
        Rig r(rom, effects);
        r.p.setPlayHead(&head);
        Waits w { check, r, head, {} };
        byHand(w);
        byNote(w);
        byTransport(w);
        byLevel(w, work, effects);
        check(w.made == 0, "the triggers' blocks called the allocator " + std::to_string(w.made) + " times");
        w.s().set(PluginSampling::kTrigger, 0);
        r.p.setPlayHead(nullptr);
    }
}
