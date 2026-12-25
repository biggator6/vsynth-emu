// A Rhythm Kit through the processor (v732; HARDWARE_FIRMWARE.md {#rhythm-kit-load}), on TestKits.h's project.
// - a kit's load: its first patch's values on the parameters, five patches in the synth; each octave sounds bit for bit
//   as its patch loaded alone does on the same keys, an octave's keys and no others;
// - a number the project hasn't is an initialized patch, and said; a kit with no patch there refused, the kit played on;
// - a zone switch keeps the four patches behind; a session brings the kit back, sounding the same, and one with a word
//   of it lost its first patch alone;
// - RHYTHM and PATCH: back to the patch browsed before, then the kit played last; a patch loaded ends the kit.
// Run by VSynthEmuArpPluginTest after the zones' checks, or alone (`VSynthEmuArpPluginTest rom kit`).
#include "KitPluginTest.h"
#include "TestChecks.h"
#include "TestControls.h"
#include "TestKits.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/XtFwPatchInit.h"
#include "../Source/XtSynthZones.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace {

constexpr int kFirstKey = 36, kLastKey = 96, kOctave = 12;   // [FW 0x897a0f58]
constexpr double kRate = 48000.0;
constexpr int kBlock = 480, kKeyBlocks = 12, kHeldBlocks = 8;   // 10 ms blocks: a key held 80 ms, then 40 of its release

using Processor = std::unique_ptr<VSynthEmuProcessor>;

Processor newProcessor(const juce::File& rom) {
    auto p = std::make_unique<VSynthEmuProcessor>();
    effectsOff(*p);   // a chip's memory outlives a note: the sounds are compared round it
    p->setRomFile(rom);
    return p;
}

double secondsSince(std::chrono::steady_clock::time_point began) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
}

Processor withKit(TestChecks& check, const juce::File& rom, const ProjectPatches& from, int kit) {
    Processor p = newProcessor(rom);
    std::string why;
    const auto began = std::chrono::steady_clock::now();
    check(PluginKits::load(*p, from, kit, &why), kitLabel(kit).toStdString() + " should load: " + why);
    const double settings = secondsSince(began);
    check(encodesDone(*p), kitLabel(kit).toStdString() + "'s waves should encode");
    std::printf("kit %d: loaded in %.2f s, its waves encoded after %.1f s\n", kit, settings, secondsSince(began));
    return p;
}

