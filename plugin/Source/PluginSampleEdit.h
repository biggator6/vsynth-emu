#pragma once
// The XT's SAMPLE edits on an OSC's wave, from the WAVE page (v727; research/VSYNTH_FEATURES_PLAN.md step 2, item 2):
// the wave as the OSC plays it, the session's Truncate and loops in it, given to rom.2's EXECUTE (xtFwWaveEdit) on the
// encode pool, and what it leaves written into the samples folder as a file of its own (d-32), which the OSC then plays.
// The file it was made from is never written over, nor an edit's deleted.  As on the XT the edited wave is LITE until
// it is encoded, its backward loop the whole wave and its forward loop moved with the edit; the OSC's other settings
// stay.  Undo (the XT's screen keeps one step) goes back an edit at a time, a Truncate among them, to the file, the
// session's edits, the loop and the Edit region as they were; its steps are this window's, not the session's.
// v728 (item 3), the clipboard: what Cut, Copy and Clear take, for Paste and Insert on either OSC in any zone, not kept
// in the session; and Region, to a file of its own or to the end of the other OSC's wave.
// Message thread, but for the job (PluginSampleEditRun.cpp).  HARDWARE_FIRMWARE.md {#sample-edit-page}.
#include "PluginPlayedWave.h"
#include "XtFwWaveEdit.h"
#include <juce_events/juce_events.h>
#include <array>
#include <atomic>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class VSynthEmuProcessor;

class PluginSampleEdit final : private juce::AsyncUpdater {
public:
    // The XT's Edit Start, Edit End and Current, in frames of a wave of `frames`; Current as it is where none is given
    struct Points {
        long frames = 0, from = 0, to = 0;
        std::optional<long> current;
    };
    struct Edit {
        XtWaveFunction function = XtWaveFunction::normalize;
        Points at;
        int value = 0;              // Normalize's percent, Trim's and Zero Insert's frames
        std::optional<int> addTo;   // Region's: the OSC whose wave it is put at the end of; none, a file no OSC plays
    };
    explicit PluginSampleEdit(VSynthEmuProcessor& p) : processor_(p) {}
    ~PluginSampleEdit() override { cancelPendingUpdate(); }

    // The edit made on OSC `osc`'s wave; false, nothing begun, with no wave, no folder to keep it in where it keeps a
    // file, nothing in the clipboard it reads, or one under way
    bool begin(int osc, const Edit& edit);
    bool busy();   // one under way; one that has ended is taken onto its OSC first
    bool hasClipboard() const { return clipboard_ != nullptr; }
    static bool readsClipboard(XtWaveFunction f);
    static bool keepsFile(XtWaveFunction f);   // all but Copy
    // An edit of the session's own (Truncate) about to be made: Undo's step back from it
    void aboutToEdit(int osc, const Points& at);
    bool canUndo(int osc) const;   // the last step is of the wave the OSC plays now
    bool undo(int osc);
    // The points an edit or an Undo left for a wave of `frames`, given once: the WAVE page's
    std::optional<Points> takePoints(int osc, long frames);

private:
    using File = std::shared_ptr<const std::vector<uint8_t>>;
    // An OSC's wave as Undo puts it back; no file, none
    struct State {
        juce::File file;
        PluginWaveEdit edit;
        float loopStart = 0.0f, loopEnd = 0.0f;   // the parameters' values
        Points at;
    };
    struct Step {
        State before;
        juce::File after;   // the file the OSC plays once edited: Undo is for that
        int zone = 0;       // and the zone it is in
    };
    // What the job is given, and what it leaves for the message thread: `went`, `step.after` and `edited`
    struct Job {
        int osc = 0, bwdMode = 1;
        std::optional<int> onto;                 // the OSC whose wave the edit changes, `step` and `bwdMode` its own
        Edit edit;
        PluginPlayedWave wave;
        std::optional<PluginPlayedWave> other;   // what Region is added to
        File clipboard;
        juce::File folder;
        Step step;
        bool went = false;
        XtWaveEdited edited;
    };
    VSynthEmuProcessor& processor_;
    File clipboard_;                                         // as a wave's file; none, empty
    std::array<std::vector<Step>, 2> steps_;                 // each OSC's
    std::array<std::optional<Points>, 2> points_;            // left for the page
    std::atomic<bool> busy_ { false };
    juce::CriticalSection doneLock_;
    std::optional<Job> done_;                                // under it

    State stateOf(int osc, const Points& at) const;
    int backwardMode(int osc) const;
    std::optional<PluginPlayedWave> playedOn(int osc) const;
    static std::optional<int> ontoOf(int osc, const Edit& edit);
    static bool fillsClipboard(XtWaveFunction f);
    static juce::String said(int osc, XtWaveFunction f);     // what the status line begins with: "OSC 1: Normalize"
    bool stands(int osc, const Step& step) const;
    juce::String finish(Job& job);                           // on the pool: what the status line says
    static juce::String run(Job& job);
    static const std::vector<uint8_t>& waveMade(const Job& job);
    void take(const Job& done, int osc);
    void put(int osc, const State& s);                       // the OSC on that wave
    void handleAsyncUpdate() override;
};
