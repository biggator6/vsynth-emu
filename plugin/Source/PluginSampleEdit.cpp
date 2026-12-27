// The XT's SAMPLE edits on an OSC's wave, each result a file of its own, the clipboard, and Undo (PluginSampleEdit.h,
// v727); the job itself is PluginSampleEditRun.cpp's
#include "PluginSampleEdit.h"
#include "PluginParamIds.h"
#include "PluginProcessor.h"
#include <memory>
#include <utility>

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

std::optional<PluginPlayedWave> PluginSampleEdit::playedOn(int osc) const {
    const auto view = processor_.waveView(osc);
    if (!processor_.hasFileLoaded(osc) || !view) return std::nullopt;
    return PluginWaveEdits::played(processor_, osc, view->frames);
}

// The OSC whose wave the edit changes: its own, but for Copy's, none, and Region's, the one it is to add to, or none
std::optional<int> PluginSampleEdit::ontoOf(int osc, const Edit& edit) {
    if (edit.function == XtWaveFunction::region) return edit.addTo;
    return keepsFile(edit.function) ? std::optional(osc) : std::nullopt;
}

bool PluginSampleEdit::begin(int osc, const Edit& edit) {
    const juce::File folder = processor_.sampling().folder();
    const auto wave = playedOn(osc);
    if (busy() || !wave || (readsClipboard(edit.function) && !hasClipboard())) return false;
    if (keepsFile(edit.function) && !folder.isDirectory()) return false;
    const auto job = std::make_shared<Job>();
    job->osc = osc;
    job->edit = edit;
    job->wave = *wave;
    job->clipboard = clipboard_;
    job->folder = folder;
    job->onto = ontoOf(osc, edit);
    if (job->onto && *job->onto != osc) job->other = playedOn(*job->onto);
    if (job->onto) {
        job->bwdMode = backwardMode(*job->onto);
        job->step.before = stateOf(*job->onto, job->onto == osc ? edit.at : Points {});
        job->step.zone = processor_.panelNumber();
    }
    busy_ = true;
    const auto work = [this, job](const std::atomic<bool>&) { return finish(*job); };
    PluginWaveEdits::onPool(processor_, said(osc, edit.function) + "...", work);
    return true;
}

// The job, on the pool: what it leaves handed to the message thread, whether it went or not
juce::String PluginSampleEdit::finish(Job& job) {
    const juce::String line = run(job);
    {
        const juce::ScopedLock lock(doneLock_);
        done_ = std::move(job);
    }
    triggerAsyncUpdate();
    return line;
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
           && processor_.panelNumber() == step.zone;
}

// An edit that went: the clipboard as it left it, and its file on its OSC; where that OSC's wave has changed since it
// began, the file is kept and nothing else
void PluginSampleEdit::handleAsyncUpdate() {
    std::optional<Job> done;
    {
        const juce::ScopedLock lock(doneLock_);
        std::swap(done, done_);
    }
    if (!done) return;
    busy_ = false;
    if (!done->went) return;
    if (fillsClipboard(done->edit.function)) {
        auto& left = done->edited.clipboard;
        clipboard_ = left ? std::make_shared<const std::vector<uint8_t>>(std::move(*left)) : nullptr;
    }
    if (done->onto && done->step.after != juce::File() && stands(*done->onto, done->step)) take(*done, *done->onto);
}

// The edit's file on OSC `osc`, its loops as rom.2 left them
void PluginSampleEdit::take(const Job& done, int osc) {
    const std::vector<uint8_t>& wave = waveMade(done);
    XtWaveFile read;
    if (!xtWaveRead(wave.data(), wave.size(), read)) return;
    const auto frames = static_cast<long>(read.frames);
    const auto percentOf = [this, osc, frames](const juce::String& id, int64_t frame) {
        const auto& prm = *processor_.apvts.getParameter(Params::oscId(osc, id));
        return waveLoopPercentFor(prm, static_cast<int>(frame), frames);
    };
    PluginWaveEdit loops;
    waveEditBackward(loops, done.bwdMode, static_cast<int>(read.bwdStart), static_cast<int>(read.bwdEnd));
    const Points at = osc == done.osc ? Points { frames, done.edited.from, done.edited.to, done.edited.current }
                                      : Points {};
    steps_[static_cast<size_t>(osc)].push_back(done.step);
    put(osc, { done.step.after, loops, percentOf(Params::kLoopStart, read.loopStart),
               percentOf(Params::kLoopEnd, read.loopEnd), at });
}

void PluginSampleEdit::put(int osc, const State& s) {
    {
        const juce::ScopedLock lock(processor_.bufferLock_);
        processor_.wave_[osc].edit = s.edit;
    }
    if (s.file == juce::File()) processor_.unloadWave(osc);   // as it was before Region gave it one
    else processor_.loadFile(s.file, osc, false);   // the OSC's own settings stay, and the edit just set
    processor_.set(Params::oscId(osc, Params::kLoopStart), s.loopStart);
    processor_.set(Params::oscId(osc, Params::kLoopEnd), s.loopEnd);
    points_[static_cast<size_t>(osc)] = s.at;
}

void PluginSampleEdit::aboutToEdit(int osc, const Points& at) {
    const State before = stateOf(osc, at);
    steps_[static_cast<size_t>(osc)].push_back({ before, before.file, processor_.panelNumber() });
}

bool PluginSampleEdit::canUndo(int osc) const {
    const auto& steps = steps_[static_cast<size_t>(osc)];
    if (steps.empty() || busy_.load() || !processor_.hasFileLoaded(osc)) return false;
    return steps.back().after == PluginWaveEdits::fileOf(processor_, osc)
           && steps.back().zone == processor_.panelNumber();
}

bool PluginSampleEdit::undo(int osc) {
    if (busy() || !canUndo(osc)) return false;
    auto& steps = steps_[static_cast<size_t>(osc)];
    const State before = steps.back().before;
    if (before.file != juce::File() && !before.file.existsAsFile()) {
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
