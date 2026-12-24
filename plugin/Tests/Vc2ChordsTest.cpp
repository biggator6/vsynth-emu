// The VC-2's twelve chords in the plugin (v809; PluginVc2Chords.h), VSynthEmuArpPluginTest's part for them, on the disk
// image's Internal.vc2 in the test's own folder.  A new session has the factory's chords and saves none; one moved, and
// one stored, come back with a session, and a state with none gives the factory's; a project saved has the session's
// and the Grid, and nothing else of its file moved, the Grid moved alone leaves the project's chords, and one saved from
// what a session starts with keeps its own; a project's are read only when asked, and a folder with none changes
// nothing.
#include "TestControls.h"
#include "TestPatches.h"
#include "Vc2PatchPluginTest.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/PluginProject.h"
#include "../Source/PluginVc2Params.h"
#include "../Source/PluginVc2Project.h"
#include "../Source/Vc2ChordSettings.h"

namespace {
constexpr size_t kMoved = 3, kStored = 7, kThirdNote = 2;
constexpr int kNewGrid = 2, kBrowsedPatch = 6;   // rom.4's own Grid is 5
constexpr std::array<uint8_t, 2> kPlayedIn = { 71, 40 };   // not in their order up the keyboard

PluginVc2Chords& chordsOf(VSynthEmuProcessor& p) { return p.vc2Play().chords(); }

std::optional<Vc2ChordsKept> keptIn(const juce::File& project) {
    Vc2ChordsKept kept;
    const auto bytes = fileBytesOf(project.getChildFile(kVc2SystemFile));
    return bytes && vc2ChordsRead(*bytes, kept) ? std::optional(kept) : std::nullopt;
}

void factorysFirst(TestChecks& check, VSynthEmuProcessor& p, const juce::File& bank) {
    const PluginVc2Chords::Now n = chordsOf(p).now();
    const auto factory = keptIn(bank);
    check(factory.has_value(), "the factory's project should have the chords");
    check(n.ready && !n.own && factory && n.chords == factory->chords,
          "a new session should have the factory's chords");
    juce::ValueTree state("S");
    chordsOf(p).toState(state);
    check(state.getNumProperties() == 0, "a session with chords nobody moved shouldn't hold them");
}

void edits(TestChecks& check, VSynthEmuProcessor& p) {
    PluginVc2Chords& chords = chordsOf(p);
    const PluginVc2Chords::Now was = chords.now();
    chords.set(kMoved, kThirdNote, 999);
    const PluginVc2Chords::Now n = chords.now();
    check(n.own && n.seq != was.seq && n.chords.note[kMoved][kThirdNote] == Vc2Chords::kOff,
          "a note past the range should stop at OFF, and the chords be the session's");
    chords.store(kStored, {});
    check(chords.now().chords == n.chords, "nothing played shouldn't be stored");
    chords.store(kStored, kPlayedIn);
    const std::array<uint8_t, Vc2Chords::kNotes> want = { 71, 40, Vc2Chords::kOff, Vc2Chords::kOff };
    check(chords.now().chords.note[kStored] == want, "a chord stored should be its keys as played, the rest OFF");
    Vc2Chords rest = chords.now().chords;
    rest.note[kStored] = was.chords.note[kStored];
    rest.note[kMoved][kThirdNote] = was.chords.note[kMoved][kThirdNote];
    check(rest == was.chords, "and the other chords as they were");
}

void sessionsKept(TestChecks& check, VSynthEmuProcessor& p, const juce::MemoryBlock& older) {
    const auto open = [](VSynthEmuProcessor& in, const juce::MemoryBlock& state) {
        in.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    };
    juce::MemoryBlock state;
    p.getStateInformation(state);
    const Vc2Chords mine = chordsOf(p).now().chords;
    VSynthEmuProcessor back(PluginMode::vc2);
    open(back, state);
    back.vc2Play().tick();
    check(chordsOf(back).now().own && chordsOf(back).now().chords == mine, "a session should bring its chords back");
    open(back, older);
    const auto factory = keptIn(factoryProject(PluginMode::vc2));
    check(!chordsOf(back).now().own && factory && chordsOf(back).now().chords == factory->chords,
          "a session with none should have the factory's");
}

// The two projects' files alike once the second has the first's chords put back in it
bool onlyChordsMoved(const juce::File& was, const juce::File& is) {
    auto a = fileBytesOf(was.getChildFile(kVc2SystemFile)), b = fileBytesOf(is.getChildFile(kVc2SystemFile));
    Vc2ChordsKept had;
    return a && b && *a != *b && vc2ChordsRead(*a, had) && vc2ChordsPut(had, *b) && *a == *b;
}

void projectsKept(TestChecks& check, VSynthEmuProcessor& p, const juce::File& bank, const juce::File& work) {
    const juce::String grid = vc2HostParamId(kVc2ChordGrid, 0, 0);
    const juce::File patch = projectAt(bank, "p02").patches[kBrowsedPatch], saved = work.getChildFile("Chords.vc2");
    ProjectSaved r;
    std::string why;
    const Vc2Chords mine = chordsOf(p).now().chords;
    setParam(p, grid, static_cast<float>(kNewGrid));
    check(p.loadVc2Patch(patch) && saveVc2Project(p, patch, saved, r, &why), "the project should save: " + why);
    check(keptIn(saved) == Vc2ChordsKept { mine, kNewGrid }, "a project saved should have the chords and the Grid");
    check(onlyChordsMoved(bank, saved), "and nothing else of its file moved");
    const bool none = !chordsOf(p).readProject(work, &why) && why.find(kVc2SystemFile) != std::string::npos;
    check(none && chordsOf(p).now().chords == mine, "a folder without them should say so and change nothing");
    chordsOf(p).set(kMoved, 0, 1);
    check(chordsOf(p).now().chords != mine, "a note moved after the save should be the session's alone");
    check(chordsOf(p).readProject(saved, &why) == kNewGrid, "a project's Grid should come with its chords: " + why);
    check(chordsOf(p).now().own && chordsOf(p).now().chords == mine, "and its chords be the session's");

    VSynthEmuProcessor other(PluginMode::vc2);
    other.vc2Play().tick();
    const juce::File from = projectAt(saved, "p02").patches[kBrowsedPatch];
    const juce::File kept = work.getChildFile("ChordsKept.vc2"), moved = work.getChildFile("ChordsGrid.vc2");
    check(other.loadVc2Patch(from) && saveVc2Project(other, from, kept, r, &why) && keptIn(kept) == keptIn(saved),
          "a project saved from what a session starts with should keep its own: " + why);
    check(!chordsOf(other).now().own, "and browsing it shouldn't have taken its chords up");
    setParam(other, grid, 0.0f);
    check(saveVc2Project(other, from, moved, r, &why) && keptIn(moved) == Vc2ChordsKept { mine, 0 },
          "the Grid moved alone should leave the project's chords: " + why);
    const bool gone = moved.getChildFile(kVc2SystemFile).deleteFile();
    const bool given = gone && chordsOf(p).writeProject(moved, kNewGrid, &why);
    check(given && keptIn(moved) == Vc2ChordsKept { mine, kNewGrid },
          "a project with no such file should be given one: " + why);
}
} // namespace

void vc2ChordsChecks(TestChecks& check, VSynthEmuProcessor& p, const juce::File& work) {
    const juce::File bank = factoryProject(PluginMode::vc2);
    factorysFirst(check, p, bank);
    juce::MemoryBlock older;
    p.getStateInformation(older);
    edits(check, p);
    sessionsKept(check, p, older);
    projectsKept(check, p, bank, work);
}
