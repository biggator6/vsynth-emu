// A project's own files through the processor (v600 on).  v600: a project's link to a preset wave (.w00).  A patch of
// the image's whose OSC 1 plays wave N, in a project whose slot N links to another preset wave, M: the patch's load
// follows the link to M, not to N (in Internal.prj slot n links to preset n, so a reader that took the slot for the
// preset would pass there), the OSC holds the link's file and M's own settings, and a link loads into an OSC by itself
// too.  A link past the library loads nothing and the patch's note says why.  The waves expected are read apart from the
// plugin's reader: the disk image opened here, its library built, and each stream read from its bytes.  v652: a link
// followed in a fresh run whose instance took another copy of rom.2 first (givenAfterAnotherCopy).  v659: the factory
// banks (FactoryBankTest.cpp).
// Run: VSynthEmuProjectTest <rom.2.bin>.  Exit 0 if every check holds.
#include "ProjectTest.h"
#include "TestChecks.h"
#include "TestMain.h"
#include "TestPatches.h"
#include "../Source/PluginAppFolder.h"
#include "../Source/PluginPatchFiles.h"
#include "../Source/PluginProcessor.h"
#include "../Source/XtFirmware.h"
#include "../Source/XtPatch.h"
#include "../Source/XtPresetWaves.h"
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

