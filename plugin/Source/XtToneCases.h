#pragma once
// xt_tone's cases (XT_TONE_MAIN only): XtSynth's controls drawn at random, and the patch the firmware's getter answers them
// from.  Moved from XtToneCheck.cpp as they stood (v193), for its MSM mode (XtToneMsm.cpp) to share.
#include <cstdint>
#include <unordered_map>
#include "XtRng.h"
#include "XtSynth.h"

using OscC = XtSynth::OscControls;
using Ctl = XtSynth::Controls;


// XtToneCases.cpp
int drawTime(Rng& r);
int drawRate(Rng& r);
void drawOsc(Rng& r, OscC& o, bool extIn = false);
void drawCosm(Rng& r, Ctl::Cosm& c);
void drawMatrix(Rng& r, Ctl& c);
Ctl drawControls(Rng& r, int g, bool pcm, bool pcm2 = false, bool extIn = false);
std::unordered_map<int, int> patchOf(const Ctl& c);
// and the Multi Step Modulator's IDs, 0x48d…0x4ee (v193), beside patchOf's
std::unordered_map<int, int> withMsmIds(std::unordered_map<int, int> p, const XtMsmSettings& s);
// A zone case's splits on zone 1's controls (v195): `nz` zones over the keyboard
void drawSplits(Rng& r, int nz, int (&upper)[kXtZones]);
// Whether a band player's segments or records lie past its vpdt and the zeros after it (or before them): the firmware
// reads there what the check happened to lay in its memory, the port zeros (v731)
bool bandsPastVpdt(const XtMbPlayer& p);
// The same of a Vari off player's place in its wave's samples, `frames` of `channels` int16s (v731)
bool linearPastPad(const XtLinearPlayer& p, long frames, int channels);

// The zone case with the panel at `panel` (XtTonePanel.cpp, v682; a friend of XtSynth's): put gives the case's zones `zs`
// its own zone 1 (the knobs `ctl` and what setSample last had) and the panel's waves to setSample, and hands `zs` back
// for setZones; knobs, once XtSynth has taken them, are the panel's zone's own blocks on the case's common `ctl`.  The
// case puts the panel on each zone in turn only where no knob moves under its notes: a move draws zone 1's knobs anew, and
// with the panel elsewhere XtSynth's zone 1 is the set's, which nothing changes under a sounding note (only the panel's
// knobs do, as the plugin's parameters are the panel's zone's)
struct XtTonePanel {
    static std::shared_ptr<const XtSynth::Zones> put(XtSynth& syn, std::shared_ptr<XtSynth::Zones> zs, const Ctl& ctl,
                                                     int panel);
    static Ctl knobs(const XtSynth& syn, const Ctl& ctl);
    // The case's own wave for zone 1's OSC `osc`, setSample's as before v682: with the panel left on another zone by the
    // zone case before, the panel comes back to zone 1 first (that zone's knobs and waves into the set), so the wave is
    // zone 1's and no other zone's STEP count starts again
    static void caseSample(XtSynth& syn, std::shared_ptr<const XtEncoded> e, int osc, int number);
    // The case's knobs, and in a zone case its zones, taken now: with the panel on zone 1 the knobs first, as a patch's zones
    // come after its zone 1 (as before v682); with the panel on another zone the zones first, so the knobs are its zone's
    static void give(XtSynth& syn, const Ctl& ctl, bool zoneCase);
};
// What a live move of the panel holds as the case started (its OSCs' kinds and waves, the Octave Shift, the zones' splits)
void holdKeys(Ctl& n, const Ctl& ctl);
// A patch's tone alone, its Multi Step Modulator off: the whole tone's cases don't run the firmware's (the MSM mode does); and
// zone 1 on every key, as a patch case gives XtSynth no zones 2…16 (v195: the upper keys are a patch's controls now)
Ctl toneAlone(Ctl c);
// v361, check-pad-cc's reach, cases of their own: after the last case, a replay of the random cases with a live edit
// (g % 3 == 2) one in four, each on a generator of its own (the run's seed and the case's number) and the run's given
// back after, so no other case's draw moves. A replay has Time Trip Assign X on CC 91 and Y on the chart's 83
// (xtTonePadAssigns); where its pad then moves by those controllers, its messages go Y first and its live edit moves CC
// 91 alone, no panel moved (xtTonePadKeep: `n` kept as `ctl`), so a pad handler that didn't hear it has its finger
// elsewhere, or none, at the next message (padFields). Counted with the last section's; a replay of case g is said as
// case 100000 + g. The replays' state is the case loop's (its Report's): on once the cases are done; the run's seed,
// taken at the loop's first test; the next random case looked at; the run's generator, given back after
constexpr int kPadCc = 91, kPadAt = 4, kPadY = 83;   // kPadAt: CC 91's place in XtToneCheck's kCcNum
struct XtTonePads {
    bool seeded = false;
    bool on = false;
    uint32_t seed = 0;
    int next = 0;
    Rng saved {};
};
bool xtTonePadMore(XtTonePads& p, int& g, int end, int cases, Rng& r);   // the case loop's test: cases, then replays
int xtTonePadCaseNo(const XtTonePads& p, int g);
Ctl xtTonePadAssigns(const XtTonePads& p, Ctl c);
bool xtTonePadLive(const XtTonePads& p, const Ctl& c, bool byCc);
bool xtTonePadKeep(const XtTonePads& p, Ctl& n, const Ctl& ctl, bool byCc);

// xt_tone's MSM mode (XtToneMsm.cpp): `xt_tone <rom> msm [cases] [seed]`
bool xtToneMsmMode(int argc, char** argv);
int xtToneMsm(int argc, char** argv);
// xt_tone's modes, then `run`, the whole check (XtToneCheck.cpp): the MSM mode, or `xt_tone <rom> extin [cases] [seed]
// [inputs]`, the whole check with EXT IN drawn (v203), which the plain run doesn't draw, so its cases stay as they were
// (one generator serves the run, so a case drawn otherwise moves every one after it)
int xtToneMain(int argc, char** argv, int (*run)(int, char**, bool));
