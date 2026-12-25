// A VC-2 project saved: see PluginVc2Project.h (v803).  Its check is VSynthEmuArpPluginTest's (Vc2ProjectSaveTest.cpp).
#include "PluginVc2Project.h"
#include "PluginFactoryBank.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "PluginVc2Params.h"
#include "PluginVc2Save.h"
#include "Vc2ChordSettings.h"
#include "XtFiles.h"
#include <cmath>

namespace {
constexpr const char* kUnnamed = "INIT PATCH";   // [FW] rom.4's own name for a patch begun (0x8950dd40)
} // namespace

bool saveVc2Project(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& dest, ProjectSaved& report,
                    std::string* why) {
    const juce::String name = p.vc2PatchName().isEmpty() ? juce::String(kUnnamed) : p.vc2PatchName();
    const ModePatches& kind = modePatches(PluginMode::vc2);
    std::vector<uint8_t> bytes;   // asked first: no folder is begun that can't be finished
    if (!vc2PatchFileOf(p, name, bytes, why)) return false;
    const PluginVc2Waves& waves = p.vc2Play().ownWaves();   // v810
    const PluginVc2Waves::Now w = waves.now();
    if (w.loading) return xtfile::fail(why, "the VC-2's waves aren't loaded yet");
    const bool browsed = patch.existsAsFile();
    juce::File own = browsed ? projectOf(patch, kind.extension).project : juce::File();
    if (!browsed || !own.getChildFile("Wave").isDirectory()) {   // from no project: the factory's links and system files
        if (!writeFactoryBank(PluginMode::vc2, why)) return false;
        own = factoryProject(PluginMode::vc2);
    }
    const juce::File beside = browsed ? patch.getParentDirectory() : juce::File();
    if (!startProject(own, beside, dest, PluginMode::vc2, report, why)) return false;
    if (!p.vc2Play().mics().writeProject(dest, why)) return false;   // v807
    const long grid = std::lround(p.apvts.getRawParameterValue(vc2HostParamId(kVc2ChordGrid, 0, 0))->load());
    if (!p.vc2Play().chords().writeProject(dest, static_cast<int>(grid), why)) return false;   // v809
    if (!waves.writeProject(dest, why)) return false;   // v810
    if (w.own) report.waves = static_cast<int>(w.library.files().size());
    const juce::File patches = dest.getChildFile("Patch");
    report.patch = browsed ? patches.getChildFile(patch.getFileName()) : nextSlotFile(patches, name, kind.extension);
    if (!browsed) report.patches = 1;
    if (!saveVc2Patch(p, name, report.patch, why)) return false;
    return p.vc2Play().palette().writeProject(dest, beside, report.outside, why);   // v814: once every patch is there
}