// Each key of `keys` in turn, held and let go: the output, both channels
std::vector<float> played(VSynthEmuProcessor& p, const std::vector<int>& keys) {
    p.prepareToPlay(kRate, kBlock);
    juce::AudioBuffer<float> buffer(2, kBlock);
    std::vector<float> out;
    for (const int key : keys)
        for (int b = 0; b < kKeyBlocks; ++b) {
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

bool silent(const std::vector<float>& out) {
    return std::ranges::all_of(out, [](float x) { return x == 0.0f; });
}

std::vector<int> octaveOf(int slot) {
    std::vector<int> keys;
    const int first = kFirstKey + slot * kOctave;
    const int last = slot == kXtKitSlots - 1 ? kLastKey : first + kOctave - 1;
    for (int key = first; key <= last; ++key) keys.push_back(key);
    return keys;
}

// Where two renders of played() part, in words
std::string parting(const std::vector<float>& a, const std::vector<float>& b) {
    const auto block = (std::ranges::mismatch(a, b).in1 - a.begin()) / (2 * kBlock);
    const auto key = block / kKeyBlocks, into = block % kKeyBlocks;
    return "they part at its key " + std::to_string(key) + ", block " + std::to_string(into);
}

// `kit`'s keys of slot `slot` as `alone` plays them, a patch by itself
void sameOctave(TestChecks& check, VSynthEmuProcessor& kit, VSynthEmuProcessor& alone, int slot,
                const std::string& what) {
    const std::vector<float> a = played(kit, octaveOf(slot)), b = played(alone, octaveOf(slot));
    check(!silent(a), what + " should sound");
    check(a == b, what + ": " + parting(a, b));
}

void octaves(TestChecks& check, const juce::File& rom, const ProjectPatches& from) {
    for (int slot = 0; slot < kXtKitSlots; ++slot) {
        const Processor kit = withKit(check, rom, from, 1), alone = newProcessor(rom);
        check(alone->loadPatch(patchNumbered(from, kitPatchNumber(1, slot))) && encodesDone(*alone), "its patch alone");
        sameOctave(check, *kit, *alone, slot, "octave " + std::to_string(slot + 1) + " as its patch alone");
        check(silent(played(*kit, { kFirstKey - 1, kLastKey + 1 })), "keys outside a kit's 61 should be silent");
    }
}

juce::String browsedOf(const VSynthEmuProcessor& p) {
    return juce::File(p.apvts.state[modePatches(PluginMode::vsynth).browsedKey].toString()).getFileName();
}

// A number the project hasn't, and a kit it hasn't
void missing(TestChecks& check, const juce::File& rom, const ProjectPatches& from) {
    const Processor kit = withKit(check, rom, from, 2), init = newProcessor(rom);
    XtPatchFile blank;
    check(xtFwPatchInit(blank), "an initialized patch");
    init->applyPatch(blank.name, blank.store, 0, {});
    check(encodesDone(*init), "its waves");
    const int slot = kKitMissing - kitPatchNumber(2, 0);
    sameOctave(check, *kit, *init, slot, "the missing patch's octave as an initialized patch");
    check(kit->getPatchNote().contains("patch " + juce::String(kKitMissing)), "the note should name what isn't there: "
          + kit->getPatchNote().toStdString());
    std::string why;
    const Processor on = withKit(check, rom, from, 2), one = withKit(check, rom, from, 2);
    check(!PluginKits::load(*on, from, 3, &why) && !why.empty(), "a kit the project hasn't should be refused");
    check(PluginKits::playing(*on) == 2, "and the kit played stay");
    sameOctave(check, *on, *one, 1, "and sound on");
}

// The kit behind the panel through a zone switch and a session, and a session that lost its word
void keptBehind(TestChecks& check, const juce::File& rom, const ProjectPatches& from) {
    constexpr int kSlot = 1;
    const Processor kit = withKit(check, rom, from, 2);
    const std::vector<float> was = played(*withKit(check, rom, from, 2), octaveOf(kSlot));
    juce::String no;
    const int to = kit->panelZone() == 0 ? 1 : 0;
    // The first try acts on the load's own Encode Type change, which a host's message loop would have by now, and is
    // refused while that encodes
    const bool moved = PluginZonePanel::select(*kit, to) || (encodesDone(*kit) && PluginZonePanel::select(*kit, to, &no));
    check(moved, "the panel should go to another zone: " + no.toStdString());
    juce::MemoryBlock state;
    kit->getStateInformation(state);
    check(played(*kit, octaveOf(kSlot)) == was, "a zone switch should keep the patches behind");
    const auto restored = [&](const juce::MemoryBlock& session) {
        Processor p = newProcessor(rom);
        p->setStateInformation(session.getData(), (int)session.getSize());
        check(encodesDone(*p), "a session's waves should encode");
        return p;
    };
    const Processor again = restored(state);
    check(PluginKits::playing(*again) == 2, "a session should bring its kit back");
    check(played(*again, octaveOf(kSlot)) == was, "and its patches' sound");
    const Processor lost = restored(sessionBefore(state, "no parameter's", "kitStores"));
    check(PluginKits::playing(*lost) == 0, "a session with no kit's patches should be a patch");
    check(played(*lost, octaveOf(kSlot)) != was, "and play its first patch there");
}

// RHYTHM and PATCH, and a patch loaded in Rhythm mode
void modes(TestChecks& check, const juce::File& rom, const ProjectPatches& from) {
    const Processor p = newProcessor(rom);
    const auto fileOf = [&from](int number) { return patchNumbered(from, number).getFileName(); };
    const auto plays = [&](int kit, int number, const std::string& what) {
        const juce::String browsed = browsedOf(*p);
        check(PluginKits::playing(*p) == kit && browsed == fileOf(number), what + ", not " + browsed.toStdString());
    };
    check(PluginKits::leave(*p, from) && PluginKits::playing(*p) == 0, "PATCH with no kit does nothing");
    constexpr int kBefore = 502;   // not the project's first, which PATCH falls back to
    browsePatch(*p, patchNumbered(from, kBefore));
    check(PluginKits::enter(*p, from), "RHYTHM");
    plays(1, kitPatchNumber(1, 0), "RHYTHM should play the project's first kit");
    check(PluginKits::load(*p, from, 2), "R02");
    check(PluginKits::leave(*p, from), "PATCH");
    plays(0, kBefore, "PATCH should go back to the patch before");
    check(PluginKits::enter(*p, from), "RHYTHM again");
    plays(2, kitPatchNumber(2, 0), "RHYTHM should play the kit played last");
    browsePatch(*p, patchNumbered(from, 1));
    plays(0, 1, "a patch loaded should end the kit");
    check(encodesDone(*p), "the last patch's waves");
}

} // namespace

int kitPluginTest(const juce::File& rom, const juce::File& work) {
    TestChecks check { "kit" };
    const Processor romIn = newProcessor(rom);
    // whose tables a patch's wave numbers are read by, below
    const ProjectPatches from = projectAt(writeKitProject(rom, work.getChildFile("Kits.prj")), "p00");
    check(from.patches.size() == 10, "the project's ten patches, not " + std::to_string(from.patches.size()));
    const bool numbers = kitPatchNumber(1, 0) == 493 && kitPatchNumber(2, 0) == 498 && kitPatchNumber(4, 4) == 512;
    check(numbers && kKits == 4 && kitLabel(4) == "R04", "the kits R01 to R04 as the manual has them [MAN p. 102]");
    octaves(check, rom, from);
    missing(check, rom, from);
    keptBehind(check, rom, from);
    modes(check, rom, from);
    return check.summary();
}
