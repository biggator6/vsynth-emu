// A Rhythm Kit's tools through the processor (v735; HARDWARE_FIRMWARE.md {#kit-tools}), on a copy of TestKits.h's project
// for each check.
// - a kit saved unchanged: its five files byte for byte as they were, and as another kit the same five there, in the
//   place of what those numbers held and where one held none, that kit then playing;
// - edits on the keys of three patches, one with a wave from outside: saved, and loaded again sounding the same;
// - its name, its first patch's: in the session at once, in the file once saved, the file named by it; what is refused;
// - its Init: a key a zone, rom.2's own five patches, the kit's number and the file browsed staying;
// - its Delete: a kit's files and no other's, none of the factory project's;
// - a project saved from it: its five patches there, the project's others too, with no file at its first number.
// Run by VSynthEmuArpPluginTest after the keys, or alone (`VSynthEmuArpPluginTest rom kittools`).
#include "KitPluginTest.h"
#include "TestKitKeys.h"
#include "TestWave.h"
#include "../Source/PluginKitTools.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginProjectSave.h"
#include "../Source/XtFwPatchInit.h"
#include <set>

namespace {

using KitFiles = std::array<std::vector<uint8_t>, kKitPatches>;

ProjectPatches listed(const juce::File& project) { return projectAt(project, "p00"); }

juce::File browsedFile(const VSynthEmuProcessor& p) {
    return juce::File(p.apvts.state[modePatches(PluginMode::vsynth).browsedKey].toString());
}

// Kit `kit`'s five files' bytes, none for a number with no file
KitFiles kitFilesOf(const juce::File& project, int kit) {
    KitFiles files;
    for (int slot = 0; slot < kKitPatches; ++slot)
        if (const auto bytes = fileBytesOf(patchNumbered(listed(project), kitPatchNumber(kit, slot))))
            files[(size_t)slot] = *bytes;
    return files;
}

struct Tools {
    TestChecks& check;
    juce::File rom, work, whole;   // `whole`: the project each check copies

