// XtSynth's zones and the panel's controls: a key's zone, each zone's controls, and new controls to the sounding voices.
// Moved from XtSynth.cpp as they stood (v193); the waves' and the zones' hand-over too (v682).
#include "XtSynth.h"
#include <algorithm>
#include <iterator>

void XtSynth::setSample(std::shared_ptr<const XtEncoded> e, int osc, int number) {
    std::lock_guard<std::mutex> g(swapLock);
    retired[osc].reset();                           // freed here, not on the audio thread
    pending[osc] = std::move(e);
    pendingNumber[osc] = number;
    swapPending[osc] = true;
}

void XtSynth::setZones(std::shared_ptr<const Zones> z) {
    std::lock_guard<std::mutex> g(swapLock);
    retiredZones.reset();
    if (z && z->move)                               // a move's waves are the set's: a sample sent before it was the old panel's
        for (int k = 0; k < 2; ++k) {
            pending[k].reset();                     // freed here, not on the audio thread
            swapPending[k] = false;
        }
    pendingZones = std::move(z);
    zonesPending = true;
}

// v690: not the XT's (it has no such control): the editor's choice of the event the next note plays, the count a note
// takes and adds one to (0x894e4940), so STEP plays it modulo the wave's steps (waveEvents)
void XtSynth::setStepCount(int osc, int count) {
    if (osc < 0 || osc > 1) return;
    stepCount[panelZone][osc] = (uint16_t)std::clamp(count, 0, (int)UINT16_MAX);
}

void XtSynth::pickUpSample() {
    std::unique_lock<std::mutex> g(swapLock, std::try_to_lock);
    if (!g.owns_lock() || !(swapPending[0] || swapPending[1] || zonesPending)) return;
    previewPlayer.stop();   // v696: the PREVIEW's wave may be going: stopped before anything it reads is let go
    const bool move = zonesPending && pickUpZones();   // the zones first: a sample that comes with them is their panel's (v682)
    bool swapped = false;
    for (int k = 0; k < 2; ++k)
        if (swapPending[k]) {
            retired[k] = std::move(cur[k]);
            cur[k] = std::move(pending[k]);
            swapPending[k] = false;
            if (pendingNumber[k] < 0 || pendingNumber[k] != curNumber[k]) stepCount[panelZone][k] = 0;   // another wave (0x894e5ad4)
            curNumber[k] = pendingNumber[k];
            zoneNumber[panelZone][k] = pendingNumber[k];   // the zone's own, for when the panel leaves it
            swapped = true;
        }
    if (!move || swapped)                           // a move keeps them, but not with a wave changed under them
        for (Voice& v : voice) v.active = false;
}

// The zones' half of the hand-over; true for a move
bool XtSynth::pickUpZones() {
    const int was = panelZone;
    retiredZones = std::move(zones);
    zones = std::move(pendingZones);
    zonesPending = false;
    const bool move = zones && zones->move;
    panelZone = zones ? zones->panel : 0;
    taken = zones ? zones->gen : 0;
    if (move) movePanel();
    else if (panelZone != was)                      // the zone's own last Wave Numbers, which its next waves are told against
        for (int k = 0; k < 2; ++k) curNumber[k] = zoneNumber[panelZone][k];
    for (int z = 0; z < kAllZones; ++z)
        for (int k = 0; k < 2 && z != panelZone; ++k) {
            const int n = zones && z < kZones * parts() ? zones->set(z / kZones).number[z % kZones][k] : 0;
            if (!move && (n <= 0 || n != zoneNumber[z][k])) stepCount[z][k] = 0;   // a move's waves are the same
            zoneNumber[z][k] = n;
        }
    zonesFollow();
    for (int z = 0; z < kZones * parts(); ++z)
        if (z != panelZone) xtModBlock(zoneCtl[z].mod, modBlk[z]);
    if (move) {
        // v683: what setControls does for the panel, as a move comes before it (the processor holds the controls until the
        // synth has the move): the clock and the MSM, each the same for the same settings
        clockFollow();
        msmSync();
    }
    return move;
}

// A move (v682): the panel's waves and controls are the zone it went to, as the set holds them; what it left is the set's
// zone it left.  Every count, block and voice stays: nothing a note reads has changed, only where it is kept.
void XtSynth::movePanel() {
    const XtZoneSet& set = zones->set(panelZone / kZones);
    const int zone = panelZone % kZones;
    for (int k = 0; k < 2; ++k) {
        cur[k] = set.wave[zone][k];                 // the set holds the panel's old waves too, so none is freed here
        curNumber[k] = set.number[zone][k];
        zoneNumber[panelZone][k] = curNumber[k];
    }
    ctl = set.ctl[zone];
    // v683: the panel's MOD block too, none formed yet for a zone the synth never had off the panel
    xtModBlock(ctl.mod, modBlk[panelZone]);
}

int XtSynth::xtZoneOf(const int (&upper)[kZones], int key) {
    int top = 0;
    for (int z = 0; z < kZones; ++z) {
        top = z == kZones - 1 ? 127 : std::max(top, upper[z]);
        if (!(key > top)) return z;
    }
    return 0;
}

