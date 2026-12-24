#pragma once
// A loaded wave's edits from the WAVE page (v479; research/NEXT_ISSUES.md item 6, the user's d-8: the session's copy
// first), the points as XtSynth plays them.  The forward loop is the OSC's Loop Start and End, a share of the wave's
// last frame (XtSynth::waveLoop), where a V-Synth wave's own loop lands as it loads; set from a frame here so that it
// gives that frame back.  The backward loop is the wave's own (the loop record's +0x10, +0xc and +0x19, XtEncoded's
// bwd), which an edit replaces and the session keeps.  HARDWARE_FIRMWARE.md {#wave-edit-read}: the XT keeps both loops
// in a wave's vplp, the shortest 16 samples.
#include "XtEncoded.h"
#include "XtFiles.h"
#include "XtFwEvents.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <functional>
#include <optional>

struct PluginWaveEdit {
    bool backward = false;                       // the backward loop is the session's own, not the wave's
    int bwdMode = 1, bwdStart = 0, bwdEnd = 0;   // its Loop Mode (0 One Shot, 1 One Way, 2 Alternate), region in frames
    // v480, Truncate's (d-8a): the frames kept of the file's wave as the XT holds it (44.1 kHz), both ends kept
    bool cut = false;
    long keepFrom = 0, keepTo = 0;
    // v481, the Encode screen's (d-9): its adds and deletes in order, at the Encode Depth they were made at; a change of
    // the depth drops them, as the XT's does ("the events that were modified manually will be discarded")
    std::vector<XtFwEventEdit> events;
    int eventsDepth = -1;
    // v657: how many of `events`, from the first, an encode has judged (those kept the XT took); the rest are new to
    // the next encode, whose verdict on them the status line says.  Not in the session's words: a restore's are new
    size_t eventsJudged = 0;
    // v730, the SAMPLE Information screen's Original Fine Tune in cents, in place of the wave's own; none keeps that
    std::optional<int> fine;
    bool operator==(const PluginWaveEdit&) const = default;
};

// The loop's shortest, in frames between its ends, as XtSynth::waveLoop holds it
constexpr int kWaveLoopShortest = 16;

// A loop end in frames from the OSC's Loop Start or End parameter's value (a percent), as XtSynth takes it: the
// share, read as xtControls does (÷ 100 in single precision), of the last frame, rounded
int waveLoopFrame(float percent, long frames);
// The same from the share itself, as the controls hold it (v703: a zone's, which has no parameter)
int waveLoopFrameOfShare(float share, long frames);
// The value of a Loop Start or End parameter that gives `frame` back through `p` (as the host's value round trips it)
// and waveLoopFrame: the nearest float that does.  Every frame of a wave up to 2^23 frames (190 s) has one; past that the
// shares a float holds near the wave's end are more than a frame apart, and it gives the nearest frame it can
float waveLoopPercentFor(const juce::RangedAudioParameter& p, int frame, long frames);

