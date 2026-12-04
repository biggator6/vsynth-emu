// The factory banks (v659; PluginFactoryBank.h), for VSynthEmuProjectTest: see ProjectTest.h's factoryBankChecks.
#include "ProjectTest.h"
#include "TestPatches.h"
#include "../Source/PluginAppFolder.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/PluginProject.h"
#include "../Source/Vc2PatchFile.h"
#include "../Source/XtEncoded.h"
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {
using Counts = std::map<juce::String, int>;   // a bank's files by extension

// [FW] The disk image's factory projects, read by a scratch FAT reader of 2026-12-04 apart from XtDiskImage:
// Internal.prj 512 .p00, 224 .w00 and 3 .s00; Internal.vc2 128 .p02, 58 .w02 and 3 .s00
const Counts kVSynthBank { { ".p00", 512 }, { ".w00", 224 }, { ".s00", 3 } };
const Counts kVc2Bank { { ".p02", 128 }, { ".w02", 58 }, { ".s00", 3 } };

// The bank's folder `to` against the image's `from`: each file byte for byte, its count by extension in `counts`, and
// nothing in the bank the image hasn't; the first file that isn't in `why`
bool sameAsImage(const XtDiskImage& disk, const std::string& from, const juce::File& to, Counts& counts,
                 std::string& why) {
    const std::vector<XtDiskImage::Entry> entries = disk.list(from);
    for (const XtDiskImage::Entry& e : entries) {
        const juce::File f = to.getChildFile(juce::String::fromUTF8(e.name.c_str()));
        if (e.isDir) {
            if (!sameAsImage(disk, from + "/" + e.name, f, counts, why)) return false;
            continue;
        }
        juce::MemoryBlock bytes;
        const std::vector<uint8_t> want = disk.read(e);
        const bool same = f.loadFileAsData(bytes) && bytes.getSize() == want.size()
                          && std::memcmp(bytes.getData(), want.data(), want.size()) == 0;
        if (!same) {
            why = f.getFullPathName().toStdString() + " isn't the image's";
            return false;
        }
        ++counts[f.getFileExtension()];
    }
    const int there = to.getNumberOfChildFiles(juce::File::findFilesAndDirectories);
    if (there == (int)entries.size()) return true;
    why = to.getFullPathName().toStdString() + " holds " + std::to_string(there) + ", the image "
          + std::to_string(entries.size());
    return false;
}

// The mode's bank where the plugin keeps it is the image's project whole
void bankIsImage(TestChecks& check, const XtDiskImage& disk, PluginMode mode, const Counts& want,
                 const std::string& what) {
    Counts counts;
    std::string why;
    const bool same = sameAsImage(disk, modePatches(mode).factoryProject, factoryProject(mode), counts, why);
    check(same, what + ": the bank should be the image's project, byte for byte: " + why);
    check(counts == want, what + ": the bank should hold the project's 512 or 128 patches, its links and its settings");
}

// A processor of `mode` with the ROM opened, as a new instance's
std::unique_ptr<VSynthEmuProcessor> opened(PluginMode mode, const juce::File& rom) {
    auto p = std::make_unique<VSynthEmuProcessor>(mode);
    p->setRomFile(rom);
    return p;
}

// The mode's bank's patches, by slot
juce::Array<juce::File> bankPatches(PluginMode mode) {
    return projectAt(factoryProject(mode), modePatches(mode).extension).patches;
}

// A bank there is written over by nothing: a patch changed, one taken away, left so by a ROM opened again; the bank
// taken away whole comes back whole
void neverOver(TestChecks& check, const XtDiskImage& disk, const juce::File& rom) {
    const juce::Array<juce::File> patches = bankPatches(PluginMode::vsynth);
    check(patches.size() == kVSynthBank.at(".p00"), "the V-Synth's bank should list its patches");
    if (patches.size() < 2) return;
    const std::vector<uint8_t> changed { 1, 2, 3 };
    writeTestFile(patches[0], changed);
    check(patches[1].deleteFile(), "a patch of the bank should be taken away");
    opened(PluginMode::vsynth, rom);
    juce::MemoryBlock now;
    check(patches[0].loadFileAsData(now) && now.getSize() == changed.size(), "a changed patch should stay changed");
    check(!patches[1].exists(), "a patch taken away should stay away while the bank is there");
    check(factoryProject(PluginMode::vsynth).deleteRecursively(), "the bank should be taken away whole");
    opened(PluginMode::vsynth, rom);
    bankIsImage(check, disk, PluginMode::vsynth, kVSynthBank, "the bank taken away, the ROM opened again");
}

// The name of the mode's 001 as `read` (xtPatchRead, vc2PatchRead) gives it; empty if it doesn't read
template <class PatchFile>
std::string firstName(PluginMode mode, bool (*read)(const uint8_t*, size_t, PatchFile&, std::string*)) {
    juce::MemoryBlock bytes;
    PatchFile patch;
    const juce::Array<juce::File> patches = bankPatches(mode);
    const bool readOk = !patches.isEmpty() && patches.getFirst().loadFileAsData(bytes)
                        && read(static_cast<const uint8_t*>(bytes.getData()), bytes.getSize(), patch, nullptr);
    return readOk ? patch.name : std::string();
}

// The ROM... choice's first (playFactoryFirst), in `mode`: 001 browsed and played with no patch loaded, nothing again
// once it has; `loaded` the name the processor says it has
void firstPlayed(TestChecks& check, PluginMode mode, const juce::File& rom, const std::string& want,
                 juce::String (*loaded)(const VSynthEmuProcessor&), const std::string& what) {
    check(!want.empty(), what + ": the bank's 001 should read");
    auto p = opened(mode, rom);
    check(loaded(*p).isEmpty(), what + ": a new instance should have no patch");
    check(playFactoryFirst(*p), what + ": the ROM's choice should play the factory bank's first patch");
    check(loaded(*p) == juce::String(want), what + ": the patch played should be 001, " + want + ", not "
                                                + loaded(*p).toStdString());
    check(p->apvts.state[modePatches(mode).browsedKey].toString() == bankPatches(mode).getFirst().getFullPathName(),
          what + ": 001 should be the patch browsed");
    check(!playFactoryFirst(*p), what + ": with a patch loaded the ROM's choice should play nothing");
}
} // namespace

