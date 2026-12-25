#pragma once
// A Rhythm Kit's processors and renders, shared by the kit's checks (v732's KitPluginTest.cpp and v733's
// KitKeysTest.cpp), on TestKits.h's project.  Each render is from a processor of its own: a used one's arpeggio, chip and
// counts go on from what it played.
#include "TestChecks.h"
#include "TestControls.h"
#include "TestKits.h"
#include "../Source/XtSynthZones.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

inline constexpr int kFirstKey = 36, kLastKey = 96, kOctave = 12;   // [FW 0x897a0f58]
inline constexpr double kRate = 48000.0;
// 10 ms blocks: a key held 80 ms, then 40 of its release
inline constexpr int kBlock = 480, kKeyBlocks = 12, kHeldBlocks = 8;

using Processor = std::unique_ptr<VSynthEmuProcessor>;

inline Processor newProcessor(const juce::File& rom) {
    auto p = std::make_unique<VSynthEmuProcessor>();
    effectsOff(*p);   // a chip's memory outlives a note: the sounds are compared round it
    p->setRomFile(rom);
    return p;
}

inline double secondsSince(std::chrono::steady_clock::time_point began) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
}

inline Processor withKit(TestChecks& check, const juce::File& rom, const ProjectPatches& from, int kit) {
    Processor p = newProcessor(rom);
    std::string why;
    const auto began = std::chrono::steady_clock::now();
    check(PluginKits::load(*p, from, kit, &why), kitLabel(kit).toStdString() + " should load: " + why);
    const double settings = secondsSince(began);
    check(encodesDone(*p), kitLabel(kit).toStdString() + "'s waves should encode");
    std::printf("kit %d: loaded in %.2f s, its waves encoded after %.1f s\n", kit, settings, secondsSince(began));
    return p;
}

// A session's processor, its waves encoded
inline Processor restored(TestChecks& check, const juce::File& rom, const juce::MemoryBlock& session) {
    Processor p = newProcessor(rom);
    p->setStateInformation(session.getData(), (int)session.getSize());
    check(encodesDone(*p), "a session's waves should encode");
    return p;
}

// Each key of `keys` in turn, held and let go: the output, both channels; `between(block)` run before each block
inline std::vector<float> played(VSynthEmuProcessor& p, const std::vector<int>& keys,
                                 const std::function<void(int block)>& between = {}) {
    p.prepareToPlay(kRate, kBlock);
    juce::AudioBuffer<float> buffer(2, kBlock);
    std::vector<float> out;
    int block = 0;
    for (const int key : keys)
        for (int b = 0; b < kKeyBlocks; ++b, ++block) {
            if (between) between(block);
            juce::MidiBuffer midi;
            if (b == 0) midi.addEvent(juce::MidiMessage::noteOn(1, key, (juce::uint8)100), 0);
            if (b == kHeldBlocks) midi.addEvent(juce::MidiMessage::noteOff(1, key), 0);
            buffer.clear();
            p.processBlock(buffer, midi);
            for (int ch = 0; ch < 2; ++ch)
                out.insert(out.end(), buffer.getReadPointer(ch), buffer.getReadPointer(ch) + kBlock);
        }
    return out;
}

inline bool silent(const std::vector<float>& out) {
    return std::ranges::all_of(out, [](float x) { return x == 0.0f; });
}

inline std::vector<int> octaveOf(int slot) {
    std::vector<int> keys;
    const int first = kFirstKey + slot * kOctave;
    const int last = slot == kXtKitSlots - 1 ? kLastKey : first + kOctave - 1;
    for (int key = first; key <= last; ++key) keys.push_back(key);
    return keys;
}

// Where two renders of played() part, in words
inline std::string parting(const std::vector<float>& a, const std::vector<float>& b) {
    const auto block = (std::ranges::mismatch(a, b).in1 - a.begin()) / (2 * kBlock);
    const auto key = block / kKeyBlocks, into = block % kKeyBlocks;
    return "they part at its key " + std::to_string(key) + ", block " + std::to_string(into);
}
