#pragma once
// VSynthEmuVc2PlayTest's set-up, its check's and its timing mode's (v455): the images and the VC-2's waves in, and a
// processor in the VC-2 mode with a .p02 loaded and its part made.
#include "TestChecks.h"
#include "TestControls.h"
#include "TestPatches.h"
#include "../Source/PluginProcessor.h"
#include "../Source/Vc2WavesInUse.h"
#include "../Source/XtEncoded.h"
#include <cmath>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

inline constexpr int kVc2PlayBlock = 512;        // the host's block
inline constexpr double kVc2WavesMost = 60.0;    // seconds the waves' load may take

// rom.2 (the part's ports read its tables), rom.4 beside it, and the waves from the disk image beside rom.4
inline void vc2PlayImages(TestChecks& check, const juce::File& rom) {
    const std::string rom4 = rom.getSiblingFile("V-SynthXT.rom.4.bin").getFullPathName().toStdString();
    check(xtSynthSetRom(rom.getFullPathName().toStdString()), "rom.2 should load: the part's ports read its tables");
    check(xtSynthSetVc2Rom(rom4), "rom.4 should load beside rom.2");
    const juce::File disk = rom.getSiblingFile("V-SynthXTDiskImage.bin.0.bin");
    check(vc2TakeWaves(disk.getFullPathName().toStdString(), rom4) && vc2WavesWait(kVc2WavesMost) && vc2Waves(),
          "the VC-2's waves should load from the disk image");
}

// A processor at `rate` in the VC-2 mode (the effect build's, v499) with `file` loaded, its part made
inline std::unique_ptr<VSynthEmuProcessor> vc2Processor(TestChecks& check, const juce::File& file, double rate) {
    auto p = std::make_unique<VSynthEmuProcessor>(PluginMode::vc2);
    effectsOff(*p);   // v687: against the part driven directly, which has no chip; the effects' run turns them on
    p->fxManualTicks();
    p->prepareToPlay(rate, kVc2PlayBlock);
    check(p->loadVc2Patch(file), file.getFileName().toStdString() + " should load");
    p->vc2Play().tick();
    check(p->vc2Play().player() != nullptr, "the VC-2 mode should make its part");
    return p;
}

// The Effects switch, and the control thread's tick that makes and starts the unit
inline void vc2Effects(VSynthEmuProcessor& p, bool on) {
    setParam(p, "fxOn", on ? 1.0f : 0.0f);
    p.vc2Play().tick();
}

// vc2Processor's with its effects on and started (v801, the effects' run's until then)
inline std::unique_ptr<VSynthEmuProcessor> vc2ProcessorWithEffects(TestChecks& check, const juce::File& file,
                                                                   double rate) {
    auto p = vc2Processor(check, file, rate);
    vc2Effects(*p, true);
    check(p->vc2Play().fx().sink() != nullptr,
          file.getFileName().toStdString() + ": the effects didn't start: " + p->vc2Play().fx().failed());
    return p;
}

// A processor at `rate` given a session's saved state as a host restores one, the control thread ticked once so its
// part is made (the system checks' session, the render mode's `state=`); the VC-2's, as the effect build's (v499)
inline std::unique_ptr<VSynthEmuProcessor> vc2ProcessorFromState(const juce::MemoryBlock& state, double rate) {
    auto p = std::make_unique<VSynthEmuProcessor>(PluginMode::vc2);
    p->fxManualTicks();
    p->prepareToPlay(rate, kVc2PlayBlock);
    p->setStateInformation(state.getData(), (int)state.getSize());
    p->vc2Play().tick();
    return p;
}

// The disk image's .p02 at `place` (0 the first) written into `work` and loaded by vc2Processor at `rate`, its name in
// `name` (the timing and render modes'); none, and a failed check, where the image holds none
inline std::unique_ptr<VSynthEmuProcessor> vc2PlayPatchAt(TestChecks& check, const juce::File& rom,
                                                          const juce::File& work, int place, double rate,
                                                          std::string& name) {
    const std::vector<DiskPatch> patches = diskVc2Patches(rom);
    if (place < 0 || place >= (int)patches.size()) {
        check(false, "the disk image holds no .p02 at place " + std::to_string(place));
        return nullptr;
    }
    const DiskPatch& patch = patches[(size_t)place];
    const juce::File file = work.getChildFile(patch.name);
    writeTestFile(file, patch.bytes);
    name = patch.name;
    return vc2Processor(check, file, rate);
}

// The input the checks play: a saw at 220 Hz, a little higher on the right, at a quarter of full scale
inline float vc2PlayInput(int frame, int side) {
    constexpr double kPitch = 220.0, kRight = 1.01, kRate = 44100.0;
    constexpr float kLevel = 0.25f;
    const double cycle = frame * (kPitch * (side ? kRight : 1.0)) / kRate;
    return kLevel * (float)(2.0 * (cycle - std::floor(cycle)) - 1.0);
}

