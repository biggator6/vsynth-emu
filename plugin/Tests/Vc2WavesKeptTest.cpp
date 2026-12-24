// The VC-2's own waves in the plugin (v810; PluginVc2Waves.h), VSynthEmuArpPluginTest's part for them, on the disk image's
// Internal.vc2 in the test's own folder.  A new session has the factory's 58 links and saves none; a wave imported goes
// to the first empty number and the tools move what they're asked to; a file rom.4 refuses undoes its import and says
// why; a session brings the library back, one whose file has gone says so and keeps its place for it; a project
// saved has the files, one read brings them, and one saved from the factory's keeps its own.
#include "TestPatches.h"
#include "TestWave.h"
#include "Vc2PatchPluginTest.h"
#include "Vc2WavesRig.h"
#include "../Source/PluginFactoryBank.h"
#include "../Source/PluginProject.h"
#include "../Source/PluginVc2Project.h"
#include "../Source/Vc2WavesInUse.h"

namespace {
constexpr int kLinks = 58, kMine = 59, kCopied = 100, kFrom = 7, kTo = 90, kGone = 12;   // [FW] links at 1 to 58
constexpr int kBrowsedPatch = 6;

void restored(VSynthEmuProcessor& p, const juce::MemoryBlock& state) {
    p.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
}

void linksAtFirst(TestChecks& check, VSynthEmuProcessor& p) {
    const PluginVc2Waves::Now n = wavesSettled(p);
    check(n.ready && !n.own && n.library.files().size() == kLinks && !n.library.own(1),
          "a new session should have the factory's 58 links");
    juce::ValueTree state("S");
    ownWavesOf(p).toState(state);
    check(state.getNumChildren() == 0, "a session with the factory's waves shouldn't hold them");
    check(ownWavesOf(p).waves().get() == vc2Waves(), "and should play from the process's");
}

void imported(TestChecks& check, VSynthEmuProcessor& p, const juce::File& wave) {
    std::string why;
    PluginVc2Waves& waves = ownWavesOf(p);
    check(waves.importFile(wave, std::nullopt, &why), "a wave should import: " + why);
    check(!waves.importFile(wave, kCopied, &why) && why.find("loaded") != std::string::npos,
          "a change while another loads should be refused: " + why);
    const PluginVc2Waves::Now n = wavesSettled(p);
    const std::string name = wave.getFileNameWithoutExtension().toStdString();
    check(n.own && n.library.own(kMine) && n.library.at(kMine)->name() == name,
          "it should be at the first empty number, 59: " + n.said.toStdString());
    check(!waves.importFile(wave, kMine, &why) && why.find("taken") != std::string::npos,
          "a number taken should be refused: " + why);
    check(!waves.importFile(wave.withFileExtension("txt"), kCopied, &why), "a .txt should be refused");
}

void toolsUsed(TestChecks& check, VSynthEmuProcessor& p) {
    std::string why;
    const Vc2WaveLibrary was = ownWavesOf(p).now().library;
    const auto nothing = [](Vc2WaveLibrary& l) { return l.remove(kCopied); };
    check(!ownWavesOf(p).change(nothing, &why), "nothing to delete should be refused");
    const bool tools = ownWavesOf(p).change([](Vc2WaveLibrary& l) {
        return l.copy(1, kCopied) && l.move(kFrom, kTo) && l.exchange(2, 3) && l.remove(kGone);
    }, &why);
    const PluginVc2Waves::Now n = wavesSettled(p);
    check(tools && n.said.isEmpty(), "the tools should do as asked: " + why + n.said.toStdString());
    const auto same = [&](int now, int then) {
        const Vc2LibraryFile *is = n.library.at(now), *had = was.at(then);
        return is != nullptr && had != nullptr && *is == *had;
    };
    check(same(kCopied, 1) && same(kTo, kFrom) && same(2, 3) && same(3, 2) && !n.library.at(kFrom)
              && !n.library.at(kGone),
          "a copy, a move, an exchange and a delete should be where they were asked");
}

void refusedImport(TestChecks& check, VSynthEmuProcessor& p, const juce::File& work) {
    const juce::File empty = work.getChildFile("nothing.wav");
    check(empty.create().wasOk(), "an empty file should be made");
    const Vc2WaveLibrary was = ownWavesOf(p).now().library;
    const auto playing = ownWavesOf(p).waves();
    std::string why;
    check(ownWavesOf(p).importFile(empty, std::nullopt, &why), "an empty .wav is rom.4's to refuse: " + why);
    const PluginVc2Waves::Now n = wavesSettled(p);
    check(n.said.contains("nothing") && n.library == was && ownWavesOf(p).waves() == playing,
          "refused, it should say so and leave the library as it was: " + n.said.toStdString());
}

void librarySessions(TestChecks& check, VSynthEmuProcessor& p, const juce::File& wave, const juce::MemoryBlock& older) {
    juce::MemoryBlock state, again;
    p.getStateInformation(state);
    const Vc2WaveLibrary mine = ownWavesOf(p).now().library;
    VSynthEmuProcessor back(PluginMode::vc2);
    restored(back, state);
    back.getStateInformation(again);
    check(again == state, "a session saved again before its waves are in should hold them");
    const PluginVc2Waves::Now n = wavesSettled(back);
    check(n.own && n.library == mine && n.said.isEmpty(), "a session should bring its waves: " + n.said.toStdString());
    restored(back, older);
    check(!wavesSettled(back).own && ownWavesOf(back).waves().get() == vc2Waves(),
          "a session with none should have the factory's");

    const juce::File aside = wave.getSiblingFile("aside.wav");
    check(wave.moveFileTo(aside), "the wave should move away");
    restored(back, state);
    const PluginVc2Waves::Now without = wavesSettled(back);
    check(without.said.contains(wave.getFullPathName()) && !without.library.at(kMine) && without.library.at(kCopied),
          "a wave that has gone should be said, the rest there: " + without.said.toStdString());
    juce::MemoryBlock kept;
    back.getStateInformation(kept);
    check(aside.moveFileTo(wave), "the wave should move back");
    restored(back, kept);
    check(wavesSettled(back).library == mine, "and its place kept in the session, for when it's there again");
}

void libraryProjects(TestChecks& check, VSynthEmuProcessor& p, const juce::File& work) {
    const juce::File bank = factoryProject(PluginMode::vc2), saved = work.getChildFile("Waves.vc2");
    const juce::File patch = projectAt(bank, "p02").patches[kBrowsedPatch];
    const Vc2WaveLibrary mine = ownWavesOf(p).now().library;
    ProjectSaved r;
    std::string why;
    check(p.loadVc2Patch(patch) && saveVc2Project(p, patch, saved, r, &why), "the project should save: " + why);
    const juce::File folder = saved.getChildFile("Wave");
    const bool all = std::ranges::all_of(mine.files(), [&](const auto& f) {
        return fileBytesOf(folder.getChildFile(juce::String(mine.fileName(f.first)))) == *f.second.bytes;
    });
    const int count = static_cast<int>(mine.files().size());
    check(all && r.waves == count && folder.getNumberOfChildFiles(juce::File::findFiles) == count,
          "a project saved should have the session's wave files and no others");

    VSynthEmuProcessor other(PluginMode::vc2);
    wavesSettled(other);
    const juce::File from = projectAt(saved, "p02").patches[kBrowsedPatch], kept = work.getChildFile("WavesKept.vc2");
    check(other.loadVc2Patch(from) && saveVc2Project(other, from, kept, r, &why)
              && filesApart(folder, kept.getChildFile("Wave")).isEmpty() && !ownWavesOf(other).now().own,
          "a project saved from the factory's waves should keep its own: " + why);
    check(!ownWavesOf(other).readProject(work, &why) && why.find("Wave") != std::string::npos,
          "a folder with no waves should say so: " + why);
    check(ownWavesOf(other).readProject(saved, &why), "a project's waves should be read: " + why);
    const PluginVc2Waves::Now n = wavesSettled(other);
    check(n.own && n.library == mine, "and be the session's: " + n.said.toStdString());
}
} // namespace

void vc2WavesChecks(TestChecks& check, VSynthEmuProcessor& p, const juce::File& work) {
    const juce::File folder = work.getChildFile("ownwaves");
    check(folder.createDirectory().wasOk(), "the waves' folder should be made");
    const juce::File wave = writeTestWave(folder, 1);
    linksAtFirst(check, p);
    juce::MemoryBlock older;
    p.getStateInformation(older);
    imported(check, p, wave);
    toolsUsed(check, p);
    refusedImport(check, p, folder);
    librarySessions(check, p, wave, older);
    libraryProjects(check, p, folder);
}