// The edit onto a wave just encoded, after its own (the encode job's): `own`, what a V-Synth wave says of itself, a
// plain wave's as made
void waveEditOnto(const PluginWaveEdit& edit, const XtWaveFile& own, XtEncoded& e);
// [MAN] p. 112: Original Fine Tune's range, -50 … +50 cents (v730)
inline constexpr int kWaveFineMost = 50;
// Truncate's cut, before the encode (v480; HARDWARE_FIRMWARE.md {#wave-truncate-read}): the channels as the XT imports
// them (xtSynthImport, 44.1 kHz), the kept frames of that, at 44.1 kHz and 16 bits, which the encode takes as they are;
// and what the XT does to a V-Synth wave's own then: its type LITE (vpsc byte 1, 0x894a2270), its events and their list
// gone (vpdt, vpno, 0x894a1530), its length the kept frames (vpsc +4)
void waveCutOnto(const PluginWaveEdit& edit, std::vector<std::vector<float>>& chans, double& rate, int& bits);
void waveCutOnto(const PluginWaveEdit& edit, XtWaveFile& own, int& ownType, long frames);
// Truncate's forward loop, its ends in frames of the wave before the cut, after it (0x893810f0, 0x89381336): moved with
// the kept frames from..to where it lies strictly inside them, else the whole wave; held to the wave
std::pair<long, long> waveLoopAfterCut(long start, long end, long from, long to);
// Whether an encode at `depth` puts an edit's event edits on the detection's markers: some, made at that depth
bool waveEventsStand(const PluginWaveEdit& edit, int depth);
// v657: no event edits, as the XT discards them with the encode (a cut, another Encode Depth)
void waveEventsDrop(PluginWaveEdit& edit);
// v657 (the user's word, 2026-12-04): what came of the edits an encode judged for the first time (those from
// `judged` on), short enough for the header's status line: one edit's own ("Event added at 1.250 s", "Event deleted
// at ...", or the XT's refusal), several counted ("3 event edits taken", "2 taken; Event Interval Too Narrow!"); an
// older edit refused now said as a refusal; empty where nothing new came of them
juce::String waveEventsSaid(const std::vector<XtFwEventEdit>& edits, const std::vector<int>& results, size_t judged);
// The backward loop of an edit set: its Loop Mode and region in frames; and its cut, the frames kept
void waveEditBackward(PluginWaveEdit& edit, int mode, int start, int end);
void waveEditCut(PluginWaveEdit& edit, long keepFrom, long keepTo);

// The WAVE page's events (v655): the wave's as it plays them, in frames, and the session's event edits it doesn't play
// yet: the frames added that it lacks and the deleted that it holds, the edits put on its events in order (an add then
// its delete is neither). An encode leaves the edits it took, which the wave then plays, so these wait on the next
// encode, which plays or refuses each; on LITE, which has no events, they wait for a type that has them
struct PluginEventsShown {
    std::vector<long> played, added, deleted;   // each in order
    bool lite = false;                          // v657: the wave plays as LITE, which has no events to edit
    // v690: the steps STEP and EVENT play, each from one bound to the next, in frames: the wave's vpno's events, its count
    // of them (XtEncoded::vpno, vpnoCount); none, or one, for a wave they play as RETRIGGER
    std::vector<long> steps;
};

