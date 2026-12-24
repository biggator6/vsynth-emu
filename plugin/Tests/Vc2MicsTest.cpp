// The VC-2's eight mic settings in the plugin (v807; PluginVc2Mics.h), VSynthEmuArpPluginTest's part for them, on the
// disk image's Internal.vc2 in the test's own folder.  A new session has the factory's eight and saves none; an edit, a
// name and the one that's on come back with a session, an older session's state gives the factory's again; a project
// saved has the session's, and nothing else of its file moved, while one saved from untouched settings keeps its own; a
// project's are read only when asked, and a folder with none changes nothing.
#include "TestControls.h"
#include "TestPatches.h"
#include "Vc2PatchPluginTest.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/PluginProject.h"
#include "../Source/PluginVc2Project.h"

namespace {
constexpr int kThird = 2, kBrowsed = 6, kLowGain = 0x512;   // [FW] EQ Low Gain, 0 to 30
constexpr size_t kRecords = 0x30, kRecord = 0x1d;           // [FW] the file's records

PluginVc2Mics& micsOf(VSynthEmuProcessor& p) { return p.vc2Play().mics(); }

Vc2MicBank micsInProject(const juce::File& project) {
    Vc2MicBank bank;
    const auto bytes = fileBytesOf(project.getChildFile(kVc2MicFile));
    return bytes && vc2MicRead(*bytes, bank) ? bank : Vc2MicBank();
}

juce::MemoryBlock sessionOf(VSynthEmuProcessor& p) {
    juce::MemoryBlock state;
    p.getStateInformation(state);
    return state;
}

void newSession(TestChecks& check, VSynthEmuProcessor& p, const juce::File& bank) {
    const PluginVc2Mics::Now n = micsOf(p).now();
    check(n.ready && !n.own && n.at == 0 && n.bank == micsInProject(bank),
          "a new session should have the factory's eight mic settings");
    check(n.bank[0].name == "NoEffect" && micsOf(p).asked().setting == n.bank[0].setting,
          "and the first should be on, NoEffect");
    juce::ValueTree state("S");
    micsOf(p).toState(state);
    check(state.getNumProperties() == 0, "a session with settings nobody moved shouldn't hold them");
}

// The third on, moved and named; past its range held to it
void edited(TestChecks& check, VSynthEmuProcessor& p) {
    PluginVc2Mics& mics = micsOf(p);
    const uint64_t was = mics.asked().seq;
    mics.choose(kThird);
    check(!mics.now().own && mics.asked().seq != was, "one chosen should reach the driver, and not be an edit");
    mics.set(kLowGain, 99);
    mics.rename("Stage|Vox and more");
    const PluginVc2Mics::Now n = mics.now();
    check(n.own && n.bank[kThird].setting.at(kLowGain) == 30, "a value past its range should stop at its end");
    check(n.bank[kThird].name == "Stage|Vo", "a name should be its first eight characters");
    check(mics.asked().setting == n.bank[kThird].setting, "the driver should be asked for the one that's on");
}

void sessions(TestChecks& check, VSynthEmuProcessor& p, const juce::MemoryBlock& older) {
    const juce::MemoryBlock state = sessionOf(p);
    const PluginVc2Mics::Now had = micsOf(p).now();
    VSynthEmuProcessor back(PluginMode::vc2);
    back.setStateInformation(state.getData(), (int)state.getSize());
    const PluginVc2Mics::Now n = micsOf(back).now();
    check(n.own && n.at == had.at && n.bank == had.bank, "a session should bring its mic settings back");
    back.vc2Play().tick();
    check(micsOf(back).now().bank == had.bank, "and the factory's read after it shouldn't take their place");
    back.setStateInformation(older.getData(), (int)older.getSize());
    const PluginVc2Mics::Now old = micsOf(back).now();
    const Vc2MicBank factory = micsInProject(factoryProject(PluginMode::vc2));
    check(!old.own && old.at == 0 && old.bank == factory && old.bank != had.bank,
          "a session with none should have the factory's");
}

// A project saved with the settings moved: the third's record alone, then read again by asking
void projects(TestChecks& check, VSynthEmuProcessor& p, const juce::File& bank, const juce::File& work) {
    const juce::File patch = projectAt(bank, "p02").patches[kBrowsed], saved = work.getChildFile("Mics.vc2");
    ProjectSaved r;
    std::string why;
    check(p.loadVc2Patch(patch) && saveVc2Project(p, patch, saved, r, &why), "the project should save: " + why);
    const Vc2MicBank mine = micsOf(p).now().bank;
    check(micsInProject(saved) == mine, "a project saved should have the session's mic settings");
    const auto was = fileBytesOf(bank.getChildFile(kVc2MicFile)), is = fileBytesOf(saved.getChildFile(kVc2MicFile));
    bool others = was && is && was->size() == is->size();
    for (size_t i = 0; others && i < was->size(); ++i)
        others = (*was)[i] == (*is)[i] || (i >= kRecords && (i - kRecords) / kRecord == (size_t)kThird);
    check(others, "and nothing of its file but the setting moved");
    const bool read = micsOf(p).readProject(work, &why);
    check(!read && why.find(kVc2MicFile) != std::string::npos && micsOf(p).now().bank == mine,
          "a folder without them should say so and change nothing");
    check(micsOf(p).readProject(bank, &why) && micsOf(p).now().bank == micsInProject(bank),
          "a project's should be read when asked: " + why);

    VSynthEmuProcessor untouched(PluginMode::vc2);   // its settings the factory's: the project's own stay
    untouched.vc2Play().tick();
    const juce::File from = projectAt(saved, "p02").patches[kBrowsed], again = work.getChildFile("MicsKept.vc2");
    const bool kept = untouched.loadVc2Patch(from) && saveVc2Project(untouched, from, again, r, &why);
    check(kept && micsInProject(again) == mine,
          "a project saved from settings nobody moved should keep its own: " + why);
    check(!micsOf(untouched).now().own, "and browsing it shouldn't have taken its settings up");
    const bool given = again.getChildFile(kVc2MicFile).deleteFile() && micsOf(p).writeProject(again, &why);
    check(given && micsInProject(again) == micsOf(p).now().bank,
          "a project with no such file should be given one: " + why);
}
} // namespace

void vc2MicsChecks(TestChecks& check, const juce::File& rom, const juce::File& work) {
    VSynthEmuProcessor p(PluginMode::vc2);
    p.setRomFile(rom);
    p.vc2Play().tick();
    const juce::File bank = factoryProject(PluginMode::vc2);
    newSession(check, p, bank);
    const juce::MemoryBlock older = sessionOf(p);
    edited(check, p);
    sessions(check, p, older);
    projects(check, p, bank, work);
}