void factoryBankChecks(const juce::File& rom, TestChecks& check) {
    XtDiskImage disk;
    check(disk.open(rom.getSiblingFile("V-SynthXTDiskImage.bin.0.bin").getFullPathName().toStdString()),
          "the disk image should be beside the ROM");
    opened(PluginMode::vsynth, rom);
    bankIsImage(check, disk, PluginMode::vsynth, kVSynthBank, "the V-Synth's");
    check(xtSynthSetVc2Rom(rom.getSiblingFile("V-SynthXT.rom.4.bin").getFullPathName().toStdString()),
          "rom.4 should load beside rom.2, before the VC-2's processor makes its parameters");
    opened(PluginMode::vc2, rom);
    bankIsImage(check, disk, PluginMode::vc2, kVc2Bank, "the VC-2's");
    check(!appDir().getChildFile("Internal.prj.part").exists() && !appDir().getChildFile("Internal.vc2.part").exists(),
          "no part of a bank should be left beside it");
    neverOver(check, disk, rom);

    firstPlayed(check, PluginMode::vsynth, rom, firstName<XtPatchFile>(PluginMode::vsynth, xtPatchRead),
                [](const VSynthEmuProcessor& p) { return p.getPatchName(); }, "the V-Synth");
    firstPlayed(check, PluginMode::vc2, rom, firstName<Vc2PatchFile>(PluginMode::vc2, vc2PatchRead),
                [](const VSynthEmuProcessor& p) { return p.vc2PatchName(); }, "the VC-2");

    for (const PluginMode mode : { PluginMode::vsynth, PluginMode::vc2 }) {   // a patch loaded by hand, or one browsed
        const std::string what = mode == PluginMode::vc2 ? "the VC-2" : "the V-Synth";
        const juce::File second = bankPatches(mode)[1];
        auto other = opened(mode, rom);
        const bool loaded = mode == PluginMode::vc2 ? other->loadVc2Patch(second) : other->loadPatch(second);
        check(loaded && !playFactoryFirst(*other), what + ": with a patch loaded by hand nothing should play");
        auto browsed = opened(mode, rom);
        browsed->apvts.state.setProperty(modePatches(mode).browsedKey, second.getFullPathName(), nullptr);
        check(!playFactoryFirst(*browsed), what + ": with a patch browsed nothing should play");
    }
}
