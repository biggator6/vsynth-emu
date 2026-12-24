// A wave from outside a project taken into it by a save: see PluginProjectWaves.h (v703).
#include "PluginProjectWaves.h"
#include "PluginPatchFiles.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "PluginWaveEdit.h"
#include "XtProject.h"
#include "XtProjectEdit.h"
#include <algorithm>
#include <atomic>

using xtfile::fail;

namespace {
const juce::Identifier kWrittenKey { "projectWaves" };   // the session's: a line each, what made it, a tab, its file
const juce::String kLinkExtension = "w00", kGap = "\t", kPart = "|";
constexpr char kWrittenExtension[] = "wav";            // [FW] the XT's writer saves every user wave as a .wav (v610)
constexpr char kConvertedName[] = "converted.wav";     // a converted wave is loaded by the .wav loader
constexpr int kAnyNumber = 1;                          // a number for a name whose extension alone is wanted

// The slot `waves` holds `wave` at already, as a file of its name past the slot and its bytes; none if it holds none
// (v677, moved here from PluginProjectSave.cpp)
std::optional<int> slotHeld(const juce::File& waves, const juce::File& wave) {
    juce::Array<juce::File> files;
    if (waves.isDirectory())
        waves.findChildFiles(files, juce::File::findFiles | juce::File::ignoreHiddenFiles, false,
                             "* " + patchNameOfFile(wave) + wave.getFileExtension());
    const auto held = std::ranges::find_if(files, [&wave](const juce::File& f) {
        return slotOfFile(f).has_value() && f.hasIdenticalContentTo(wave);
    });
    return held == files.end() ? std::nullopt : slotOfFile(*held);
}

// The next free slot of `t`'s folder: past every file there and every slot a wave not yet written holds
int nextSlot(const ProjectWaveTaking& t) {
    return std::max(slotOfFile(nextSlotFile(t.waves, "", kWrittenExtension)).value_or(1), t.reserved + 1);
}

// A link, or a V-Synth wave the OSC plays as its file holds it: what goes as it is ([gap]: a link's session edits)
bool goesAsItIs(const PluginPlayedWave& w) {
    if (w.file.hasFileExtension(kLinkExtension)) return true;
    XtWaveFile own;
    return isVSynthWave(w.file) && readVSynthWave(w.file, own) && playedAsItsFile(w, own);
}

bool copyAsItIs(const juce::File& wave, ProjectWaveTaking& t, std::optional<int>& slot, std::string* why) {
    if (const auto held = slotHeld(t.waves, wave)) {
        slot = held;
        return true;
    }
    const int number = nextSlot(t);
    const std::string name = xtSlotFileName(number, patchNameOfFile(wave).toStdString(),
                                            wave.getFileExtension().toStdString());
    if (!t.waves.createDirectory() || !wave.copyFileTo(t.waves.getChildFile(juce::String::fromUTF8(name.c_str()))))
        return fail(why, "a wave won't copy into the project");
    ++t.report.waves;
    slot = number;
    return true;
}

// v730: a wave's Information in words, for madeOf
juce::String infoWords(const XtWaveInfo& i) {
    juce::StringArray words;
    for (const int v : { i.originalKey, i.headerCents, i.tempo, i.fwdMode, i.bwdMode }) words.add(juce::String(v));
    return words.joinIntoString(kPart);
}

// What made a written wave, as the session keeps it: the file and its time, and what the save set on it
juce::String madeOf(const PluginPlayedWave& w, const XtWaveEdits& e) {
    juce::StringArray parts { w.file.getFullPathName(), juce::String(w.file.getLastModificationTime().toMilliseconds()),
                              waveEditText(w.edit), infoWords(e.info.value_or(XtWaveInfo {})) };
    if (e.loops)
        for (const int64_t at : { e.loops->loopStart, e.loops->loopEnd, e.loops->bwdStart, e.loops->bwdEnd })
            parts.add(juce::String(at));
    if (e.encode) parts.add(juce::String(e.encode->type) + kPart + juce::String(e.encode->depth));
    return parts.joinIntoString(kPart);
}

// The slot of the file the session says `made` became in `waves`, while it is there; none if it says none
std::optional<int> writtenSlot(const VSynthEmuProcessor& p, const juce::File& waves, const juce::String& made) {
    const juce::StringArray lines = juce::StringArray::fromLines(p.apvts.state[kWrittenKey].toString());
    const auto line = std::ranges::find_if(lines, [&](const juce::String& l) {
        const juce::File file(l.fromFirstOccurrenceOf(kGap, false, false));
        return l.upToFirstOccurrenceOf(kGap, false, false) == made && file.getParentDirectory() == waves
               && file.existsAsFile();
    });
    if (line == lines.end()) return std::nullopt;
    return slotOfFile(juce::File(line->fromFirstOccurrenceOf(kGap, false, false)));
}

void keepWritten(VSynthEmuProcessor& p, const juce::String& made, const juce::File& to) {
    juce::StringArray lines = juce::StringArray::fromLines(p.apvts.state[kWrittenKey].toString());
    lines.removeEmptyStrings();
    lines.add(made + kGap + to.getFullPathName());
    p.apvts.state.setProperty(kWrittenKey, lines.joinIntoString("\n"), nullptr);
}
} // namespace

