// The XT's SAMPLE edits on an OSC's wave, each result a file of its own, and Undo (PluginSampleEdit.h, v727)
#include "PluginSampleEdit.h"
#include "PluginParamIds.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "XtFwWaveFile.h"
#include "XtProjectEdit.h"
#include <memory>
#include <utility>

namespace {
// The edits' names in rom.2's order [MAN pp. 116-117]
constexpr std::array<const char*, kXtWaveFunctions> kEditNames { "Cut", "Truncate", "Copy", "Clear", "Paste", "Insert",
                                                                 "Zero Insert", "LR-Mix", "Trim", "Normalize",
                                                                 "Reverse", "Region" };
const juce::String kEdited = " edit", kWav = "wav";
constexpr int kAnyNumber = 1;   // a number for a name whose extension alone is wanted
constexpr double kXtRate = 44100.0;   // [FW] the rate every wave of the XT's is held at (xtSynthImport)
constexpr char kConverted[] = "converted.wav";

// What the status line begins with: "OSC 1: Normalize"
juce::String sampleEditSaid(int osc, XtWaveFunction f) {
    return "OSC " + juce::String(osc + 1) + ": " + kEditNames[static_cast<size_t>(f)];
}

juce::String refusalSaid(XtWaveFunction f, XtWaveRefusal refused, const std::string& why) {
    if (refused == XtWaveRefusal::tooShort) return "too little of the wave would be left";
    if (refused == XtWaveRefusal::storeFull) return "the wave would be longer than the XT holds";
    if (refused != XtWaveRefusal::outOfRange) return juce::String(why);
    return f == XtWaveFunction::lrMix ? "the wave is mono already" : "the Edit region is empty";
}

// The wave as the OSC plays it, but for its encode, which an edit drops, by rom.2's loader and writer; from the audio
// the plugin plays where the XT's loader won't take the file (as a project's save, d-29), or would convert its rate: it
// leaves out the last frame or two of those the page shows, that the points are in
bool playedFile(const PluginPlayedWave& w, std::vector<uint8_t>& file, std::string* why) {
    XtWaveEdits edits = playedWaveEdits(w);
    edits.encode.reset();
    const std::string loadedAs = xtImportedWaveFile(kAnyNumber, w.file.getFileName().toStdString()).value_or("");
    const auto bytes = juce::exactlyEqual(w.rate, kXtRate) ? fileBytesOf(w.file) : std::nullopt;
    if (bytes && !loadedAs.empty() && xtFwWaveFile(*bytes, file, why, edits, loadedAs)) return true;
    const auto pcm = playedPcmWav(w);
    return pcm && xtFwWaveFile(*pcm, file, why, edits, kConverted);
}

// The next free slot of `folder` for an edit of `from`: its name with " edit", once however often it is edited
juce::File editedFile(const juce::File& folder, const juce::File& from) {
    const juce::String name = patchNameOfFile(from);
    return nextSlotFile(folder, name.endsWith(kEdited) ? name : name + kEdited, kWav);
}
} // namespace

PluginSampleEdit::State PluginSampleEdit::stateOf(int osc, const Points& at) const {
    const float start = processor_.raw(Params::oscId(osc, Params::kLoopStart));
    const float end = processor_.raw(Params::oscId(osc, Params::kLoopEnd));
    return { PluginWaveEdits::fileOf(processor_, osc), PluginWaveEdits::edit(processor_, osc), start, end, at };
}

// The backward loop's Loop Mode after an edit: its own, else the forward's, as Truncate's
int PluginSampleEdit::backwardMode(int osc) const {
    const PluginWaveEdit own = PluginWaveEdits::backward(processor_, osc);
    return own.backward ? own.bwdMode : juce::roundToInt(processor_.raw(Params::oscId(osc, Params::kLoopMode)));
}

bool PluginSampleEdit::begin(int osc, const Edit& edit) {
    const juce::File folder = processor_.sampling().folder();
    const auto view = processor_.waveView(osc);
    if (busy() || !processor_.hasFileLoaded(osc) || !view || !folder.isDirectory()) return false;
    const auto job = std::make_shared<Job>();
    job->osc = osc;
    job->edit = edit;
    job->wave = PluginWaveEdits::played(processor_, osc, view->frames);
    job->folder = folder;
    job->bwdMode = backwardMode(osc);
    job->step.before = stateOf(osc, edit.at);
    job->step.zone = processor_.panelZone();
    busy_ = true;
    const auto work = [this, job](const std::atomic<bool>&) { return finish(*job); };
    PluginWaveEdits::onPool(processor_, sampleEditSaid(osc, edit.function) + "...", work);
    return true;
}

// The job, on the pool: what it leaves handed to the message thread, whether it went or not
juce::String PluginSampleEdit::finish(Job& job) {
    const juce::String said = run(job);
    {
        const juce::ScopedLock lock(doneLock_);
        done_ = std::move(job);
    }
    triggerAsyncUpdate();
    return said;
}