XtZoneKeys xtZoneKeys(const int (&upper)[kXtZones], int zone) {
    int top = -1, lo = 0;
    for (int z = 0; z <= zone && z < kXtZones; ++z) {
        lo = top + 1;
        top = z == kXtZones - 1 ? 127 : std::max(top, upper[z]);
    }
    return { lo, top };
}

// The system's: one of each for the whole tone generator, a kit's five patches too (v731), with the plugin's own Pitch
void xtSystemOn(XtControls& c, const XtControls& from) {
    c.pitchSemis = from.pitchSemis;
    c.clockSource = from.clockSource;
    std::copy(std::begin(from.assign), std::end(from.assign), c.assign);
    c.outGainTg = from.outGainTg;
    c.parallel = from.parallel;
}

void xtSharedOn(XtControls& c, const XtControls& from) {
    c.patchTempo = from.patchTempo;
    c.arp = from.arp;
    c.arpPattern = from.arpPattern;
    c.msm = from.msm;
}

// A zone's own blocks (IDs 0x293…0x3e6 and the COSMs': the tone block, the envelopes, the LFOs), the rest `common`'s: the
// patch's common (tuning, tempo, key assign, portamento, bend, the Matrix, the arpeggio and its pattern, the Multi Step
// Modulator, the upper keys) and the system's, which aren't a zone's.  Moved from zoneControls (v682), the arpeggio, its
// pattern, the MSM and the upper keys added, which XtSynth reads from ctl alone, so no note's sound moves by them.
XtControls xtZoneOnCommon(XtControls c, const XtControls& common) {
    xtSystemOn(c, common);
    xtSharedOn(c, common);
    c.patchCoarse = common.patchCoarse;
    c.patchFine = common.patchFine;
    c.scaleTune = common.scaleTune;
    std::copy(std::begin(common.scale), std::end(common.scale), c.scale);
    c.bendUp = common.bendUp;
    c.bendDown = common.bendDown;
    c.portamento = common.portamento;
    c.portaMode = common.portaMode;
    c.portaType = common.portaType;
    c.portaTime = common.portaTime;
    c.portaVeloSens = common.portaVeloSens;
    c.mono = common.mono;
    c.legato = common.legato;
    c.octave = common.octave;
    std::copy(std::begin(common.matrix), std::end(common.matrix), c.matrix);
    std::copy(std::begin(common.zoneUpper), std::end(common.zoneUpper), c.zoneUpper);
    return c;
}

// A zone with no patch's data is the XT's init zone, both OSC Switches off [FW 0x897a167c: IDs 0x2a4, 0x2d8 default 0], so
// silent (v195).  In a kit a zone goes on its own patch's common: the panel's, or its set's first controls (v731)
XtSynth::Controls XtSynth::zoneControls(int z) const {
    if (z == panelZone) return ctl;
    const int slot = z / kZones;
    Controls c = zones ? zones->set(slot).ctl[z % kZones] : ctl;
    if (!zones) c.on = c.osc2.on = false;
    if (slot == panelZone / kZones) return xtZoneOnCommon(c, ctl);
    c = xtZoneOnCommon(c, zones->set(slot).ctl[0]);
    xtSystemOn(c, ctl);
    return c;
}

void XtSynth::zonesFollow() {
    for (int z = 0; z < kZones * parts(); ++z)
        if (z != panelZone) zoneCtl[z] = zoneControls(z);
}

// New knob values reach a playing voice at the next update (mixBlock),
// through the voice update's smoothing, as on the XT.  Any change is an update of every note of the part (0x894d7760), whatever its zone,
// and each reads its own zone's settings again: a voice on another zone sees only what of zone 1's it reads, the patch's common.
// A kit's other parts are updated only by what is theirs too, the system's (v731); what its patches share is the first
// patch's, so an edit of it updates that part's notes and not the panel's (v733)
void XtSynth::setControls(const Controls& c) {
    const bool anyChanged = !(c == ctl);
    const int panelSlot = panelZone / kZones;
    bool sharedChanged = false, ownChanged = anyChanged;
    if (anyChanged && panelSlot > 0) {
        Controls was = ctl;
        xtSharedOn(was, c);
        sharedChanged = !(was == ctl);
        ownChanged = !(was == c);
    }
    // what each sounding zone had: a voice's update compares its own zone's settings
    bool sounding[kAllZones] = {};
    if (anyChanged)
        for (const Voice& v : voice)
            if (v.active && !sounding[v.zone]) { sounding[v.zone] = true; zoneWas[v.zone] = zc(v.zone); }
    ctl = c;
    clockFollow();
    if (!anyChanged) {
        msmSync();                                   // a patch the same as the controls before still stops it
        return;
    }
    zonesFollow();
    // the MOD's converter, the panel's: the other zones' are the patch's, formed when they came (pickUpSample).  What one type
    // leaves the next keeps, and the same settings give the same block
    xtModBlock(ctl.mod, modBlk[panelZone]);
    // the Multi Step Modulator's section (XtSynthMsm.cpp), then the knobs' update of every voice
    msmSync();
    const auto updated = [&](const Voice& v) {
        if (slotOf(v) == panelSlot) return ownChanged;
        return (sharedChanged && slotOf(v) == 0) || !(zc(v) == zoneWas[v.zone]);
    };
    for (Voice& v : voice)
        if (v.active && updated(v)) liveUpdate(v, zc(v), zoneWas[v.zone], anyChanged);
}
