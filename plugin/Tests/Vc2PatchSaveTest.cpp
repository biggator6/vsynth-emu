// A VC-2 patch saved (v802; PluginVc2Save.cpp), VSynthEmuArpPluginTest's part for it.  Each of the disk image's 128
// .p02 loaded and saved under its own name: its file byte for byte.  Patches with every VC-2 parameter of a patch drawn
// anew, and an ID of the MFX's type beside them, saved before any tick: the file read back into another instance has
// each value, the store and the name, and no system parameter in it.  The name: cut at 12 characters, the patch's own
// once saved and in a session after, the patch not given again; a file that can't be written says why and renames
// nothing; and with no patch loaded, rom.4's defaults.
#include "TestControls.h"
#include "TestPatches.h"
#include "Vc2PatchPluginTest.h"
#include "../Source/PluginProcessor.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/PluginVc2Save.h"
#include "../Source/Vc2FxTypes.h"
#include "../Source/Vc2Params.h"
#include "../Source/Vc2PatchFile.h"
#include "../Source/Vc2PatchStore.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <random>

namespace {
constexpr int kSystemEnd = 0x120;   // [FW] rom.4's system IDs are below it
constexpr int kDraws = 8;           // patches with every parameter drawn

// The VC-2's parameters a patch holds, by ID: of a COSM's types', those of the type it's on
std::map<juce::String, float> patchValues(VSynthEmuProcessor& p) {
    std::map<juce::String, float> out;
    const std::vector<uint8_t> store = p.vc2Play().current();
    for (const Vc2HostParam& h : vc2HostParams())
        if (h.id >= kSystemEnd && vc2CosmTypeHas(store, h.id, h.zone, h.cosm))
            out[h.paramId] = std::round(p.apvts.getRawParameterValue(h.paramId)->load());   // the host's 0-1 and back
    return out;
}
// The store less a COSM's dummy ID, which rom.4 fills with its Type as a file is read and leaves out as one's written
std::vector<uint8_t> lessDummies(std::vector<uint8_t> store) {
    constexpr int kDummy = 0x4a4, kZones = 2, kCosms = 2;   // [FW] rom.4 names it "!(dummy)"
    for (int zone = 0; zone < kZones; ++zone)
        for (int cosm = 0; cosm < kCosms; ++cosm) vc2StorePut(store, kDummy, 0, zone, cosm);
    return store;
}
// And its system's, which no patch holds
std::map<juce::String, float> systemValues(VSynthEmuProcessor& p) {
    std::map<juce::String, float> out;
    for (const Vc2HostParam& h : vc2HostParams())
        if (h.id < kSystemEnd) out[h.paramId] = p.apvts.getRawParameterValue(h.paramId)->load();
    return out;
}

void unchanged(TestChecks& check, const std::vector<DiskPatch>& patches, const juce::File& work) {
    VSynthEmuProcessor p(PluginMode::vc2);
    int same = 0;
    for (const DiskPatch& d : patches) {
        const juce::File file = work.getChildFile(d.name), saved = work.getChildFile("again.p02");
        writeTestFile(file, d.bytes);
        std::string why;
        const bool ok = p.loadVc2Patch(file) && saveVc2Patch(p, p.vc2PatchName(), saved, &why);
        const bool equal = ok && saved.hasIdenticalContentTo(file);
        if (!equal) check(false, d.name + " saved unchanged isn't its file: " + why);
        same += equal ? 1 : 0;
    }
    check(same == (int)patches.size() && same > 0, std::to_string(same) + " patches saved as their files");
}

// Every parameter drawn, the system's too, then an ID of the type the MFX is on
int drawAll(VSynthEmuProcessor& p, std::mt19937& rng) {
    for (const Vc2HostParam& h : vc2HostParams()) {
        auto* r = p.apvts.getParameter(h.paramId);
        const auto range = r->getNormalisableRange();
        const int span = (int)(range.end - range.start) + 1;
        setParam(p, h.paramId, range.start + (float)(rng() % (unsigned)span));
    }
    const Vc2FxBlock& mfx = vc2FxBlocks().front();
    setParam(p, vc2HostParamId(mfx.typeId, 0, 0), 1.0f + (float)(rng() % (unsigned)(mfx.types.size() - 1)));
    const int type = (int)p.apvts.getRawParameterValue(vc2HostParamId(mfx.typeId, 0, 0))->load();
    return mfx.types[(size_t)type].first;
}

void drawn(TestChecks& check, const DiskPatch& patch, const juce::File& work) {
    std::mt19937 rng(2024);
    const juce::File from = work.getChildFile("from.p02"), saved = work.getChildFile("drawn.p02");
    writeTestFile(from, patch.bytes);
    for (int n = 0; n < kDraws; ++n) {
        const std::string at = "drawn patch " + std::to_string(n) + ": ";
        VSynthEmuProcessor p(PluginMode::vc2), back(PluginMode::vc2);
        const auto system = systemValues(back);
        check(p.loadVc2Patch(from), at + "its patch should load");
        const int id = drawAll(p, rng);
        const XtTypedDesc* d = vc2TypedDesc(id);
        const int value = d->min + (int)(rng() % (unsigned)(d->max - d->min + 1));
        p.vc2Play().setFxParam(id, value);
        const auto want = patchValues(p);
        std::string why;
        check(saveVc2Patch(p, "Drawn " + juce::String(n), saved, &why), at + "should save: " + why);
        check(back.loadVc2Patch(saved), at + "the file should load");
        const auto got = patchValues(back);
        const auto apart = std::ranges::mismatch(want, got).in1;
        check(want == got, at + "every parameter should come back, not " +
                               (apart == want.end() ? "more" : apart->first.toStdString()));
        check(back.vc2Play().fxParam(id, value - 1) == value, at + "the MFX type's own ID should come back");
        check(lessDummies(back.vc2PatchStore()) == lessDummies(p.vc2PatchStore()), at + "the store should come back");
        check(back.vc2PatchName() == "Drawn " + juce::String(n) && p.vc2PatchName() == back.vc2PatchName(),
              at + "its name should come back, and be the playing patch's");
        check(systemValues(back) == system, at + "no system parameter should come with it");
    }
}

void named(TestChecks& check, const DiskPatch& patch, const juce::File& work) {
    VSynthEmuProcessor p(PluginMode::vc2);
    const juce::File from = work.getChildFile("named.p02"), saved = work.getChildFile("saved.p02");
    writeTestFile(from, patch.bytes);
    check(p.loadVc2Patch(from), "a patch should load to be named");
    const juce::String was = p.vc2PatchName();
    std::string why;
    const juce::File nowhere = work.getChildFile("named.p02").getChildFile("inside a file.p02");
    check(!saveVc2Patch(p, "Lost", nowhere, &why) && !why.empty() && p.vc2PatchName() == was,
          "a file that can't be written should say why and rename nothing");
    check(saveVc2Patch(p, "Twelve chars and more", saved), "a long name should save");
    check(p.vc2PatchName() == "Twelve chars", "a name should be cut at 12, not " + p.vc2PatchName().toStdString());
    juce::MemoryBlock state;
    p.getStateInformation(state);
    VSynthEmuProcessor back(PluginMode::vc2);
    back.setStateInformation(state.getData(), (int)state.getSize());
    check(back.vc2PatchName() == "Twelve chars" && vc2PatchStoreName(back.vc2PatchStore()) == "Twelve chars",
          "a session after a save should have the new name, its store too");
    check(p.vc2PatchStore() == back.vc2PatchStore(), "and the same store");
}

void withNone(TestChecks& check, const juce::File& work) {
    VSynthEmuProcessor p(PluginMode::vc2), back(PluginMode::vc2);
    const juce::File saved = work.getChildFile("none.p02");
    const auto defaults = patchValues(p);
    std::string why;
    check(p.vc2PatchStore().empty() && saveVc2Patch(p, "Fresh", saved, &why), "no patch should save: " + why);
    check(p.vc2PatchName() == "Fresh" && !p.vc2PatchStore().empty(), "and be the patch playing");
    check(back.loadVc2Patch(saved) && patchValues(back) == defaults && patchValues(p) == defaults,
          "what's saved with no patch loaded should be every parameter's default");
}
} // namespace

void vc2PatchSaveChecks(TestChecks& check, const std::vector<DiskPatch>& patches, const juce::File& work) {
    if (patches.empty()) return check(false, "no VC-2 patch to save");
    check(work.getChildFile("vc2none").createDirectory().wasOk(), "the test's folder should be made");
    unchanged(check, patches, work.getChildFile("vc2saved"));
    drawn(check, patches.front(), work.getChildFile("vc2drawn"));
    named(check, patches.front(), work.getChildFile("vc2named"));
    withNone(check, work.getChildFile("vc2none"));
}
