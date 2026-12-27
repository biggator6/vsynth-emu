// XtSynth's Multi Step Modulator (v193): part 0's XtMsm on the tempo clock's ticks, the tone updates it asks for, the
// allocator's head that starts it again, its settings, and the terms a conversion pass reads.  Where each converter adds
// them is XtSynthKnobs.cpp's and XtSynthEnvKnobs.cpp's.  HARDWARE_FIRMWARE.md, "The Multi Step Modulator in XtSynth".
#include "XtSynth.h"
#include <cstring>

namespace {
// A note of part 0 on the allocator's list and not truncated (+0x2c).  One let go stays there until its tone is over
// (0x894dc270 leaves the list alone, 0x894d5040 frees it; v731)
bool listed(const XtVoice& v) {
    return v.active && !v.damping && v.zone < kXtZones;
}

// 0x894d5550(0): one whose key is down, its state word's bit 29
bool keyHeld(const XtVoice* voices, int n) {
    for (int i = 0; i < n; ++i)
        if (listed(voices[i]) && (voices[i].keyFlags & 1)) return true;
    return false;
}

// 0x894d55a0(0): any
bool sounding(const XtVoice* voices, int n) {
    for (int i = 0; i < n; ++i)
        if (listed(voices[i])) return true;
    return false;
}

// The envelopes' Releases, whose terms a key-off reads (0x894def60): COSM 1's two, COSM 2's two, the TVA's
constexpr int kReleases[] = {
    xtmsm::Cosm1 + xtmsm::CosmEnv1 + xtmsm::Release, xtmsm::Cosm1 + xtmsm::CosmEnv2 + xtmsm::Release,
    xtmsm::Cosm2 + xtmsm::CosmEnv1 + xtmsm::Release, xtmsm::Cosm2 + xtmsm::CosmEnv2 + xtmsm::Release,
    xtmsm::Tva + xtmsm::TvaEnv + xtmsm::Release,
};
}  // namespace

// Its tone update (0x894d96b0 → 0x894d72f0 → 0x894d50d0): every note of part 0, as a controller's update
bool XtSynth::msmHook() {
    msm.onUpdate = [](void* self) {
        XtSynth& s = *static_cast<XtSynth*>(self);
        for (Voice& v : s.voice)
            if (v.active && slotOf(v) == 0) s.newBlocks(v);
    };
    msm.updateTo = this;
    return true;
}

// The section's settings, part 0's: a patch (msmPatch) stops it and reads them (0x894d9950); an edit reads them without
// stopping it (0x894d9b20), unless the Master Switch went off
void XtSynth::msmSync() {
    const XtMsmSettings& settings = ctl.msm;   // the panel's, on any of a kit's patches (v733: xtSharedOn)
    if (msmPatchDue.exchange(false, std::memory_order_relaxed)) {
        msm.load(settings, 0);
        msmGiven = settings;
        return;
    }
    if (settings == msmGiven) return;
    msm.edit(settings, 0);
    msmGiven = settings;
}

// A ms of the tempo clock's ticks (arpMs): its timer, which the OS's tempo timer fires (0x8930eb00); then, when it fired,
// the tone task's flag 0x20 that it posts (0x894d4240), which the task takes first, ahead of the arpeggio's notes
// (0x894d4048).  Only a firing posts it: a clock left counted by a stop (no note sounding) waits for the next one.
void XtSynth::msmMs(int32_t ticks) {
    const int32_t counted = msm.pending;
    if (ticks != 0) msm.tick(ticks);
    if (msm.pending != counted) msm.clocks(sounding(voice, kVoices));
}

// The allocator's head (0x894d4b08), before it takes the note: by Key Sync, started, or stopped and started
void XtSynth::msmNoteOn(int slot) {
    msm.noteOn(slot, keyHeld(voice, kVoices));
}

// The terms a conversion pass reads, each as its converter asks: by the note's zone (0x894d96d0), PORTA-TIME of any zone
// (0x894d9750), each as a word; 0 for every part but the first.  A key-off's pass reads only the envelopes' Releases.
// True if one moved.
bool XtSynth::msmTerms(Voice& v, bool release) const {
    const int part = slotOf(v), zone = v.zone % kZones;
    if (release) {
        for (const int d : kReleases) v.msm[d] = (int16_t)msm.term(d, part, zone);
        return false;
    }
    int16_t next[kXtMsmDests];
    for (int d = 0; d < kXtMsmDests; ++d) next[d] = (int16_t)msm.term(d, part, zone);
    next[xtmsm::PortaTime] = (int16_t)msm.termAnyZone(xtmsm::PortaTime, part);
    const bool moved = std::memcmp(next, v.msm, sizeof next) != 0;
    std::memcpy(v.msm, next, sizeof next);
    return moved;
}
