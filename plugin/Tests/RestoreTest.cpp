// A project that reopens without its parts (R6 of .claude/claude-packs-review.md): what a session can't bring back is
// said, not dropped.  A wave whose file has gone; a patch's zones whose waves aren't in its folder, saved when nothing was
// missing; and effects whose driver won't start (here, the copy of the ROM they were given, taken away before the Effects
// switch goes on).
// Run: VSynthEmuRestoreTest <rom.2.bin>.  Exit 0 if every check holds.
#include "TestChecks.h"
#include "TestControls.h"
#include "TestMain.h"
#include "TestPatches.h"
#include "TestWave.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginProcessor.h"
#include "../Source/XtFiles.h"
#include "../Source/XtPatch.h"
#include <algorithm>
#include <memory>
#include <ranges>
#include <vector>

namespace {

constexpr int kVc2ClockSource = 0x43;   // [FW] rom.4's Clock Source: 0 INT, 1 MIDI, the host's clock here

// A session's state, from a processor that `does` something first (v712: either build's)
template <typename Does>
juce::MemoryBlock saved(const juce::File& rom, Does does, PluginMode mode = PluginMode::vsynth) {
    juce::MemoryBlock state;
    VSynthEmuProcessor p(mode);
    p.setRomFile(rom);
    does(p);
    p.getStateInformation(state);
    return state;
}

void waveGone(TestChecks& check, const juce::File& rom, const juce::File& work) {
    const juce::File wave = writeTestWave(work, 2);
    const auto state = saved(rom, [&](VSynthEmuProcessor& p) { p.loadFile(wave); });
    wave.deleteFile();
    VSynthEmuProcessor q;
    q.setStateInformation(state.getData(), (int)state.getSize());
    const std::string said = ("note \"" + q.getPatchNote() + "\", status \"" + q.getStatusText() + "\"").toStdString();
    check(q.getPatchNote().contains(wave.getFileName()),
          "a wave whose file has gone should be in what's not here: " + said);
    check(q.getStatusText().contains(wave.getFileName()), "and in the status line: " + said);
}

// Does a zone past the first play a wave, by the patch's own OSC Type and Wave Number, as loadZones looks for one?
bool zonesPlayWaves(const std::vector<uint8_t>& store) {
    auto set = std::make_unique<XtSynth::Zones>();
    xtPatchZoneSet(store, XtSynth::Controls {}, *set);
    const auto plays = [&](int zone) {
        const XtSynth::OscControls& osc1 = set->ctl[zone];
        return (osc1.oscType == 1 && xtPatchWaveNumber(store, zone, 0) > 0)
            || (set->ctl[zone].osc2.oscType == 1 && xtPatchWaveNumber(store, zone, 1) > 0);
    };
    return std::ranges::any_of(std::views::iota(1, xtPatchZones(store)), plays);
}

void zonesWithoutWaves(TestChecks& check, const juce::File& rom, const juce::File& work) {
    XtDiskImage disk;
    if (!disk.open(rom.getSiblingFile("V-SynthXTDiskImage.bin.0.bin").getFullPathName().toStdString())) {
        check(false, "no disk image beside the ROM");
        return;
    }
    const auto entries = disk.list("Internal.prj/Patch");
    const auto chosen = std::ranges::find_if(entries, [&](const XtDiskImage::Entry& e) {
        const auto bytes = disk.read(e);
        XtPatchFile p;
        return xtPatchRead(bytes.data(), bytes.size(), p) && zonesPlayWaves(p.store);
    });
    if (chosen == entries.end()) {
        check(false, "a patch of the image's whose zones past the first play waves");
        return;
    }
    const auto bytes = disk.read(*chosen);
    const juce::File patch = work.getChildFile("Project/Patch/zones.p00");   // and no Wave folder beside it
    writeTestFile(patch, bytes);   // TestPatches.h (v195)
    // Saved as if its waves had been there: nothing said in the session
    const auto state = saved(rom, [&](VSynthEmuProcessor& p) {
        p.loadPatch(patch);
        p.apvts.state.setProperty("patchNote", juce::String(), nullptr);
    });
    VSynthEmuProcessor q;
    q.setStateInformation(state.getData(), (int)state.getSize());
    const std::string note = q.getPatchNote().toStdString();
    check(q.patchZones() > 1, "the patch's zones should come back");
    check(q.getPatchNote().contains("no wave"), "zones whose waves aren't there should say so: \"" + note + "\"");
}

void effectsWithoutRom(TestChecks& check, const juce::File& rom, const juce::File& work) {
    const juce::File copy = work.getChildFile("rom copy.bin");
    if (!rom.copyFileTo(copy)) {
        check(false, "can't copy the ROM");
        return;
    }
    VSynthEmuProcessor p;
    p.fxManualTicks();
    const bool opened = p.setRomFile(copy);
    copy.deleteFile();
    setParam(p, "fxOn", 1.0f);
    p.fxTick();
    check(opened && p.getStatusText().startsWith("Effects"),
          "effects whose driver won't start should say so: \"" + p.getStatusText().toStdString() + "\"");
}

// A setting's default in a new instance, and a session saved on its other value opening on that, as the host saved it:
// v687, Effects on (the user's word, 2026-12-08); v711, the V-Synth's Clock Source on HOST (the user's, 2026-12-20);
// v712, the VC-2's on the host's clock (its MIDI), by the same word, with rom.4 in and before any image
struct Default {
    juce::String id, name;
    PluginMode mode = PluginMode::vsynth;
    float fresh = 1.0f, other = 0.0f;
};
void startsOn(TestChecks& check, const juce::File& rom, const Default& d) {
    const auto starts = [&](const std::string& when) {
        VSynthEmuProcessor fresh(d.mode);
        const std::string name = d.name.toStdString();
        check(paramValue(fresh, d.id) == d.fresh, "a new instance" + when + " should start with " + name);
    };
    starts("");
    const juce::MemoryBlock state =
        saved(rom, [&d](VSynthEmuProcessor& p) { setParam(p, d.id, d.other); }, d.mode);
    starts(" with the image in");
    VSynthEmuProcessor q(d.mode);
    q.setStateInformation(state.getData(), (int)state.getSize());
    check(paramValue(q, d.id) == d.other, "a session saved without " + d.name.toStdString() + " should open without it");
}

// v711: a patch holds no Clock Source (the XT's is its system's), so one loaded leaves the instance on HOST
void patchKeepsClock(TestChecks& check, const juce::File& rom) {
    const auto patches = imagePatches(rom);
    check(!patches.empty(), "the image's patches should be beside the ROM");
    if (patches.empty()) return;
    VSynthEmuProcessor p;
    p.setRomFile(rom);
    p.applyPatch(patches[0].name, patches[0].store, 0, juce::File());
    check(p.currentControls().clockSource == 1, "a patch loaded should leave the clock on HOST");
}

int restoreTest(const juce::File& rom, const juce::File& work) {
    TestChecks check { "restore" };
    // first, before this run has an image in: its parameters then stand in for rom.4's
    startsOn(check, rom, { vc2HostParamId(kVc2ClockSource, 0, 0), "the VC-2's clock on the host's", PluginMode::vc2 });
    startsOn(check, rom, { Params::kFxOn, "Effects on" });
    startsOn(check, rom, { Params::kClockSource, "the clock on HOST" });
    patchKeepsClock(check, rom);
    waveGone(check, rom, work);
    zonesWithoutWaves(check, rom, work);
    effectsWithoutRom(check, rom, work);   // last: it leaves the process's tables read from a file that's gone
    return check.summary();
}

} // namespace

int main(int argc, char** argv) { return testMain(argc, argv, "restore", restoreTest); }