bool takeWave(VSynthEmuProcessor& p, const PluginPlayedWave& w, ProjectWaveTaking& t, std::optional<int>& slot,
              std::string* why) {
    if (!w.encoded) return fail(why, "a wave from outside is still encoding");
    if (goesAsItIs(w)) return copyAsItIs(w.file, t, slot, why);
    const XtWaveEdits edits = playedWaveEdits(w);
    const juce::String made = madeOf(w, edits);
    if (const auto done = writtenSlot(p, t.waves, made)) {
        slot = done;
        return true;
    }
    const std::string fileName = w.file.getFileName().toStdString();
    const int number = nextSlot(t);
    const std::string named = xtSavedFileName(number, xtImportedWaveName(fileName), kWrittenExtension);
    ProjectWaveWrite write { t.waves.getChildFile(juce::String::fromUTF8(named.c_str())),
                             fileBytesOf(w.file).value_or(std::vector<uint8_t>()),
                             xtImportedWaveFile(kAnyNumber, fileName).value_or(""), edits };
    if (write.loadedAs.empty() || !xtFwImportWave(write.wave, write.loadedAs, nullptr)) {   // d-29: the XT refuses it
        const auto pcm = playedPcmWav(w);
        if (!pcm) return fail(why, "the plugin plays nothing of a wave the XT can't load");
        write.wave = *pcm;
        write.loadedAs = kConvertedName;
        t.report.converted.add(write.to.getFileName());
    }
    if (!t.waves.createDirectory()) return fail(why, "the project's Wave folder can't be made");
    t.report.written.add(write.to.getFileName());
    ++t.report.waves;
    t.reserved = number;
    slot = number;
    keepWritten(p, made, write.to);
    t.writes.push_back(std::move(write));
    return true;
}

bool writeProjectWave(const ProjectWaveWrite& w, std::string* why) {
    std::vector<uint8_t> file;
    if (!xtFwWaveFile(w.wave, file, why, w.edits, w.loadedAs)) return false;
    return w.to.replaceWithData(file.data(), file.size()) || fail(why, "a wave can't be written");
}

void writeTakenWaves(VSynthEmuProcessor& p, std::vector<ProjectWaveWrite> writes) {
    if (writes.empty()) return;
    const juce::String count(static_cast<int>(writes.size()));
    PluginWaveEdits::onPool(p, "Project: the XT writing " + count + " waves...",
                            [todo = std::move(writes), count](const std::atomic<bool>& stop) {
                                for (const ProjectWaveWrite& w : todo) {
                                    std::string why;
                                    if (stop) return juce::String();
                                    if (!writeProjectWave(w, &why))
                                        return "Project: " + w.to.getFileName() + " not written: " + juce::String(why);
                                }
                                return "Project: the XT wrote " + count + " waves";
                            });
}