namespace {

constexpr int kPastLibrary = 999;
constexpr const char* kDiskImageName = "V-SynthXTDiskImage.bin.0.bin";
constexpr const char* kRomName = "V-SynthXT.rom.2.bin";   // as a new instance seeks it in the app folder
const juce::String kFirstCopy = "--first-copy";           // the fresh run's argument (givenAfterAnotherCopy)
const juce::String kImageAfter = "--image-after";         // the fresh run's argument (imageAfterMiss)

// A link file's bytes, as the XT writes one: "link", 4, the number; "name", 16, the name padded with spaces
std::vector<uint8_t> linkFile(int number, const std::string& name) {
    std::vector<uint8_t> f { 'l', 'i', 'n', 'k', 4, 0, 0, 0 };
    for (int b = 0; b < 4; ++b) f.push_back(static_cast<uint8_t>(number >> (8 * b)));
    f.insert(f.end(), { 'n', 'a', 'm', 'e', 16, 0, 0, 0 });
    std::string padded = name.substr(0, 16);
    padded.resize(16, ' ');
    f.insert(f.end(), padded.begin(), padded.end());
    return f;
}

// The preset waves, read apart from the plugin's reader
struct Presets {
    XtDiskImage disk;
    XtPresetWaves waves;
    std::optional<XtWaveFile> read(int number) const {
        const XtPresetWave* w = waves.wave(number);
        XtWaveFile out;
        if (!w || !xtWaveRead(&disk.bytes()[w->at], w->bytes, out)) return std::nullopt;
        return out;
    }
};

// The OSC's controls hold this wave's own settings: putting them on again changes nothing
bool sameSettings(const XtSynth::OscControls& o, const XtWaveFile& w) {
    XtSynth::OscControls with = o;
    xtWaveOntoControls(w, with);
    return with.rootKey == o.rootKey && with.origTempo == o.origTempo && with.loopStart == o.loopStart
           && with.loopEnd == o.loopEnd && with.loopMode == o.loopMode;
}

// The first patch whose OSC 1 plays a preset wave, and a preset wave other than its own whose settings aren't its own's
struct Case {
    ImagePatch patch;
    int own = 0, other = 0;
    XtWaveFile otherWave;
};
std::optional<Case> caseOf(const juce::File& rom, const Presets& presets) {
    for (ImagePatch& m : imagePatches(rom)) {
        const int own = xtPatchWaveNumber(m.store, 0, 0);
        const auto ownWave = presets.read(own);
        if (!ownWave) continue;
        XtSynth::OscControls a;
        xtWaveOntoControls(*ownWave, a);
        for (int other = presets.waves.count(); other >= 1; --other) {
            const auto o = presets.read(other);
            if (other == own || !o) continue;
            XtSynth::OscControls b;
            xtWaveOntoControls(*o, b);
            if (a.rootKey != b.rootKey || a.origTempo != b.origTempo) return Case { m, own, other, *o };
        }
    }
    return std::nullopt;
}

juce::File waveFile(const juce::File& project, int slot, const std::string& name) {
    return project.getChildFile("Wave").getChildFile(juce::String(slot).paddedLeft('0', 3) + " " + name + ".w00");
}

// v652: the preset waves sought beside the rom.2 an instance is given when the process took another copy of it first,
// as the user's REAPER did (2026-12-01): a new instance takes the app folder's copy as it starts, the one the user then
// chooses, the disk image beside it, is the same image and isn't read again, and the waves were sought beside the
// first copy alone.  A fresh run of this program, the app folder holding a copy of rom.2 and no disk image, given
// rom.2 in a folder of its own with the disk image beside it, then `link`; run last, and the app folder's copy taken
// out after, so the checks before it are as they were.
// The app folder holding a link to rom.2 and no disk image, as the user's did, for a fresh run to take first: the
// link, or none if it couldn't be made so
juce::File firstCopyLinked(const juce::File& rom) {
    const juce::File first = appDir().getChildFile(kRomName);
    return rom.createSymbolicLink(first, true) && !first.getSiblingFile(kDiskImageName).exists() ? first : juce::File();
}

void givenAfterAnotherCopy(TestChecks& check, const juce::File& rom, const juce::File& work, const juce::File& link) {
    const juce::File chosen = work.getChildFile("Chosen").getChildFile(kRomName);
    const juce::File first = firstCopyLinked(rom);
    check(chosen.getParentDirectory().createDirectory() && rom.createSymbolicLink(chosen, true)
              && rom.getSiblingFile(kDiskImageName).createSymbolicLink(chosen.getSiblingFile(kDiskImageName), true)
              && first != juce::File(),
          "the test's copies of rom.2 and the disk image should be linked, none beside the app folder's");
    const juce::String said = thisProgramSays({ chosen.getFullPathName(), kFirstCopy, link.getFullPathName() });
    first.deleteFile();
    check(said.contains("first " + first.getFullPathName() + ";"),
          "the fresh run's instance should take the app folder's copy of rom.2 first: " + said.trim().toStdString());
    check(said.contains("link loaded"), "a link should find the disk image beside the rom.2 given, after another copy "
                                        "was taken first: " + said.trim().toStdString());
}

// The fresh run (givenAfterAnotherCopy): a new instance, then `chosen` given and `link` loaded into an OSC
int firstCopyRun(const juce::File& chosen, const juce::File& link) {
    juce::ScopedJuceInitialiser_GUI init;
    VSynthEmuProcessor p;   // takes the first rom.2 a new instance finds, the app folder's copy
    const std::string first = xtFwRomPath();
    const bool given = p.setRomFile(chosen);
    p.loadFile(link);
    std::printf("first %s; %s; link %s: %s\n", first.c_str(), given ? "given" : "not given",
                p.hasFileLoaded() ? "loaded" : "not loaded", p.getStatusText().toRawUTF8());
    return 0;
}

// v653: a miss not kept.  The user's AU in REAPER followed a link before the disk image was put beside the app
// folder's rom.2 (2026-12-01); its images' paths never changed after, so it never sought the image again, and the
// VST3, whose paths did change, found it.  A fresh run, the app folder holding a link to rom.2 and no disk image: a
// link misses, the disk image is put beside the app folder's copy, and the same link loaded again should find it.
void imageAfterMiss(TestChecks& check, const juce::File& rom, const juce::File& link) {
    const juce::File first = firstCopyLinked(rom);
    check(first != juce::File(), "the app folder's copy of rom.2 should be linked, with no disk image beside it");
    const juce::String said = thisProgramSays({ rom.getSiblingFile(kDiskImageName).getFullPathName(), kImageAfter,
                                                link.getFullPathName() });
    first.getSiblingFile(kDiskImageName).deleteFile();
    first.deleteFile();
    check(said.contains("before: not loaded;"),
          "with no disk image beside the app folder's copy, the link should miss first: " + said.trim().toStdString());
    check(said.contains("put; after: loaded"), "the disk image put beside the rom.2 after a miss should be found "
                                               "when the link is loaded again: " + said.trim().toStdString());
}

// The fresh run (imageAfterMiss): a new instance, `link` loaded, `image` linked beside the rom.2 it took, `link` again
int imageAfterRun(const juce::File& image, const juce::File& link) {
    juce::ScopedJuceInitialiser_GUI init;
    VSynthEmuProcessor p;   // takes the app folder's copy, no disk image beside it
    p.loadFile(link);
    const bool before = p.hasFileLoaded();
    const juce::File beside = juce::File(juce::String(xtFwRomPath())).getSiblingFile(kDiskImageName);
    const bool put = image.createSymbolicLink(beside, true);
    p.loadFile(link);
    std::printf("before: %s; %s; after: %s: %s\n", before ? "loaded" : "not loaded", put ? "put" : "not put",
                p.hasFileLoaded() ? "loaded" : "not loaded", p.getStatusText().toRawUTF8());
    return 0;
}

int run(const juce::File& rom, const juce::File& work) {
    TestChecks check { "VSynthEmuProjectTest" };
    VSynthEmuProcessor q;   // the firmware in, for the patches' and the waves' reads; later a link into its OSC 2
    check(q.setRomFile(rom), "the ROM should open");
    Presets presets;
    const bool image = presets.disk.open(rom.getSiblingFile(kDiskImageName).getFullPathName().toStdString());
    check(image && presets.waves.build(presets.disk), "the disk image beside the ROM should hold the preset waves");
    const std::optional<Case> c = image ? caseOf(rom, presets) : std::nullopt;
    check(c.has_value(), "a patch of the image's whose OSC 1 plays a preset wave");
    if (!c) return check.summary();

    // Slot `own` of a project links to preset `other`
    const juce::File project = work.getChildFile("Linked.prj");
    const std::string otherName = presets.waves.wave(c->other)->name;
    const juce::File link = waveFile(project, c->own, otherName);
    writeTestFile(link, linkFile(c->other, otherName));
    check(isVSynthWave(link), "a link file should be taken for a V-Synth wave");
    auto p = loadedWith(check, rom, c->patch, project.getChildFile("Patch").getChildFile("001 Linked.p00"));
    const XtSynth::Controls now = p->currentControls();
    check(p->hasFileLoaded(0) && p->getLoadedFileName(0) == link.getFileName(), "OSC 1 should hold the link's file");
    check(sameSettings(now, c->otherWave), "OSC 1 should have the linked wave's own settings, preset "
                                               + std::to_string(c->other) + "'s, not slot " + std::to_string(c->own)
                                               + "'s preset's");

    // A link by itself into OSC 2
    q.loadFile(link, 1);
    check(q.hasFileLoaded(1) && q.getLoadedFileName(1) == link.getFileName(),
          "a link should load into an OSC by itself");

    // A link past the library: nothing for OSC 1, and the note says why
    const juce::File past = work.getChildFile("Past.prj");
    writeTestFile(waveFile(past, c->own, "Nowhere"), linkFile(kPastLibrary, "Nowhere"));
    auto r = loadedWith(check, rom, c->patch, past.getChildFile("Patch").getChildFile("001 Past.p00"));
    check(!r->hasFileLoaded(0), "a link past the library should load nothing");
    check(r->getPatchNote().contains("no wave " + juce::String(c->own) + ": no such preset wave"),
          "the patch's note should say why its wave is missing: " + r->getPatchNote().toStdString());
    projectSaveChecks(q, rom, work.getChildFile("Saves"), check);   // v602
    projectSaveAsChecks(*p, project.getChildFile("Patch").getChildFile("001 Linked.p00"), rom,
                        work.getChildFile("Projects"), check);   // v603
    projectSaveWavesChecks(*p, project.getChildFile("Patch").getChildFile("001 Linked.p00"),
                           work.getChildFile("Waves"), check);   // v677
    projectSavePlayedChecks(*p, project.getChildFile("Patch").getChildFile("001 Linked.p00"), rom,
                            work.getChildFile("Played"), check);   // v703
    projectInitChecks(rom, work.getChildFile("Init"), check);   // v473
    givenAfterAnotherCopy(check, rom, work, link);               // v652
    imageAfterMiss(check, rom, link);                            // v653
    factoryBankChecks(rom, check);                               // v659
    return check.summary("patch " + c->patch.name + ", slot " + std::to_string(c->own) + " linked to preset "
                         + std::to_string(c->other));
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 4 && kFirstCopy == argv[2]) return firstCopyRun(juce::File(argv[1]), juce::File(argv[3]));
    if (argc == 4 && kImageAfter == argv[2]) return imageAfterRun(juce::File(argv[1]), juce::File(argv[3]));
    return testMain(argc, argv, "VSynthEmuProjectTest", run);
}
