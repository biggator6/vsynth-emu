#pragma once
// What VSynthEmuSamplingTest's parts share (v721): a processor on an analog note at 44.1 kHz with the Effects off or
// on, its control thread's ticks given by hand between blocks, what comes into its input (v722: nothing till a test says),
// and a take armed, recorded and kept by it.
#include "TestAllocations.h"
#include "TestChecks.h"
#include "TestControls.h"
#include "TestWave.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginSampling.h"
#include <chrono>
#include <functional>
#include <initializer_list>
#include <string>
#include <thread>

namespace SamplingRig {
using Phase = PluginSampling::Phase;
inline constexpr double kXtRate = 44100.0;
inline constexpr int kBlock = 480, kKey = 45;
inline constexpr int kMostArming = 200;   // blocks, 2 s: more than the chip's fades take
inline constexpr int kSettle = 40;        // and the blocks a change of the routing is given to have gone

struct Rig {
    VSynthEmuProcessor p;
    bool ready = false;
    long made = 0;   // the last block's calls of the allocator
    std::function<void(juce::AudioBuffer<float>&)> input;

    Rig(const juce::File& rom, bool effects) {
        p.fxManualTicks();
        setParam(p, Params::kFxOn, effects ? 1.0f : 0.0f);
        ready = p.setRomFile(rom);
        setParam(p, Params::kOscType, 0.0f);   // ANALOG: a note with no wave
        setParam(p, "fxMaster", 127.0f);
        p.prepareToPlay(kXtRate, kBlock);
        for (int b = 0; b < kSettle; ++b) block();
    }
    juce::AudioBuffer<float> block(std::initializer_list<juce::MidiMessage> messages = {}) {
        p.fxTick();
        juce::AudioBuffer<float> buffer(2, kBlock);
        buffer.clear();
        if (input) input(buffer);
        juce::MidiBuffer midi;
        for (const auto& m : messages) midi.addEvent(m, 0);
        Allocations::takeHeap();
        {
            const CountingAllocations counting;
            p.processBlock(buffer, midi);
        }
        made = Allocations::takeHeap();
        return buffer;
    }
    void noteOn() { block({ juce::MidiMessage::noteOn(1, kKey, 1.0f) }); }
    void noteOff() { block({ juce::MidiMessage::noteOff(1, kKey) }); }
};

inline bool armed(Rig& r) {
    r.p.sampling().arm();
    for (int b = 0; b < kMostArming && r.p.sampling().phase() == Phase::arming; ++b) r.block();
    return r.p.sampling().phase() == Phase::ready;
}

// `blocks` recorded and the take stopped
inline bool recorded(Rig& r, int blocks) {
    if (!armed(r)) return false;
    r.p.sampling().start();
    for (int b = 0; b < blocks; ++b) r.block();
    r.p.sampling().stop();
    r.block();
    return r.p.sampling().phase() == Phase::done;
}

// The take kept in `folder` for OSC `osc`, waited for; the phase it ends in
inline Phase kept(PluginSampling& s, const juce::File& folder, int osc) {
    if (!s.setFolder(folder) || !s.keep(osc)) return s.phase();
    for (int i = 0; i < 600 && s.phase() == Phase::keeping; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    return s.phase();
}
} // namespace SamplingRig

// SamplingKeepTest.cpp: the take previewed, kept, let go and made again, and its end at five minutes
void samplingKeeps(TestChecks& check, const juce::File& rom, const juce::File& work);
void samplingEnds(TestChecks& check, const juce::File& rom);
// SamplingTriggerTest.cpp: what starts a take, and its Pre Trigger (v722)
void samplingTriggers(TestChecks& check, const juce::File& rom, const juce::File& work);
// SamplingMetronomeTest.cpp: its metronome and Count In (v723)
void samplingClicks(TestChecks& check, const juce::File& rom, const juce::File& work);
// SamplingTemplateTest.cpp: the eight templates (v725), from no settings kept, before any ROM is opened; and a take
// armed as one is chosen
void samplingTemplates(TestChecks& check, const juce::File& rom, const juce::File& work);
void samplingTemplateTakes(TestChecks& check, const juce::File& rom, const juce::File& work);
// SamplingPreEffectTest.cpp: the pre-effects, on the plugin's chip and on the sampler's own (v724)
void samplingPreEffects(TestChecks& check, const juce::File& rom, const juce::File& work);