// What the WAVE page edits of an OSC's wave, through the processor (its friend); the message thread's
class VSynthEmuProcessor;
struct PluginPlayedWave;
struct PluginWaveEdits {
    // The backward loop as the synth plays it: the session's edit, the wave's own, or none (the forward loop's)
    static PluginWaveEdit backward(const VSynthEmuProcessor& p, int osc);
    // The session's own edit of the wave, none if it keeps none
    static PluginWaveEdit edit(const VSynthEmuProcessor& p, int osc);
    // An edit of the backward loop (`edit`'s backward fields alone), kept in the session and given to the synth by the
    // wave's encode, which puts it on after the wave's own as a session's restore does (an encoded wave can't be copied:
    // its band player reads its own)
    static void setBackward(VSynthEmuProcessor& p, int osc, const PluginWaveEdit& edit);
    // v730: the wave's Original Fine Tune in cents as it plays, and the session's own, kept and played as setBackward's
    static int fine(const VSynthEmuProcessor& p, int osc);
    static void setFine(VSynthEmuProcessor& p, int osc, int cents);
    // Truncate (v480): frames `from` … `to` of the wave as it plays kept, false (nothing done) unless from < to inside
    // it, as the XT's refuses (0x894aa0f0); the backward loop the whole wave, its mode `bwdMode` (0x893810f0), the cut
    // kept in the session and the wave encoded again on it.  The forward loop is the OSC's parameters, the caller's
    // (waveLoopAfterCut).  `current` (v727): where Undo puts the page's Current back
    static bool truncate(VSynthEmuProcessor& p, int osc, long from, long to, int bwdMode,
                         std::optional<long> current = {});
    // Back to the wave as its file has it, as it loaded: no edit kept, a V-Synth wave's own settings on the parameters
    static void revert(VSynthEmuProcessor& p, int osc);
    // v481: an event added or deleted at a frame, at the OSC's Encode Depth, kept and the wave encoded again with it
    // (the XT's own routine runs it, and may refuse it: the encode then drops it and says why); and the wave's events
    // as it plays them, in frames, the start and the end among them
    static void editEvent(VSynthEmuProcessor& p, int osc, const XtFwEventEdit& edit);
    static std::vector<long> events(const VSynthEmuProcessor& p, int osc);
    // The OSC's encoded wave, the synth's last given, read under the lock (v699, out of events); none before one
    static std::shared_ptr<const XtEncoded> encoded(const VSynthEmuProcessor& p, int osc);
    // v699: the wave the OSC plays (none once unloaded), its frames and its events, to MIDI learn's span for its Start
    // Offset (PluginLearnSpans): wherever that wave changes (an encode, the zone panel, an unload)
    static void learnSpan(VSynthEmuProcessor& p, int osc);
    // v655 (the user's word, 2026-12-03): the events with the session's edits the wave doesn't play yet, in one read
    static PluginEventsShown shown(const VSynthEmuProcessor& p, int osc);
    // After an encode given `given` at `depth`: the session's edits as the XT took them (each one refused dropped), or
    // none where the depth moved off theirs; what came of them as the status line says it (waveEventsSaid, v657;
    // before it, the XT's message for the first refused), empty for nothing new
    static juce::String eventsDone(VSynthEmuProcessor& p, int osc, const PluginWaveEdit& given, int depth,
                                   const std::vector<int>& results);
    // v489 (d-8's file): the wave written to `to` as the XT writes one (xtFwWaveFile): its file put in the store by the
    // XT's loader, the session's Truncate and loops set on it by rom.2's own routines (the loops in frames of the wave
    // as it plays: the forward loop the OSC's Loop Start and End, the backward the session's or the wave's own, else the
    // forward's), then (v491) the encode the synth plays where the file's own isn't it (the type the session encoded it
    // as, at the OSC's Encode Depth, with the event edits) by rom.2's Encode EXECUTE; on the encode pool, the status
    // saying what came of it.  Refused with no file to save from
    static void save(VSynthEmuProcessor& p, int osc, const juce::File& to);
    // v703: waves the XT writes as save writes one, for a project's save (PluginProjectWaves.h): `job` on the encode
    // pool, the status line saying `status` first and what the job gives back after (nothing for a job stopped)
    static void onPool(VSynthEmuProcessor& p, const juce::String& status,
                       std::function<juce::String(const std::atomic<bool>& stop)> job);
    static juce::File fileOf(const VSynthEmuProcessor& p, int osc);   // the file it saves from, as the session keeps it
    // v703: what plays the panel's OSC `osc` (PluginPlayedWave.h), its loops in `frames`, the frames it plays
    static PluginPlayedWave played(const VSynthEmuProcessor& p, int osc, long frames);
    // v678: the file Save Wave… offers for a wave saved from `from`: a file at a slot (a project's wave) its folder's
    // next free slot, named for it with " edit", so it is the original's slot no more; any other " edit" beside it
    static juce::File offered(const juce::File& from);
    // v678, on the message thread (the processor's async update, which a save that went triggers): each OSC whose file
    // is still the one a save was taken from loads the saved file, which holds the session's edits, so the OSC plays
    // what was saved and a patch saved next names it
    static void loadSaved(VSynthEmuProcessor& p);
    // None kept, as a new wave comes (a file loaded, a patch's waves); and the session's words for them, both ways, by
    // the state's properties "waveEdit" and "waveEdit2" (a restore puts them back before it loads the waves)
    static void forget(VSynthEmuProcessor& p, int osc);
    static void toState(const VSynthEmuProcessor& p, juce::ValueTree& state);
    static void fromState(VSynthEmuProcessor& p, const juce::ValueTree& state);
};
// The session's words for it, both ways; none for no edit
juce::String waveEditText(const PluginWaveEdit& edit);
PluginWaveEdit waveEditFromText(const juce::String& text);
