// XtSynth's part's note-on: a new voice, a legato, or the voices truncated first.  Moved from XtSynth.cpp as it stood (v193).
// Its note-off, the keys' release and their state too, and each by its part in a Rhythm Kit (v731)
#include "XtSynth.h"
#include <algorithm>
#include <cmath>
#include <iterator>

std::optional<int> xtKitSlot(int key) {
    constexpr int kFirst = 36, kLast = 96, kOctave = 12;   // [FW 0x897a0f58]: C2…B2 and on, the last slot's with C7 too
    if (key < kFirst || key > kLast) return std::nullopt;
    return std::min((key - kFirst) / kOctave, kXtKitSlots - 1);
}


// The part's note-on (0x894dbcb0): the key state moves on (0x894d6330),
// the key takes the Octave Shift (and the system's Transpose, 0 here).
// POLY: a new voice.  MONO with a key already held and Legato on: the
// sounding voice takes the note (0x894d4e00).  MONO otherwise: the part's
// voices are truncated (0x894d4a80) and a new one starts, on the key's zone.  A legato note keeps the
// sounding voices' zones (0x894d4e00 takes no zone).  The allocator's head (0x894d4af0) starts the Multi Step Modulator
// again by its Key Sync, after MONO's truncation and before the voice is taken; a legato doesn't reach it.
// In a kit the key as played picks the part (0x894d6c80), and all of this is that part's alone; a key of no part only joins
// the channel's held keys.
void XtSynth::tgNoteOn(int note, float velocity) {
    pickUpSample();
    const int vel = (int)std::lround(std::clamp(velocity, 0.0f, 1.0f) * 127.0f);
    lastVel = vel;
    const bool kit = parts() > 1;
    // the key on the channel (0x894d5ef0), whose held keys every part has
    const auto keyDown = [this, note] {
        keyCounts.press(note);
        for (XtKeyState& k : keys) k.press(note);
    };
    if (kit) keyDown();
    const std::optional<int> part = kit ? xtKitSlot(note) : 0;
    if (!part) return;
    const int slot = *part, key = shiftKey(slot, note);
    const Controls& P = common(slot);
    const int zone = slot * kZones + xtZoneOf(P.zoneUpper, key);
    if (!canPlay(zone)) return;
    if (!kit) keyDown();
    keys[slot].noteOn(note, (int32_t)std::floor((double)hostFrames * 1000.0 / hostRate));
    if (P.mono) {
        if (keys[slot].prevMonoHeld && P.legato) { legatoNote(slot, key, vel); return; }
        for (Voice& v : voice) if (v.active && slotOf(v) == slot) truncate(v);
    }
    msmNoteOn(slot);
    startVoice(note, key, vel, zone);
    for (Voice& v : voice) xtCosmWordsRelease(v);   // the COSMs' input words its pass held (matrixNoteOn)
}

int XtSynth::shiftKey(int slot, int key) const {
    return std::clamp(key + 12 * common(slot).octave, 0, 127);
}

// A sounding voice takes a note (0x894dc1e0 for each voice of the part not
// truncated; a released tail too, whose key is then down again and releases once more, v731): the per-note
// setup again (0x894e4c30: the key, velocity, a new random offset; portamento from the previous MONO key), then the voice
// takes the new settings without a restart (0x894db8a0): the envelopes and
// the LFO update, the pitch ramp takes the note's portamento settings and,
// when the key-follow key changed, glides again (0x894f2600).
void XtSynth::legatoNote(int slot, int key, int vel) {
    for (Voice& v : voice) {
        if (!v.active || v.damping || slotOf(v) != slot) continue;
        const Controls& Z = zc(v);                     // its own zone's
        v.note = key;
        v.raw = keys[slot].cur;
        v.press = keyCounts.on[v.raw & 127];
        v.srcKey = shiftKey(slot, keys[slot].prevMono);
        v.vel = vel;
        v.keyFlags = 7;
        matrixUpdate(v);                               // for the pad, which moves its source with no update of its own
        v.rnd = pitchRandom.next(xtRandomPitchDepth(Z.randomPitch));
        v.osc2.rnd = pitchRandom.next(xtRandomPitchDepth(Z.osc2.randomPitch));
        v.velGain = xtVelGain(v.vel, Z.ampVelSens, Z.ampVelCurve);
        tvaNewBlock(v);
        if (Z.on) v.blockTempo = tempoNow();
        v.env.update(envParams(v));
        if (v.on) oscEnvs(v, v, Z, false);
        if (v.osc2.on) oscEnvs(v, v.osc2, Z.osc2, false);
        oscBeat(v, Z);
        oscBeat(v.osc2, Z.osc2);
        v.mod.setBlock(modBlk[v.zone]);
        for (int k = 0; k < 2; ++k) {
            if (!v.cs[k].on) continue;
            cosmNewBlock(v, k);                        // as in setControls, before the envelopes' update
            v.cs[k].envA.update(cosmEnvParams(v, k, Z.cosm[k].envA));
            v.cs[k].envB.update(cosmEnvParams(v, k, Z.cosm[k].envB));
        }
        lfoUpdates(v);
        if (v.on) oscFollows(v, v, Z, true, true);
        if (v.osc2.on) oscFollows(v, v.osc2, Z.osc2, true, true);
    }
}

// The part's note-off (0x894dbea0): the key state (0x894d63c0); a MONO part
// whose sounding key was released while others are held takes the highest
// of them (Legato on or off).  Then the keys' release for the notes on that key (0x894d4e60), the
// truncated too, whose envelopes let go under the fade.  In a kit every part has
// the note-off, whatever its octave: the held keys are the channel's, so a MONO part can fall back on another part's key,
// and with the channel's last velocity (its +8, 0x894d5ef0), another part's too
void XtSynth::tgNoteOff(int note, float velocity) {
    if (keyCounts.release(note))
        for (XtKeyState& k : keys) k.release(note);
    for (int slot = 0; slot < parts(); ++slot) {
        const int r = keys[slot].noteOff(note);
        if (r < 0 || !common(slot).mono) continue;
        legatoNote(slot, shiftKey(slot, r), lastVel);
    }
    lastRelease = (int)std::lround(std::clamp(velocity, 0.0f, 1.0f) * 127.0f);
    for (Voice& v : voice)
        if (v.active && v.raw == note && keyCounts.reaches(note, v.press)) keyRelease(v, lastRelease);
    keyCounts.settle(note);
}

// A key let go (0x894d58b0).  Hold, down now, keeps the note; so does Sostenuto if this key
// was held when it went down.  The release velocity is latched here, for whenever the note stops.
void XtSynth::keyRelease(Voice& v, int velocity) {
    if (!(v.keyFlags & 1)) return;
    if (hold < 64) v.keyFlags &= ~2;
    const uint16_t bit = (uint16_t)(1u << (v.raw & 15));
    if (!(sost >= 64 && (sostKeys[(v.raw & 127) >> 4] & bit))) v.keyFlags &= ~4;
    v.keyFlags &= ~1;
    v.relHeld = velocity;
    if (!(v.keyFlags & 7)) voiceOff(v);
}

// What the mode messages do to the key state (0x894d6040, 0x894d6f80): no key is held.
void XtSynth::keysCleared() {
    keyCounts = {};
    for (XtKeyState& k : keys) {
        std::fill(std::begin(k.held), std::end(k.held), (uint16_t)0);
        k.lastMonoHeld = k.prevMonoHeld = k.lastPolyHeld = k.prevPolyHeld = false;
    }
}