    juce::File copyOf(const juce::String& name) const {
        const juce::File to = work.getChildFile(name + ".prj");
        check(whole.copyDirectoryTo(to), "a copy of the project");
        return to;
    }
    Processor playing(const juce::File& project, int kit) const { return withKit(check, rom, listed(project), kit); }
    void save(VSynthEmuProcessor& p, const juce::File& project, int kit) const {
        std::string why;
        check(saveKit(p, project.getChildFile("Patch"), kit, &why) && encodesDone(p),
              "the kit should save as " + kitLabel(kit).toStdString() + ": " + why);
    }
    // The project's kit `kit` with its patches' stores, for its keys' zones and the panel's moves (TestKitKeys.h)
    Kit kitOf(const juce::File& project, int kit) const {
        Kit k { check, rom, work, listed(project), {} };
        const KitFiles files = kitFilesOf(project, kit);
        for (size_t slot = 0; slot < k.stores.size(); ++slot) k.stores[slot] = xtPatchStoreOf(files[slot]);
        return k;
    }
};

void savedUnchanged(const Tools& t) {
    constexpr int kFrom = 1, kGapped = 2, kEmpty = 3;   // kGapped: a kit with a number that has no patch
    const juce::File project = t.copyOf("Same");
    const KitFiles was = kitFilesOf(project, kFrom);
    const int patches = listed(project).patches.size();
    const Processor p = t.playing(project, kFrom);
    t.save(*p, project, kFrom);
    t.check(kitFilesOf(project, kFrom) == was, "a kit saved unchanged should be its files byte for byte");
    t.check(listed(project).patches.size() == patches, "and the project's files no more");
    for (const int kit : { kGapped, kEmpty }) {
        const std::string there = kitLabel(kit).toStdString();
        t.save(*p, project, kit);
        t.check(kitFilesOf(project, kit) == was, "the same five as " + there);
        t.check(PluginKits::playing(*p) == kit, there + " should then be the kit playing");
        const juce::File first = patchNumbered(listed(project), kitPatchNumber(kit, 0));
        t.check(browsedFile(*p) == first, "its first patch's file the one browsed");
    }
    t.check(kitFilesOf(project, kFrom) == was, "the kit copied from stays");
    std::set<int> numbers;
    for (const juce::File& f : listed(project).patches) numbers.insert(slotOfFile(f).value_or(0));
    t.check((int)numbers.size() == listed(project).patches.size(), "no number should have two files");
    t.check((int)numbers.size() == patches + 1 + kKitPatches, "and each its one: " + std::to_string(numbers.size()));
    for (int slot = 0; slot < kKitPatches; ++slot) {
        const auto nameAt = [&](int kit) {
            return patchNameOfFile(patchNumbered(listed(project), kitPatchNumber(kit, slot))).trim();
        };
        t.check(nameAt(kGapped) == nameAt(kFrom), "a file should be named by the patch it now holds");
    }
    std::string why;
    const Processor alone = newProcessor(t.rom);
    t.check(!saveKit(*alone, project.getChildFile("Patch"), kFrom, &why) && !why.empty(), "no kit, none saved");
    t.check(!saveKit(*p, project.getChildFile("Patch"), kKits + 1, &why), "nor as a kit there is none of");
}

// The gapped kit's missing number, played as an initialized patch, is one in the file once saved
void savedGap(const Tools& t) {
    constexpr int kGapped = 2;
    const juce::File project = t.copyOf("Gap");
    const Processor p = t.playing(project, kGapped);
    const juce::String gone = "patch " + juce::String(kKitMissing);
    t.check(p->getPatchNote().contains(gone), "the note should name the missing number");
    t.save(*p, project, kGapped);
    t.check(!p->getPatchNote().contains(gone), "and no more once it's saved");
    const juce::File made = patchNumbered(listed(project), kKitMissing);
    t.check(patchNameOfFile(made).trim() == "INIT PATCH", "the missing number's file, not "
            + made.getFileName().toStdString());
    const Processor again = t.playing(project, kGapped);
    t.check(!again->getPatchNote().contains("patch "), "none of its patches should be missing now");
}

void savedEdits(const Tools& t) {
    constexpr float kLevel = 31.0f, kCoarse = 5.0f;
    constexpr int kFrom = 1, kLevelled = 1, kWaved = 2, kTuned = 4;   // the slots edited
    constexpr long kFrames = 22050;
    const juce::File project = t.copyOf("Edits");
    const Kit k = t.kitOf(project, kFrom);
    const int waved = waveKeyOf(k, kWaved);
    const Processor p = t.playing(project, kFrom);
    k.to(*p, waveKeyOf(k, kLevelled));
    setParam(*p, Params::kTvaLevel, kLevel);
    k.to(*p, waved);
    p->loadFile(writeSoloWave(t.work, "tools.wav", kFrames), 0);
    t.check(encodesDone(*p), "a wave from outside");
    k.to(*p, waveKeyOf(k, kTuned));   // and left on it
    setParam(*p, Params::kPatchCoarse, kCoarse);
    t.save(*p, project, kFrom);
    const Kit saved = t.kitOf(project, kFrom);
    for (const int slot : { kLevelled, kWaved, kTuned })
        t.check(saved.stores[(size_t)slot] != k.stores[(size_t)slot], "each edited patch's file changed");
    const int number = xtPatchWaveNumber(saved.stores[kWaved], zoneOf(k, kWaved, waved), 0);
    const long frames = savedWaveLength(project, number);
    t.check(frames == kFrames, "the wave from outside in the project, not one of " + std::to_string(frames)
            + " frames");
    std::vector<int> keys;
    for (int slot = 0; slot < kKitPatches; ++slot)
        for (const int key : { octaveOf(slot).front(), waveKeyOf(k, slot), octaveOf(slot).back() }) keys.push_back(key);
    const Processor again = t.playing(project, kFrom);
    k.same(*p, *again, keys, "the edited kit saved and loaded");
}

void named(const Tools& t) {
    constexpr int kFrom = 1;
    const juce::File project = t.copyOf("Named");
    const KitFiles was = kitFilesOf(project, kFrom);
    const Processor p = t.playing(project, kFrom);
    std::string why;
    const juce::String before = p->getPatchName();
    for (const char* no : { "", "   ", "thirteen char", "a/b" })
        t.check(!PluginKitTools::name(*p, no, &why) && !why.empty() && p->getPatchName() == before,
                std::string("a kit shouldn't be named \"") + no + "\"");
    t.check(PluginKitTools::name(*p, " Drums twelve", &why) && p->getPatchName() == "Drums twelve", "its name: " + why);
    t.check(kitFilesOf(project, kFrom) == was, "in its file only once saved");
    juce::MemoryBlock session;
    p->getStateInformation(session);
    t.check(restored(t.check, t.rom, session)->getPatchName() == "Drums twelve", "a session should keep it");
    t.save(*p, project, kFrom);
    const juce::File first = patchNumbered(listed(project), kitPatchNumber(kFrom, 0));
    t.check(first.getFileName() == "493 Drums twelve.p00", "its first patch's file, not "
            + first.getFileName().toStdString());
    t.check(listed(project).patches.size() == listed(t.whole).patches.size(), "in the old one's place");
    t.check(t.playing(project, kFrom)->getPatchName() == "Drums twelve", "and loaded with it");
    const Processor alone = newProcessor(t.rom);
    t.check(!PluginKitTools::name(*alone, "Drums", &why), "no kit, none named");
}

void initialized(const Tools& t) {
    constexpr int kThere = 2;
    const juce::File project = t.copyOf("Init");
    const Processor p = t.playing(project, kThere);
    const juce::File browsed = browsedFile(*p);
    std::string why;
    t.check(PluginKitTools::init(*p, &why) && encodesDone(*p), "the kit should initialize: " + why);
    XtKitPatches fw;
    t.check(xtFwKitInit(fw) && PluginKits::playing(*p) == kThere, "the kit's number stays");
    t.check(browsedFile(*p) == browsed, "and the file a save is over");
    std::set<int> zones;
    for (const KitKey& key : PluginKitKeys::all(*p)) zones.insert(key.number);
    t.check((int)zones.size() == kLastKey - kFirstKey + 1, "a key a zone, not " + std::to_string(zones.size()));
    for (int slot = 0; slot < kKitPatches; ++slot)
        t.check(!silent(played(*p, { octaveOf(slot).front() })), "each octave should sound");
    t.save(*p, project, kThere);
    const Kit saved = t.kitOf(project, kThere);
    for (size_t slot = 0; slot < fw.size(); ++slot)
        t.check(saved.stores[slot] == fw[slot].store, "saved, rom.2's own initialized patch "
                + std::to_string(slot + 1));
    const Processor alone = newProcessor(t.rom);
    t.check(!PluginKitTools::init(*alone, &why), "no kit, none initialized");
}

void deleted(const Tools& t) {
    constexpr int kGone = 2, kNone = 3;
    const juce::File project = t.copyOf("Deleted");
    std::set<int> taken;
    const KitDiscard keep = [&taken](const juce::File& f) {
        taken.insert(slotOfFile(f).value_or(0));
        return f.deleteFile();
    };
    std::string why;
    const Processor p = t.playing(project, kGone);
    const auto gone = [&](int kit) { return PluginKitTools::remove(listed(project), kit, &why, keep); };
    t.check(gone(kGone), "the kit should delete: " + why);
    t.check(taken == std::set<int> { 498, 499, 501, 502 }, "its own files, and no other's");
    t.check(!hasKit(listed(project), kGone) && PluginKits::playing(*p) == kGone, "the kit playing goes on");
    t.save(*p, project, kGone);
    t.check(hasKit(listed(project), kGone), "and can be saved there again");
    taken.clear();
    t.check(!gone(kNone) && taken.empty(), "a kit that isn't there should be refused");
    ProjectPatches factory = listed(project);
    factory.project = factoryProject(PluginMode::vsynth);
    t.check(!PluginKitTools::remove(factory, kGone, &why, keep) && taken.empty(), "and the factory project's");
}

void projectSaved(const Tools& t) {
    constexpr int kFrom = 1;
    const juce::File project = t.copyOf("Whole"), dest = t.work.getChildFile("Dest.prj");
    const Kit k = t.kitOf(project, kFrom);
    const juce::File first = patchNumbered(listed(project), kitPatchNumber(kFrom, 0));
    t.check(first.deleteFile(), "the kit's first number with no file");
    const Processor p = t.playing(project, kFrom);
    k.to(*p, octaveOf(1).front());
    setParam(*p, Params::kPatchCoarse, 5.0f);
    ProjectSaved r;
    std::string why;
    t.check(saveProject(*p, browsedFile(*p), dest, r, &why) && encodesDone(*p), "the kit's project saved: " + why);
    const int held = listed(t.whole).patches.size();
    t.check(listed(dest).patches.size() == held && r.patches == held, "every patch of the project, the kit's five too");
    t.check(slotOfFile(r.patch) == kitPatchNumber(kFrom, 0), "its first patch's file told");
    const KitFiles was = kitFilesOf(project, kFrom), now = kitFilesOf(dest, kFrom);
    t.check(now[1] != was[1] && now[2] == was[2], "the edited patch as edited, another as it was");
}

} // namespace

int kitToolsTest(const juce::File& rom, const juce::File& work) {
    TestChecks check { "kittools" };
    const Processor romIn = newProcessor(rom);   // whose tables a patch's wave numbers are read by
    const Tools t { check, rom, work, writeKitProject(rom, work.getChildFile("KitTools.prj")) };
    savedUnchanged(t);
    savedGap(t);
    savedEdits(t);
    named(t);
    initialized(t);
    deleted(t);
    projectSaved(t);
    return check.summary();
}