juce::String PluginSampleEdit::run(Job& job) {
    const juce::String who = sampleEditSaid(job.osc, job.edit.function) + ": ";
    std::string why = "the wave won't load";
    std::vector<uint8_t> wave;
    if (!playedFile(job.wave, wave, &why)) return who + juce::String(why);
    const Points& at = job.edit.at;
    const XtWaveEditOp op { job.edit.function, at.from, at.to, at.current.value_or(0), job.edit.value };
    XtWaveEditFiles files;
    files.wave = &wave;
    if (!xtFwWaveEdit(files, op, job.edited, &why)) return who + refusalSaid(op.function, job.edited.refused, why);
    const juce::File to = editedFile(job.folder, job.wave.file);
    if (!to.replaceWithData(job.edited.wave.data(), job.edited.wave.size()))
        return who + "couldn't write in " + job.folder.getFullPathName();
    job.step.after = to;
    return who + "kept as " + to.getFileName();
}

bool PluginSampleEdit::busy() {
    handleUpdateNowIfNeeded();   // one that has ended since: on its OSC now, not a message later
    return busy_.load();
}

// Whether the OSC's wave, its session's edits and the panel's zone are what they were as `step` was begun; the event
// edits aside, which an edit drops and an encode under way may have judged since
bool PluginSampleEdit::stands(int osc, const Step& step) const {
    PluginWaveEdit was = step.before.edit;
    PluginWaveEdit now = PluginWaveEdits::edit(processor_, osc);
    waveEventsDrop(was);
    waveEventsDrop(now);
    return now == was && PluginWaveEdits::fileOf(processor_, osc) == step.before.file
           && processor_.panelZone() == step.zone;
}

// An edit that went: its file on the OSC with the loops rom.2 left; where the OSC's wave has changed since it began, the
// file is kept and nothing else
void PluginSampleEdit::handleAsyncUpdate() {
    std::optional<Job> done;
    {
        const juce::ScopedLock lock(doneLock_);
        std::swap(done, done_);
    }
    if (!done) return;
    busy_ = false;
    const int osc = done->osc;
    const XtWaveEdited& edited = done->edited;
    XtWaveFile read;
    if (done->step.after == juce::File() || !stands(osc, done->step)
        || !xtWaveRead(edited.wave.data(), edited.wave.size(), read))
        return;
    const auto frames = static_cast<long>(read.frames);
    const auto percentOf = [this, osc, frames](const juce::String& id, int64_t frame) {
        const auto& prm = *processor_.apvts.getParameter(Params::oscId(osc, id));
        return waveLoopPercentFor(prm, static_cast<int>(frame), frames);
    };
    State made;
    made.file = done->step.after;
    waveEditBackward(made.edit, done->bwdMode, static_cast<int>(read.bwdStart), static_cast<int>(read.bwdEnd));
    made.loopStart = percentOf(Params::kLoopStart, read.loopStart);
    made.loopEnd = percentOf(Params::kLoopEnd, read.loopEnd);
    made.at = { frames, edited.from, edited.to, edited.current };
    steps_[static_cast<size_t>(osc)].push_back(done->step);
    put(osc, made);
}

void PluginSampleEdit::put(int osc, const State& s) {
    {
        const juce::ScopedLock lock(processor_.bufferLock_);
        processor_.wave_[osc].edit = s.edit;
    }
    processor_.loadFile(s.file, osc, false);   // the OSC's own settings stay, and the edit just set
    processor_.set(Params::oscId(osc, Params::kLoopStart), s.loopStart);
    processor_.set(Params::oscId(osc, Params::kLoopEnd), s.loopEnd);
    points_[static_cast<size_t>(osc)] = s.at;
}

void PluginSampleEdit::aboutToEdit(int osc, const Points& at) {
    const State before = stateOf(osc, at);
    steps_[static_cast<size_t>(osc)].push_back({ before, before.file, processor_.panelZone() });
}

bool PluginSampleEdit::canUndo(int osc) const {
    const auto& steps = steps_[static_cast<size_t>(osc)];
    if (steps.empty() || busy_.load() || !processor_.hasFileLoaded(osc)) return false;
    return steps.back().after == PluginWaveEdits::fileOf(processor_, osc)
           && steps.back().zone == processor_.panelZone();
}

bool PluginSampleEdit::undo(int osc) {
    if (busy() || !canUndo(osc)) return false;
    auto& steps = steps_[static_cast<size_t>(osc)];
    const State before = steps.back().before;
    if (!before.file.existsAsFile()) {
        processor_.setStatus("OSC " + juce::String(osc + 1) + ": Undo: " + before.file.getFileName() + " has gone");
        return false;
    }
    steps.pop_back();
    put(osc, before);
    return true;
}

std::optional<PluginSampleEdit::Points> PluginSampleEdit::takePoints(int osc, long frames) {
    auto& left = points_[static_cast<size_t>(osc)];
    if (!left || left->frames != frames) return std::nullopt;
    return std::exchange(left, std::nullopt);
}