// The timing mode (Vc2PlayTime.cpp): `VSynthEmuVc2PlayTest <rom> time <place> [notes]`
int vc2PlayTime(const juce::File& rom, const juce::File& work, const juce::StringArray& rest);
// The render mode (Vc2PlayRender.cpp): `VSynthEmuVc2PlayTest <rom> render <place> <out.wav>`
int vc2PlayRender(const juce::File& rom, const juce::File& work, const juce::StringArray& rest);
// v456: the part's view as the editor reads it, on a processor that has played (Vc2PlayView.cpp)
void vc2PlayViewChecks(TestChecks& check, VSynthEmuProcessor& p, const std::string& name);
// v457: on a part just made, the system parameters at their defaults, rom.4's as the part reads them; on a processor that
// has played beside `direct`, the part reading its parameters' values and its readers' tables the direct part's, and a
// part made from its session reading the same (Vc2PlaySystem.cpp)
class Vc2PlayDirect;
// A part given rom.4's system defaults alone, nothing written over them: what its readers read is rom.4's system
std::unique_ptr<Vc2Synth> vc2PlayRom4System();
void vc2PlaySystemDefaults(TestChecks& check, VSynthEmuProcessor& p, const std::string& name);
void vc2PlaySystemChecks(TestChecks& check, VSynthEmuProcessor& p, const Vc2PlayDirect& direct,
                         const std::string& name);

// A run (Vc2PlayRun.cpp, v458 made one from v455's): kVc2PlayBlocks host blocks at 44.1 kHz of the host's MIDI (a chord,
// controllers, a bend, notes, a burst past the voices; CC 91 and 93 among them) with the saw on the input, against
// `direct` (none: nothing compared), `before(b)` ahead of each block b for its edits and the control thread's ticks
inline constexpr int kVc2PlayBlocks = 190;   // about 2.2 s
struct Vc2Played {
    long differ = 0, first = -1, allocations = 0;   // samples unlike the direct part's, the first's frame; processBlock's
    double peak = 0, sumSquares = 0, seconds = 0;   // seconds: processBlock's, all of them
    bool finite = true;
};
Vc2Played vc2PlayRun(VSynthEmuProcessor& p, Vc2PlayDirect* direct, const std::function<void(int)>& before);
// `n` host blocks on the processor, the saw on the input or silence, `first` (if any) at the first block's start; their
// RMS, both sides (Vc2PlayRun.cpp; the view's checks' until v713)
double vc2PlayBlocks(VSynthEmuProcessor& p, int n, const juce::MidiMessage* first, bool input);
// A parameter of the processor's moved, halfway down or, when that's where it stands, to the top; its value now
int vc2PlayMove(VSynthEmuProcessor& p, const juce::String& id);
// v812: rom.4's default patch with zone 1's `sets` (ID, value) over it, a .p02 of `name` in `work`
juce::File vc2PlayPatch(TestChecks& check, const juce::File& work, const juce::String& name,
                        std::initializer_list<std::pair<int, int>> sets);
// v810 (v812 the rig's): a key held from the first block for 0.7 s: the left side, its loudest sample and how often it
// crosses zero; no key (-1): the note already held
struct Vc2KeyHeard {
    std::vector<float> out;
    float peak = 0.0f;
    int crossings = 0;
};
Vc2KeyHeard vc2KeyHeard(VSynthEmuProcessor& p, int key);
// v812 (v457's): system parameters moved together, the processor's by vc2PlayMove and `direct`'s with them (none: the
// processor's alone); the processor's part takes them at its next tick
void vc2PlaySystemMove(VSynthEmuProcessor& p, Vc2PlayDirect* direct, std::span<const int> ids);
// v812: the tuning and the output EQ as heard (Vc2PlayTune.cpp)
void vc2PlayTuneChecks(TestChecks& check, const juce::File& work);
// v813: Breath as heard (Vc2PlayBreath.cpp)
void vc2PlayBreathChecks(TestChecks& check, const juce::File& work);
// v458: the effects run, on `patch` (Vc2PlayFx.cpp)
struct DiskPatch;
void vc2PlayFxChecks(TestChecks& check, const DiskPatch& patch, const juce::File& work);
// v801: the effect types' own IDs, on `patch` (Vc2PlayTypes.cpp)
void vc2PlayTypeChecks(TestChecks& check, const DiskPatch& patch, const juce::File& work);
// v713: every parameter a patch holds moved under two held notes, on `patch` (Vc2PlayEdits.cpp)
void vc2PlayEditChecks(TestChecks& check, const DiskPatch& patch, const juce::File& work);
// v714: the host's transport as the part's clock (Vc2PlayClock.cpp)
void vc2PlayClockChecks(TestChecks& check, const juce::File& work);
// v808: the Multi Chord Memory, on `patch`, and v809 the processor's (Vc2PlayChords.cpp)
void vc2PlayChordChecks(TestChecks& check, const DiskPatch& patch, const juce::File& work);
// v810: a session's own waves (Vc2PlayWaves.cpp)
void vc2PlayWaveChecks(TestChecks& check, const juce::File& work);
// v811: a wave heard from the WAVES page, on a patch that is silent without a note (Vc2PlayPreview.cpp)
void vc2PreviewChecks(TestChecks& check, const juce::File& file);
// v800: the carrier's input, on the image's Processor patches (Vc2PlayCarrier.cpp)
void vc2PlayCarrierChecks(TestChecks& check, const std::vector<DiskPatch>& patches, const juce::File& work);
