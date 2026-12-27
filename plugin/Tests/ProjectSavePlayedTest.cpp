// A project saved with waves from outside it, as the XT would hold what the plugin plays (ProjectTest.h, v703; the
// user's d-29 and d-30, 2026-12-15).  On the link test's project, each case saved into a project of its own.
#include "ProjectTest.h"
#include "TestControls.h"
#include "TestNote.h"
#include "TestPatches.h"
#include "TestWave.h"
#include "../Source/PluginParamIds.h"
#include "../Source/PluginPatchFiles.h"
#include "../Source/PluginProject.h"
#include "../Source/PluginProjectSave.h"
#include "../Source/PluginWaveEdit.h"
#include "../Source/XtEncoded.h"
#include "../Source/XtFwWaveFile.h"
#include <string>
#include <vector>

namespace {
constexpr int kOsc1 = 0, kOsc2 = 1;   // the link test's patch plays its own wave on OSC 1
constexpr int kBlock = 512, kBlocks = 64, kChannels = 2;
constexpr int kFloatBits = 32, kRate = 44100, kSoloFrames = 44100;
constexpr float kPcm = 1.0f;          // OSC Type PCM, an OSC that plays a wave
constexpr float kLoopMoved = 25.0f;   // a Loop Start, in percent, a V-Synth wave's own loop doesn't have
constexpr float kLoopFirst = 10.0f;   // another, the record case's before it moves
constexpr float kRightShare = 0.5f;   // the stereo float file's right channel: its left at half
constexpr int kLeft = 0, kRight = 1;  // a buffer's channels

// The project saved to `dest`, its waves written (the encode pool done): the file at OSC `osc`'s slot, none if none
juce::File savedWaveOf(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& dest, ProjectSaved& r,
                       std::string& why, int osc = kOsc2) {
    if (!saveProject(p, patch, dest, r, &why) || !encodesDone(p)) return {};
    return findWave(dest.getChildFile("Wave"), savedWave(r.patch, osc));
}

// `wave` on OSC `osc`, a PCM OSC, encoded as Encode Type Auto; whether it got there
bool playing(VSynthEmuProcessor& p, const juce::File& wave, int osc = kOsc2) {
    setParam(p, Params::oscId(osc, Params::kOscType), kPcm);
    p.loadFile(wave, osc);
    return encodesDone(p);
}

// The first note a fresh processor plays of `patch`, with `wave` on OSC 2 when given, its waves encoded (a processor's
// later notes don't repeat its first: each render here is a fresh processor's first)
std::vector<float> heard(const juce::File& rom, const juce::File& patch, const juce::File& wave = {}) {
    VSynthEmuProcessor q;
    q.setRomFile(rom);
    if (!q.loadPatch(patch) || !encodesDone(q) || (wave != juce::File() && !playing(q, wave))) return {};
    return playNote(q, kBlock, kBlocks, kChannels);
}

// The 16-bit samples of a file's channels as the XT imports them (xtSynthImport)
std::vector<int16_t> importedOf(const juce::File& f) {
    const juce::AudioBuffer<float> a = readWav(f);
    std::vector<std::vector<float>> chans;
    for (int c = 0; c < a.getNumChannels(); ++c)
        chans.emplace_back(a.getReadPointer(c), a.getReadPointer(c) + a.getNumSamples());
    return chans.empty() ? std::vector<int16_t>() : xtSynthImport(chans, kRate, 16);
}

// `plain`'s audio as a stereo float WAV (32-bit floats, which the XT's loader refuses): its left, its right at half
bool writeStereoFloat(const juce::File& to, const juce::File& plain) {
    const juce::AudioBuffer<float> mono = readWav(plain);
    juce::AudioBuffer<float> stereo(kChannels, mono.getNumSamples());
    stereo.copyFrom(kLeft, 0, mono.getReadPointer(kLeft), mono.getNumSamples(), 1.0f);
    stereo.copyFrom(kRight, 0, mono.getReadPointer(kLeft), mono.getNumSamples(), kRightShare);
    return writeWav(to, stereo, kRate, kFloatBits);
}

// d-30: a plain WAV played as the classifier's type, saved as the XT's own file of that type, which plays the same
void plainChecks(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& rom, const juce::File& plain,
                 const juce::File& work, TestChecks& check) {
    ProjectSaved r;
    std::string why;
    check(p.loadPatch(patch) && playing(p, plain), "the plain WAV should play");
    const auto encoded = PluginWaveEdits::encoded(p, kOsc2);
    const juce::File saved = savedWaveOf(p, patch, work.getChildFile("Plain.prj"), r, why);
    XtWaveFile own;
    check(encoded && encoded->type != 0 && readVSynthWave(saved, own) && own.encodeType == encoded->type,
          "a plain WAV played encoded should be saved as the XT's file of the type it plays, "
              + std::to_string(encoded ? encoded->type : -1) + ": " + saved.getFileName().toStdString() + " " + why);
    check(r.written == juce::StringArray(saved.getFileName()) && r.converted.isEmpty(),
          "the report should name it as written, not converted: " + r.written.joinIntoString(", ").toStdString());
    const std::vector<float> plainHeard = heard(rom, patch, plain);
    check(!plainHeard.empty() && heard(rom, r.patch) == plainHeard,
          "the saved project's patch should play as the plugin plays the patch with the plain WAV");
}

// d-29: a stereo float WAV, which the XT's loader refuses, converted to what the plugin plays, which the loader takes
void floatChecks(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& rom, const juce::File& floats,
                 const juce::File& work, TestChecks& check) {
    ProjectSaved r;
    std::string why;
    check(p.loadPatch(patch) && playing(p, floats), "the float WAV should play");
    const juce::File saved = savedWaveOf(p, patch, work.getChildFile("Float.prj"), r, why);
    const std::vector<uint8_t> bytes = fileBytesOf(saved).value_or(std::vector<uint8_t>());
    check(!bytes.empty() && xtFwImportWave(bytes, saved.getFileName().toStdString(), nullptr, &why),
          "a float WAV should be saved as a file the XT's loader takes: " + why);
    check(importedOf(saved) == importedOf(floats) && r.converted.contains(saved.getFileName()),
          "the converted file's samples should be the plugin's import of the float WAV's, the report saying so");
    const std::vector<float> floatHeard = heard(rom, patch, floats);
    check(!floatHeard.empty() && heard(rom, r.patch) == floatHeard,
          "the float WAV's project should play as the plugin plays the patch with the float WAV");
}

// A V-Synth wave played as its file copied as it is; with its loop moved, written with the loop the plugin plays
void soloChecks(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& solo, const juce::File& work,
                TestChecks& check) {
    ProjectSaved r;
    std::string why;
    check(p.loadPatch(patch) && playing(p, solo), "the SOLO wave should play");
    const juce::File asIs = savedWaveOf(p, patch, work.getChildFile("Solo.prj"), r, why);
    check(asIs.hasIdenticalContentTo(solo) && r.written.isEmpty(),
          "a V-Synth wave played as its file should be copied as it is: " + asIs.getFileName().toStdString() + why);
    setParam(p, Params::oscId(kOsc2, Params::kLoopStart), kLoopMoved);
    const juce::File moved = savedWaveOf(p, patch, work.getChildFile("SoloLoop.prj"), r, why);
    XtWaveFile own;
    check(readVSynthWave(moved, own) && own.loopStart == waveLoopFrame(kLoopMoved, kSoloFrames)
              && r.written.contains(moved.getFileName()),
          "a V-Synth wave with its loop moved should be written with the loop it plays: "
              + std::to_string(own.loopStart) + " " + why);
    // v730: its Original Key alone changed, written with it, and again at another slot for another key
    constexpr float kKey = 71.0f;
    check(p.loadPatch(patch) && playing(p, solo), "the SOLO wave should play again");
    setParam(p, Params::oscId(kOsc2, Params::kRootKey), kKey);
    const juce::File keyed = savedWaveOf(p, patch, work.getChildFile("SoloKey.prj"), r, why);
    check(readVSynthWave(keyed, own) && own.originalKey == static_cast<int>(kKey)
              && r.written.contains(keyed.getFileName()),
          "a V-Synth wave with its Original Key changed should be written with the key it plays: "
              + std::to_string(own.originalKey) + " " + why);
    setParam(p, Params::oscId(kOsc2, Params::kRootKey), kKey + 1.0f);
    check(savePatchInProject(p, p.getPatchName(), r.patch, &why) && encodesDone(p)
              && savedWave(r.patch, kOsc2) == slotOfFile(keyed).value_or(-1) + 1,
          "saved again with another Original Key, it should be written at the next slot: " + why);
}

// Two waves from outside in one save, each written at a slot of its own, in this project's folder
void twoChecks(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& plain, const juce::File& floats,
               const juce::File& work, TestChecks& check) {
    ProjectSaved r;
    std::string why;
    check(p.loadPatch(patch) && playing(p, floats, kOsc1) && playing(p, plain), "two outside waves should play");
    const juce::File first = savedWaveOf(p, patch, work.getChildFile("Both.prj"), r, why, kOsc1);
    const juce::File second = findWave(work.getChildFile("Both.prj").getChildFile("Wave"), savedWave(r.patch, kOsc2));
    XtWaveFile a, b;
    check(first != second && readVSynthWave(first, a) && readVSynthWave(second, b) && r.written.size() == 2,
          "two waves from outside should be written at two slots of the project's own: "
              + first.getFullPathName().toStdString() + ", " + second.getFullPathName().toStdString() + " " + why);
}

// The session's record of a wave it wrote: saved again unchanged, the wave's slot and no second file; with its loop
// moved, written again at the next slot
void againChecks(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& plain, const juce::File& work,
                 TestChecks& check) {
    ProjectSaved r;
    std::string why;
    check(p.loadPatch(patch) && playing(p, plain), "the plain WAV should play once more");
    // A plain WAV has no loop to set the OSC's: it plays where an earlier case left Loop Start, so this case sets its own
    setParam(p, Params::oscId(kOsc2, Params::kLoopStart), kLoopFirst);
    const juce::File first = savedWaveOf(p, patch, work.getChildFile("Again.prj"), r, why);
    const juce::File waves = first.getParentDirectory();
    const int held = fileCount(waves), slot = slotOfFile(first).value_or(-1);
    const juce::String name = p.getPatchName();
    check(savePatchInProject(p, name, r.patch, &why) && encodesDone(p) && fileCount(waves) == held
              && savedWave(r.patch, kOsc2) == slot,
          "saved again unchanged, a written wave should keep its slot with no second file: " + why);
    ProjectSaved other;
    const juce::File elsewhere = work.getChildFile("Elsewhere.prj");
    check(savedWaveOf(p, patch, elsewhere, other, why).isAChildOf(elsewhere),
          "saved unchanged into another project, it should be written there too: " + why);
    setParam(p, Params::oscId(kOsc2, Params::kLoopStart), kLoopMoved);
    const bool saved = savePatchInProject(p, name, r.patch, &why) && encodesDone(p);
    check(saved && fileCount(waves) == held + 1 && savedWave(r.patch, kOsc2) == slot + 1,
          "with its loop moved, it should be written again at the next slot: saved " + std::to_string(saved)
              + ", files " + std::to_string(fileCount(waves)) + " of " + std::to_string(held + 1) + ", slot "
              + std::to_string(savedWave(r.patch, kOsc2)) + " of " + std::to_string(slot + 1) + " " + why);
}

// A link from outside a project, on a processor with no patch: copied as it is (the XT's link, read by its own loader)
void linkChecks(const juce::File& patch, const juce::File& rom, const juce::File& work, TestChecks& check) {
    const juce::File link = findWave(patch.getParentDirectory().getSiblingFile("Wave"), savedWave(patch, kOsc1));
    VSynthEmuProcessor q;
    q.setRomFile(rom);
    check(link.hasFileExtension("w00") && playing(q, link), "the link test's link should play by itself");
    ProjectSaved r;
    std::string why;
    const juce::File saved = savedWaveOf(q, juce::File(), work.getChildFile("Link.prj"), r, why);
    check(saved.hasIdenticalContentTo(link) && r.written.isEmpty(),
          "a link from outside should be copied as it is: " + saved.getFileName().toStdString() + " " + why);
    // Its loop moved, still its link: a link goes as it is whatever the session plays of it ([gap]: its edits stay out)
    setParam(q, Params::oscId(kOsc2, Params::kLoopStart), kLoopMoved);
    const juce::File moved = savedWaveOf(q, juce::File(), work.getChildFile("LinkLoop.prj"), r, why);
    check(moved.hasIdenticalContentTo(link) && r.written.isEmpty(),
          "a link with its loop moved should still be copied as its link: " + moved.getFileName().toStdString() + why);
}
} // namespace

void projectSavePlayedChecks(VSynthEmuProcessor& p, const juce::File& patch, const juce::File& rom,
                             const juce::File& work, TestChecks& check) {
    const juce::File outside = work.getChildFile("Outside");
    check(outside.createDirectory(), "the outside folder should be made");
    const juce::File plain = writeTestWave(outside, 1), floats = outside.getChildFile("float.wav");
    check(writeStereoFloat(floats, plain), "the stereo float WAV should be written");
    plainChecks(p, patch, rom, plain, work, check);
    floatChecks(p, patch, rom, floats, work, check);
    soloChecks(p, patch, writeSoloWave(outside, "solo.wav", kSoloFrames), work, check);
    twoChecks(p, patch, plain, floats, work, check);
    againChecks(p, patch, plain, work, check);
    linkChecks(patch, rom, work, check);
}
