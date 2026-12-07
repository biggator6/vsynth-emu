// Polyphonic XT-firmware playback — see XtSynth.h.
#include "XtSynth.h"
#include "XtFirmware.h"
#include "XtSoloEncoder.h"
#include "XtFloat.h"

#include <algorithm>
#include <cmath>
#include <cstring>

// xtSynthImport, the XT's import of a wave to 44.1 kHz, is in XtSynthImport.cpp (v480)
// xtSynthSetRom and xtSynthRomReady are in XtSynthRom.cpp (v173)

std::shared_ptr<XtEncoded> xtSynthEncode(const std::vector<std::vector<float>>& channels, double sampleRate,
                                         int type, int depth, std::string* err, int bits, const std::vector<int32_t>* events,
                                         const std::vector<uint8_t>* stored) {
    auto fail = [&](const char* m) -> std::shared_ptr<XtEncoded> { if (err) *err = m; return nullptr; };
    if (!xtSynthRomReady()) return fail("no firmware image (rom.2) loaded");
    if (channels.empty() || channels[0].size() < 64) return fail("sample too short");
    if (type != 0 && type != 1 && type != 3 && type != 5) return fail("unknown encode type");
    const int ch = channels.size() >= 2 ? 2 : 1;
    const int irate = (int)std::lround(sampleRate);
    std::vector<int16_t> pcm = xtSynthImport(channels, sampleRate, bits);   // interleaved, at 44.1 kHz
    const int64_t frames = (int64_t)(pcm.size() / (size_t)ch);   // v493: frames·16 passes 2^31 past 50.7 minutes

    auto E = std::make_shared<XtEncoded>();
    E->type = type;
    E->frames = frames;
    // A SOLO wave's own events as the markers the detection would leave (in samples, the first 0, the last the end), when they fit
    // this audio: a V-Trainer wave's can fall between samples, which the markers can't hold (they're taken down to one)
    std::vector<uint32_t> marks;
    if (events && events->size() >= 2 && irate == 44100 && events->front() == 0 && (long)events->back() == frames * 16)
        for (int32_t e : *events) marks.push_back(marks.empty() || (uint32_t)(e / 16) > marks.back() ? (uint32_t)(e / 16) : marks.back());
    const bool own = !marks.empty();
    // A wave's own vpdt, played as it is when its events fit this audio: from 0 to the end (frames·16), never back (two at the end are the
    // XT's own, on 18 of the image's waves), in the type's layout (a SOLO event every 10 or 16 halfwords from 8, a band one every 0x2e or
    // 0x58 from 14; its position a word on).  A SOLO wave's may fall between samples (V-Trainer 1.00's, VP9SAMnoise1's) and its records must
    // reach its last event, or stop short of it with the terminator past it, as the player walks them (xtSoloReadVpdt; preset 270's stop
    // 18/16 short).  A band wave's must be on whole samples: no band wave there is has one between them, so the band player's way with one
    // isn't checked.  Every V-Synth wave there is plays as it is (HARDWARE_FIRMWARE.md, v158–v160)
    bool fits = false;
    if (stored && irate == 44100 && type != 0 && stored->size() >= 64) {
        const auto r32 = [&](size_t o) { uint32_t x = 0; if (o + 4 <= stored->size()) std::memcpy(&x, stored->data() + o, 4); return x; };
        const uint32_t nev = r32(8) >> 16, st = type == 1 ? (ch == 2 ? 16 : 10) : (ch == 2 ? 0x58 : 0x2e), first = type == 1 ? 8 : 14;
        fits = nev >= 2 && nev < 4096 && (st * (nev - 1) + first) * 2 + 8 <= stored->size() && r32(first * 2 + 4) == 0
            && (int64_t)r32((st * (nev - 1) + first) * 2 + 4) == frames * 16;
        for (uint32_t e = 1; fits && e < nev; ++e) fits = r32((st * e + first) * 2 + 4) >= r32((st * (e - 1) + first) * 2 + 4);
        for (uint32_t e = 0; fits && type != 1 && e < nev; ++e) fits = r32((st * e + first) * 2 + 4) % 16 == 0;
    }
    if (type == 0 || type == 1) {
        // LITE (0) is the samples alone, as the XT keeps them: no analysis, so nothing to encode.
        // A stereo SOLO wave has the encoder's stereo mode, one list of records from both
        // channels (0x8951e120(3)); the player reads both through it (0x8950d1f0).
        XtSoloPlan& P = E->solo;
        P.in.resize((size_t)frames);
        if (ch == 2) P.inR.resize((size_t)frames);
        for (long i = 0; i < frames; ++i) {
            P.in[(size_t)i] = (float)pcm[(size_t)(i * ch)] / 32768.0f;
            if (ch == 2) P.inR[(size_t)i] = (float)pcm[(size_t)(2 * i + 1)] / 32768.0f;
        }
        E->channels = ch;
        if (type == 0) return E;
        // The attacks first: the XT's detection at the Encode Depth (as a band wave's), or the wave's own events.  With any, the XT's
        // own SOLO encode (0x89515e28) in the interpreter splits the records at them, and its vpdt gives the records, the events and
        // the segments.  With none, the port: the same records as the firmware's, laid out with no event between the start and the end.
        std::vector<XtRecord> recs;
        std::vector<uint8_t> vp;
        if (fits && xtSoloReadVpdt(*stored, ch, recs, P) && P.evPos.size() >= 2 && (long)P.evPos.back() == frames * 16) { vp = *stored; E->stored = true; }
        else { recs.clear(); P.evPos.clear(); P.evKind.clear(); P.evSeg.clear(); P.evRec.clear(); P.evRecStart.clear(); P.segPos.clear(); P.segRec.clear(); P.segFirst.clear(); }
        const bool xt = E->stored || ((own ? marks.size() > 2 : depth >= 0)
            && xtFwEncodeSolo(pcm.data(), frames, ch, depth, vp, nullptr, true, own ? &marks : nullptr) && xtSoloReadVpdt(vp, ch, recs, P) && P.evPos.size() > 2);
        if (!xt) {
            recs = xtSoloEncode(pcm.data(), (int)frames, ch);
            if (recs.size() < 2) return fail("SOLO encoder found no records");
            uint8_t ev[4][kXtFwSoloEventBytes];
            xtFwSoloImage(recs, frames, ch, XtLoop{}, vp, ev);
            std::vector<XtRecord> back;
            if (!xtSoloReadVpdt(vp, ch, back, P)) return fail("SOLO layout unreadable");
        }
        if (recs.size() < 2) return fail("SOLO encoder found no records");
        E->vpdt = std::move(vp);
        E->vpnoCount = (int)P.evPos.size();            // its events in order, as the XT's import writes them
        for (int k = 0; k < E->vpnoCount; ++k) E->vpno.push_back((uint16_t)k);
        const size_t nc = recs.size();
        P.segStart.resize(nc); P.segLen.resize(nc); P.voiced.resize(nc); P.info.resize(nc);
        for (size_t i = 0; i < nc; ++i) {
            P.segStart[i] = recs[i].start16 / 16.0;
            // the last a vpdt's own length (preset 270's stops short of the wave's end), the port's encoder's to the end
            const double end = (i + 1 < nc) ? recs[i + 1].start16 / 16.0 : xt ? (recs[i].start16 + recs[i].len16) / 16.0 : (double)frames;
            P.segLen[i] = std::max(1.0 / 16.0, end - P.segStart[i]);
            P.voiced[i] = (recs[i].info & 4) != 0;
            P.info[i] = recs[i].info;
        }
        E->channels = ch;
    } else {
        // A band wave on its own vpdt, or the detection's encode: its own events alone can't be given, as the band encode also reads
        // each marker's second word, which the detection takes from the audio and the file doesn't keep (HARDWARE_FIRMWARE.md, "A wave's own events")
        if (fits) { E->vpdt = *stored; E->stored = true; }
        else if (!xtFwEncodeMulti(type, pcm.data(), frames, ch, E->vpdt, depth)) return fail("multi-band encoder failed");
        if (!xtFwLoadBands(type, pcm.data(), frames, ch, E->bands)) return fail("band rebuild failed");
        E->wave.vpdt = E->vpdt.data();
        E->wave.vpdtBytes = E->vpdt.size();
        xtMbAttach(E->bands, E->wave);
        E->channels = ch;
        // its events in order (the XT's import writes the same `vpno`): the vpdt's count is u32[2]'s high half
        uint32_t w2 = 0;
        if (E->vpdt.size() >= 12) std::memcpy(&w2, E->vpdt.data() + 8, 4);
        E->vpnoCount = (int)(w2 >> 16);
        for (int k = 0; k < E->vpnoCount; ++k) E->vpno.push_back((uint16_t)k);
    }
    return E;
}

// ── Voices ───────────────────────────────────────────────────────────────────

XtSynth::XtSynth() {
    ccDefaults();
    for (int z = 0; z < kZones; ++z) xtModBlock(zc(z).mod, modBlk[z]);
    prepare(44100.0);
}

XtSynth::~XtSynth() = default;

void XtSynth::prepare(double rate) {
    hostRate = rate > 0 ? rate : 44100.0;
    out.prepare(hostRate);   // kHalf frames of silent history, output time 0 the first mixed frame (XtRateOut.h, v455)
    for (Voice& v : voice) v.active = false;
}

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
    pendingZones = std::move(z);
    zonesPending = true;
}

void XtSynth::pickUpSample() {
    std::unique_lock<std::mutex> g(swapLock, std::try_to_lock);
    if (!g.owns_lock() || !(swapPending[0] || swapPending[1] || zonesPending)) return;
    for (int k = 0; k < 2; ++k)
        if (swapPending[k]) {
            retired[k] = std::move(cur[k]);
            cur[k] = std::move(pending[k]);
            swapPending[k] = false;
            if (pendingNumber[k] < 0 || pendingNumber[k] != curNumber[k]) stepCount[0][k] = 0;   // another wave (0x894e5ad4)
            curNumber[k] = pendingNumber[k];
        }
    if (zonesPending) {
        retiredZones = std::move(zones);
        zones = std::move(pendingZones);
        zonesPending = false;
        for (int z = 1; z < kZones; ++z)
            for (int k = 0; k < 2; ++k) {
                const int n = zones ? zones->number[z][k] : 0;
                if (n <= 0 || n != zoneNumber[z][k]) stepCount[z][k] = 0;
                zoneNumber[z][k] = n;
            }
        zonesFollow();
        for (int z = 1; z < kZones; ++z) xtModBlock(zoneCtl[z].mod, modBlk[z]);
    }
    for (Voice& v : voice) v.active = false;
}

// The converter's (0x894e4448): the Start Offset, or the last sample if it's not below the wave's length, both unsigned.
int32_t XtSynth::waveStart(const OscVoice& s, const OscControls& o) {
    const uint32_t frames = (uint32_t)s.wave->frames, at = (uint32_t)o.startOffset;
    return frames == 0 ? 0 : (int32_t)(at >= frames ? frames - 1 : at);
}

// Playback Mode STEP (0x894e42e0) and EVENT (0x894e4070), on a band or SOLO wave with a `vpno`: the event its list gives at an index, and the one
// after it, by the vpdt's numbers.  STEP's index is the zone's count of notes modulo the list's count less one, and with fewer than two it
// plays as RETRIGGER.  EVENT's is the key from 60 up, wrapping each list rounded up to octaves (0x894e1200).
// The tails clear the block's Loop bit (+0xb4 bit 0x01) and its 0x80 then, at every conversion: so a wave's loop is off under them.
// Vari off plays a SOLO wave on the linear player, whose converter (0x894f3460) takes samples, not events.
bool XtSynth::eventPlay(const OscVoice& s, const OscControls& o) {
    return o.playbackMode >= 2 && !s.analog && !s.lite && !s.linear && s.wave && (s.wave->type == 1 || s.wave->type == 3 || s.wave->type == 5)
        && (o.playbackMode == 3 || s.wave->vpnoCount >= 2);
}

bool XtSynth::waveEvents(const Voice& v, const OscVoice& s, const OscControls& o, int& first, int& last) const {
    if (!eventPlay(s, o)) return false;
    const int n = s.wave->vpnoCount;
    const auto at = [&](int i) { return i >= 0 && i < (int)s.wave->vpno.size() ? (int)s.wave->vpno[(size_t)i] : 0; };
    int idx = 0;
    if (o.playbackMode == 2) idx = (int)s.steps % (n - 1);
    else {
        const int m = (uint16_t)(n - 1);
        if (m != 0) {
            const int r = (m + 11) / 12 * 12, k = v.note - 60;
            int x = v.note >= 60 ? k : k % r + r;
            x %= r;
            idx = (uint16_t)(x % m);
        }
    }
    first = at(idx);
    last = at(idx + 1);
    return true;
}

// The loop the players get (their cached loop events, player +0x6c, and
// byte 0 bit 0): the region in samples, at least 16 long as on the XT; One
// Shot leaves the Loop switch without effect (loop modes 0).
XtLoop XtSynth::waveLoop(const OscVoice& s, const OscControls& o) const {
    XtLoop l;
    const int last = (int)s.wave->frames - 1;
    if (last < 16) return l;
    int a = (int)std::lround((double)std::clamp(o.loopStart, 0.0f, 1.0f) * last);
    int b = (int)std::lround((double)std::clamp(o.loopEnd, 0.0f, 1.0f) * last);
    if (b < a) std::swap(a, b);
    if (b - a < 16) { b = std::min(a + 16, last); a = b - 16; }
    l.on = o.loop;
    l.fwdMode = l.bwdMode = std::clamp(o.loopMode, 0, 2);
    l.fwdStart = l.bwdStart = a;
    l.fwdEnd = l.bwdEnd = b;
    l.fwdRate = s.wave->loopRate[0];
    l.bwdRate = s.wave->loopRate[1];
    if (s.wave->bwdMode >= 0) {
        l.bwdMode = std::clamp(s.wave->bwdMode, 0, 2);
        l.bwdStart = s.wave->bwdStart;
        l.bwdEnd = s.wave->bwdEnd;
    }
    return l;
}

void XtSynth::applyRates(OscVoice& s) {
    if (s.linear) { s.lin.setRates(s.curA, s.curWalk); s.lin.setGainXt(s.curGain); }
    else if (s.lite) { s.xfg.setRates(s.curA, s.curF, s.curWalk, s.root); s.xfg.setGainXt(s.curGain); }
    else if (s.wave->type == 1) { s.solo.setRates(s.curA, s.curF, s.curWalk); s.solo.setEnergy(s.curG); s.solo.setGain(s.curGain); }
    else { s.mb.setRates(s.curA, s.curWalk); s.mb.setGainXt(s.curGain); }
}

// A TVF's block (0x894dd870) at the voice's key, with the velocity factors
// of its envelopes (A: the Cutoff's depth, Env 9 or 11; B: the Q's, Env 10
// or 12).
XtTvfBlock XtSynth::cosmBlock(const Voice& v, int k) const {
    const Controls& Z = zc(v);
    const Controls::Cosm& c = Z.cosm[k];
    XtTvfParams p;
    const int16_t* m = v.mx + (k ? xtmx::Cosm2 : xtmx::Cosm);
    p.filter = c.filter; p.q = c.reso + m[xtmx::CosmPrm2]; p.qLfo = c.resoLfo + m[xtmx::CosmLfoPrm2]; p.qEnv = c.resoEnv;
    p.cutoff = c.cutoff + m[xtmx::CosmPrm1]; p.keyfollow = c.kf / 10; p.cutoffLfo = c.cutoffLfo + m[xtmx::CosmLfoPrm1]; p.cutoffEnv = c.cutoffEnv;
    p.qOwn = c.resoOwn; p.cutoffOwn = c.cutoffOwn;
    const float va = xtCosmVelocity(v.vel, c.envA.velSens, c.envA.velCurve), vb = xtCosmVelocity(v.vel, c.envB.velSens, c.envB.velCurve);
    return v.cs[k].type == 1 ? xtDtvfBlock(p, v.note, va, vb) : xtTvfBlock(p, v.note, va, vb);
}

// The Matrix's sums on a COSM (0x894de400…): four for each section, added to the knobs each type names; ahead of the
// clamps its converter has.  A Detune ranges ±100 and a Balance 0…100, so those take the sum ·200/127 and ·100/127.

// A Dual Filter's block (0x894dd690): Filter 1's Env depth by A, Filter 2's by B.
XtDualBlock XtSynth::dualBlock(const Voice& v, int k) const {
    const Controls& Z = zc(v);
    const Controls::Cosm& c = Z.cosm[k];
    XtDualParams p;
    p.type = c.dualType;
    const int16_t* m = v.mx + (k ? xtmx::Cosm2 : xtmx::Cosm);
    p.freq1 = c.freq1 + m[xtmx::CosmPrm1]; p.kf1 = c.kf1 / 10; p.q1 = c.q1; p.lfo1 = c.lfo1 + m[xtmx::CosmLfoPrm1]; p.env1 = c.env1;
    p.freq2 = c.freq2 + m[xtmx::CosmPrm2]; p.kf2 = c.kf2 / 10; p.q2 = c.q2; p.lfo2 = c.lfo2 + m[xtmx::CosmLfoPrm2]; p.env2 = c.env2;
    const float va = xtCosmVelocity(v.vel, c.envA.velSens, c.envA.velCurve), vb = xtCosmVelocity(v.vel, c.envB.velSens, c.envB.velCurve);
    return xtDualBlock(p, v.note, va, vb);
}

// A TB Filter's block (0x894de110): the LPF's Env depth by A, the HPF's by B.
XtTbBlock XtSynth::tbBlock(const Voice& v, int k) const {
    const Controls& Z = zc(v);
    const Controls::Cosm& c = Z.cosm[k];
    XtTbParams p;
    const int16_t* m = v.mx + (k ? xtmx::Cosm2 : xtmx::Cosm);
    p.lpfCutoff = c.tbCutoff + m[xtmx::CosmPrm1]; p.lpfKf = c.tbKf / 10; p.lpfLfo = c.tbLfo + m[xtmx::CosmLfoPrm1]; p.lpfEnv = c.tbEnv; p.q = c.tbQ + m[xtmx::CosmPrm2]; p.qFollow = c.tbQFollow;
    p.hpfCutoff = c.tbHpf; p.hpfKf = c.tbHpfKf / 10; p.hpfLfo = c.tbHpfLfo; p.hpfEnv = c.tbHpfEnv; p.gain = c.tbGain;
    const float va = xtCosmVelocity(v.vel, c.envA.velSens, c.envA.velCurve), vb = xtCosmVelocity(v.vel, c.envB.velSens, c.envB.velCurve);
    return xtTbBlock(p, v.note, va, vb);
}

// A Comb Filter's block (0x894dd4f0): Tone's Env depth by A, Detune's by B.
XtCombBlock XtSynth::combBlock(const Voice& v, int k) const {
    const Controls& Z = zc(v);
    const Controls::Cosm& c = Z.cosm[k];
    XtCombParams p;
    const int16_t* m = v.mx + (k ? xtmx::Cosm2 : xtmx::Cosm);
    p.octave = c.combOctave; p.detune = c.combDetune + 200 * m[xtmx::CosmPrm2] / 127; p.detuneLfo = c.combDetuneLfo + m[xtmx::CosmLfoPrm2]; p.detuneEnv = c.combDetuneEnv;
    p.tone = c.combTone + m[xtmx::CosmPrm1]; p.toneLfo = c.combToneLfo + m[xtmx::CosmLfoPrm1]; p.toneEnv = c.combToneEnv;
    const float va = xtCosmVelocity(v.vel, c.envA.velSens, c.envA.velCurve), vb = xtCosmVelocity(v.vel, c.envB.velSens, c.envB.velCurve);
    return xtCombBlock(p, va, vb);
}

// A Side Band Filter's block (0x894dd0a0, 0x894dd2c0): Width's Env depth by
// A, Detune's by B.
XtSbfBlock XtSynth::sbfBlock(const Voice& v, int k) const {
    const Controls& Z = zc(v);
    const Controls::Cosm& c = Z.cosm[k];
    const bool second = v.cs[k].type == 6;
    const Controls::Cosm::SideBand& s = c.sb[second ? 1 : 0];
    XtSbfParams p;
    p.second = second;
    p.hpf = s.hpf; p.q = s.q; p.lpf = s.lpf; p.lpfKf = s.lpfKf / 10; p.subDetune = s.subDetune; p.octave = s.octave;
    const int16_t* m = v.mx + (k ? xtmx::Cosm2 : xtmx::Cosm);
    p.detune = s.detune + 200 * m[xtmx::CosmPrm2] / 127; p.detuneLfo = s.detuneLfo + m[xtmx::CosmLfoPrm2]; p.detuneOwn = s.detuneOwn; p.detuneEnv = s.detuneEnv;
    p.width = s.width + m[xtmx::CosmPrm1]; p.widthKf = s.widthKf / 10; p.widthLfo = s.widthLfo + m[xtmx::CosmLfoPrm1]; p.widthOwn = s.widthOwn; p.widthEnv = s.widthEnv;
    const float va = xtCosmVelocity(v.vel, c.envA.velSens, c.envA.velCurve), vb = xtCosmVelocity(v.vel, c.envB.velSens, c.envB.velCurve);
    return xtSbfBlock(p, v.note, va, vb);
}

// A Resonator's block (0x894dcf00): Size's Env depth by A, Balance's by B.
XtResBlock XtSynth::resBlock(const Voice& v, int k) const {
    const Controls& Z = zc(v);
    const Controls::Cosm& c = Z.cosm[k];
    XtResParams p;
    const int16_t* m = v.mx + (k ? xtmx::Cosm2 : xtmx::Cosm);
    p.type = c.resType; p.size = c.resSize + m[xtmx::CosmPrm1]; p.sizeKf = c.resSizeKf / 10; p.sizeLfo = c.resSizeLfo + m[xtmx::CosmLfoPrm1]; p.sizeEnv = c.resSizeEnv;
    p.balance = c.resBalance + 100 * m[xtmx::CosmPrm2] / 127; p.balanceLfo = c.resBalanceLfo + m[xtmx::CosmLfoPrm2]; p.balanceEnv = c.resBalanceEnv;
    const float va = xtCosmVelocity(v.vel, c.envA.velSens, c.envA.velCurve), vb = xtCosmVelocity(v.vel, c.envB.velSens, c.envB.velCurve);
    return xtResBlock(p, v.note, va, vb);
}

// A Frequency Shifter's block (0x894ddde0): Depth's Env depth by A,
// Balance's by B.
XtFsBlock XtSynth::fsBlock(const Voice& v, int k) const {
    const Controls& Z = zc(v);
    const Controls::Cosm& c = Z.cosm[k];
    XtFsParams p;
    const int16_t* m = v.mx + (k ? xtmx::Cosm2 : xtmx::Cosm);
    p.depth = c.fsDepth + m[xtmx::CosmPrm1]; p.depthKf = c.fsDepthKf / 10; p.depthLfo = c.fsDepthLfo + m[xtmx::CosmLfoPrm1]; p.depthEnv = c.fsDepthEnv;
    p.balance = c.fsBalance + 100 * m[xtmx::CosmPrm2] / 127; p.balanceLfo = c.fsBalanceLfo + m[xtmx::CosmLfoPrm2]; p.balanceEnv = c.fsBalanceEnv;
    const float va = xtCosmVelocity(v.vel, c.envA.velSens, c.envA.velCurve), vb = xtCosmVelocity(v.vel, c.envB.velSens, c.envB.velCurve);
    return xtFsBlock(p, v.note, va, vb);
}

// A Lo-Fi block (0x894ddf80): the Filter's Env depth by A, Balance's by B.
XtLofiBlock XtSynth::lofiBlock(const Voice& v, int k) const {
    const Controls& Z = zc(v);
    const Controls::Cosm& c = Z.cosm[k];
    XtLofiParams p;
    const int16_t* m = v.mx + (k ? xtmx::Cosm2 : xtmx::Cosm);
    p.bitDown = c.lofiBit; p.rateDown = c.lofiRate; p.filter = c.lofiFilter + m[xtmx::CosmPrm1]; p.filterKf = c.lofiFilterKf / 10;
    p.filterLfo = c.lofiFilterLfo + m[xtmx::CosmLfoPrm1]; p.filterEnv = c.lofiFilterEnv;
    p.balance = c.lofiBalance + 100 * m[xtmx::CosmPrm2] / 127; p.balanceLfo = c.lofiBalanceLfo + m[xtmx::CosmLfoPrm2]; p.balanceEnv = c.lofiBalanceEnv;
    const float va = xtCosmVelocity(v.vel, c.envA.velSens, c.envA.velCurve), vb = xtCosmVelocity(v.vel, c.envB.velSens, c.envB.velCurve);
    return xtLofiBlock(p, v.note, va, vb);
}

// A Compressor's block (0x894ddc50).
XtCompBlock XtSynth::compBlock(const Voice& v, int k) const {
    const Controls& Z = zc(v);
    const Controls::Cosm& c = Z.cosm[k];
    XtCompParams p;
    const int16_t* m = v.mx + (k ? xtmx::Cosm2 : xtmx::Cosm);
    p.attack = c.compAttack + m[xtmx::CosmPrm1]; p.sustain = c.compSustain + m[xtmx::CosmPrm2]; p.level = c.compLevel;
    return xtCompBlock(p);
}

// A Wave Shape block (0x894dcbf0): Drive's Env depth by A, Tone's by B.
XtWsBlock XtSynth::wsBlock(const Voice& v, int k) const {
    const Controls& Z = zc(v);
    const Controls::Cosm& c = Z.cosm[k];
    XtWsParams p;
    const int16_t* m = v.mx + (k ? xtmx::Cosm2 : xtmx::Cosm);
    p.type = c.wsType; p.level = c.wsLevel; p.drive = c.wsDrive + m[xtmx::CosmPrm1]; p.driveLfo = c.wsDriveLfo + m[xtmx::CosmLfoPrm1]; p.driveEnv = c.wsDriveEnv;
    p.tone = c.wsTone + m[xtmx::CosmPrm2]; p.toneKf = c.wsToneKf / 10; p.toneLfo = c.wsToneLfo + m[xtmx::CosmLfoPrm2]; p.toneEnv = c.wsToneEnv;
    const float va = xtCosmVelocity(v.vel, c.envA.velSens, c.envA.velCurve), vb = xtCosmVelocity(v.vel, c.envB.velSens, c.envB.velCurve);
    return xtWsBlock(p, v.note, va, vb);
}

// An OD/Dist block (0x894dc8b0): Drive's Env depth by A, Tone's by B.
XtOdBlock XtSynth::odBlock(const Voice& v, int k) const {
    const Controls& Z = zc(v);
    const Controls::Cosm& c = Z.cosm[k];
    XtOdParams p;
    const int16_t* m = v.mx + (k ? xtmx::Cosm2 : xtmx::Cosm);
    p.type = c.odType; p.level = c.odLevel; p.drive = c.odDrive + m[xtmx::CosmPrm1]; p.driveLfo = c.odDriveLfo + m[xtmx::CosmLfoPrm1]; p.driveEnv = c.odDriveEnv;
    p.tone = c.odTone + m[xtmx::CosmPrm2]; p.toneKf = c.odToneKf / 10; p.toneLfo = c.odToneLfo + m[xtmx::CosmLfoPrm2]; p.toneEnv = c.odToneEnv;
    const float va = xtCosmVelocity(v.vel, c.envA.velSens, c.envA.velCurve), vb = xtCosmVelocity(v.vel, c.envB.velSens, c.envB.velCurve);
    return xtOdBlock(p, v.note, va, vb);
}

// An Amp Simulator block (0x894dcd80): Gain's Env depth by A.
XtAmpBlock XtSynth::ampBlock(const Voice& v, int k) const {
    const Controls& Z = zc(v);
    const Controls::Cosm& c = Z.cosm[k];
    XtAmpParams p;
    const int16_t* m = v.mx + (k ? xtmx::Cosm2 : xtmx::Cosm);
    p.type = c.ampType; p.bass = c.ampBass; p.middle = c.ampMiddle; p.treble = c.ampTreble + m[xtmx::CosmPrm2]; p.level = c.ampLevel;
    p.gain = c.ampGain + m[xtmx::CosmPrm1]; p.gainLfo = c.ampGainLfo + m[xtmx::CosmLfoPrm1]; p.gainEnv = c.ampGainEnv;
    return xtAmpBlock(p, xtCosmVelocity(v.vel, c.envA.velSens, c.envA.velCurve));
}

// A Limiter's block (0x894ddd20).
XtLimBlock XtSynth::limBlock(const Voice& v, int k) const {
    const Controls& Z = zc(v);
    const Controls::Cosm& c = Z.cosm[k];
    XtLimParams p;
    const int16_t* m = v.mx + (k ? xtmx::Cosm2 : xtmx::Cosm);
    p.threshold = c.limThreshold; p.ratio = c.limRatio; p.attack = c.limAttack + m[xtmx::CosmPrm1]; p.release = c.limRelease + m[xtmx::CosmPrm2]; p.level = c.limLevel;
    return xtLimBlock(p);
}

// The TVF's slot 1 is its Q (envB), the Dual Filter's Filter 1, the TB
// Filter's LPF, the Resonator's Size, the Frequency Shifter's Depth, the
// Lo-Fi Filter, Wave Shape's and OD/Dist's Drive and the Amp's Gain (envA),
// the Comb and Side Band
// Filters' Detune (envB).
void XtSynth::cosmSetBlock(Voice& v, int k) {
    const Controls& Z = zc(v);
    Voice::CosmVoice& c = v.cs[k];
    if (c.type == 4) { c.comb.setBlock(combBlock(v, k), c.heldB, c.heldLfo, c.heldA, c.heldLfo); return; }
    if (c.type == 5 || c.type == 6) { c.sbf.setBlock(sbfBlock(v, k), c.heldB, c.heldLfo, c.heldA, c.heldLfo); return; }
    if (c.type == 7) { c.res.setBlock(resBlock(v, k), c.heldA, c.heldLfo, c.heldB, c.heldLfo); return; }
    if (c.type == 8) { c.fs.setBlock(fsBlock(v, k), c.heldA, c.heldLfo, c.heldB, c.heldLfo); return; }
    if (c.type == 9) { c.lofi.setBlock(lofiBlock(v, k), c.heldA, c.heldLfo, c.heldB, c.heldLfo); return; }
    if (c.type == 10) { c.comp.setBlock(compBlock(v, k)); return; }
    if (c.type == 11) { c.lim.setBlock(limBlock(v, k)); return; }
    if (c.type == 12) { c.ws.setBlock(wsBlock(v, k), c.heldA, c.heldLfo, c.heldB, c.heldLfo); return; }
    if (c.type == 13) { c.od.setBlock(odBlock(v, k), c.heldA, c.heldLfo, c.heldB, c.heldLfo); return; }
    if (c.type == 14) { c.amp.setBlock(ampBlock(v, k), c.heldA, c.heldLfo); return; }
    if (c.type == 15) { c.spk.setBlock({ Z.cosm[k].spkType }); return; }
    if (c.type == 2) c.dual.setBlock(dualBlock(v, k), c.heldA, c.heldLfo, c.heldB, c.heldLfo);
    else if (c.type == 3) c.tb.setBlock(tbBlock(v, k), c.heldA, c.heldLfo, c.heldB, c.heldLfo);
    else c.tvf.setBlock(cosmBlock(v, k), c.heldB, c.heldLfo, c.heldA, c.heldLfo);
}

// The LFO constructor (0x894f0b40) seeds each LFO's chaos state from a global
// logistic map (0x894f4cd0, then |2x − 1| by 0x894f4ca0).  A tone is constructed
// for each note, all eight of its LFOs in order, whichever are used.
float XtSynth::drawSeed() {
    using namespace xtf;
    chaosSeed = mul(mul(sub(1.0f, chaosSeed), chaosSeed), 0x1.ff9db0p+1f);
    return std::fabs(add(mul(chaosSeed, 2.0f), -1.0f));
}

void XtSynth::liveUpdate(Voice& v, const Controls& c, const Controls& was, bool anyChanged) {
    const bool tvaChanged = c.tvaOn != was.tvaOn;
    const bool envChanged = tvaChanged || c.attack != was.attack || c.decay != was.decay || c.sustain != was.sustain || c.release != was.release
                         || c.aSens != was.aSens || c.dSens != was.dSens || c.rSens != was.rSens || c.timeKF != was.timeKF;
    // what changed for each OSC.  The tone update also gives the voices' pitch
    // ramps the new portamento settings (0x894ebd34 → 0x894f48b0) and, when the
    // key-follow key moved (Coarse, Pitch KF), glides again from the voice's
    // source key (0x894f2600)
    struct OscDiff { bool penv, tenv, fenv, oenv, key; };
    auto oscDiff = [&](const OscControls& n, const OscControls& o) {
        OscDiff d;
        d.penv = n.pAttack != o.pAttack || n.pDecay != o.pDecay || n.pSustain != o.pSustain || n.pRelease != o.pRelease || n.pVel != o.pVel;
        d.tenv = n.tAttack != o.tAttack || n.tDecay != o.tDecay || n.tSustain != o.tSustain || n.tRelease != o.tRelease || n.tVel != o.tVel;
        d.fenv = n.fAttack != o.fAttack || n.fDecay != o.fDecay || n.fSustain != o.fSustain || n.fRelease != o.fRelease || n.fVel != o.fVel;
        d.oenv = n.oAttack != o.oAttack || n.oDecay != o.oDecay || n.oSustain != o.oSustain || n.oRelease != o.oRelease
              || n.oASens != o.oASens || n.oDSens != o.oDSens || n.oRSens != o.oRSens || n.oTimeKF != o.oTimeKF;
        d.key = n.oscCoarse != o.oscCoarse || c.patchCoarse != was.patchCoarse || n.pitchKF != o.pitchKF || c.pitchSemis != was.pitchSemis;
        return d;
    };
    const OscDiff d1 = oscDiff(c, was), d2 = oscDiff(c.osc2, was.osc2);
    const bool portaChanged = c.portamento != was.portamento || c.portaTime != was.portaTime || c.portaVeloSens != was.portaVeloSens
                           || c.portaType != was.portaType;
    // Any change is a tone update (0x894dc0b0), and it gives the sounding voices' COSM
    // sections (0x894ed8f0) and MOD (0x894f1c60) a new block, whatever moved: a block's
    // targets take the envelopes' levels without their rates, and the MOD's clears an
    // old note's sync flag, so it is heard even with no COSM or MOD knob moved.
    // Their envelopes new settings.
    auto envDiff = [](const Controls::CosmEnv& a, const Controls::CosmEnv& b) {
        return a.attack != b.attack || a.decay != b.decay || a.sustain != b.sustain || a.release != b.release || a.aSens != b.aSens
            || a.dSens != b.dSens || a.rSens != b.rSens || a.timeKF != b.timeKF;
    };
    bool cenvAChanged[2], cenvBChanged[2];
    for (int k = 0; k < 2; ++k) {
        const Controls::Cosm &n = c.cosm[k], &o = was.cosm[k];
        cenvAChanged[k] = envDiff(n.envA, o.envA);
        cenvBChanged[k] = envDiff(n.envB, o.envB);
    }
    const bool moved = anyChanged && matrixUpdate(v);   // a sum moved: each setting as a tone update gives it
    if (anyChanged && c.on) v.blockTempo = tempoNow();
    if (envChanged || moved) v.env.update(envParams(v));
    if (anyChanged) tvaNewBlock(v);                // the velocity as latched
    auto oscLive = [&](OscVoice& s, const OscControls& o, const OscDiff& d) {
        if (d.penv || moved) s.penv.update(oscEnvParams(v, s, 0, o.pAttack, o.pDecay, o.pSustain, o.pRelease));
        if (d.tenv || moved) s.tenv.update(oscEnvParams(v, s, 1, o.tAttack, o.tDecay, o.tSustain, o.tRelease));
        if (d.fenv || moved) s.fenv.update(oscEnvParams(v, s, 2, o.fAttack, o.fDecay, o.fSustain, o.fRelease));
        if (d.oenv || moved) s.oenv.update(ampEnvParams(v, o));
        oscFollows(v, s, o, portaChanged || moved, d.key || moved);   // a term may have moved them
    };
    if (v.on) oscLive(v, c, d1);
    if (v.osc2.on) oscLive(v.osc2, c.osc2, d2);
    if (anyChanged) { oscBeat(v, c); oscBeat(v.osc2, c.osc2); }
    if (anyChanged) v.mod.setBlock(modBlk[v.zone]);
    for (int k = 0; k < 2; ++k) {
        Voice::CosmVoice& cv = v.cs[k];
        if (!cv.on) continue;
        // the block first (0x894dba00: 0x894f5d10, then 0x894f5cc0), on the held levels:
        // a Sustain moved reaches it at the next tick, however many updates come first
        if (anyChanged) cosmNewBlock(v, k);
        if (cenvAChanged[k] || moved) cv.envA.update(cosmEnvParams(v, k, c.cosm[k].envA));
        if (cenvBChanged[k] || moved) cv.envB.update(cosmEnvParams(v, k, c.cosm[k].envB));
    }
    if (anyChanged) lfoUpdates(v);
}

int XtSynth::shiftKey(int key) const {
    return std::clamp(key + 12 * ctl.octave, 0, 127);
}

// A sounding voice takes a note (0x894dc1e0 for each voice of the part not
// released): the per-note setup again (0x894e4c30: the key, velocity, a new
// random offset; portamento from the previous MONO key), then the voice
// takes the new settings without a restart (0x894db8a0): the envelopes and
// the LFO update, the pitch ramp takes the note's portamento settings and,
// when the key-follow key changed, glides again (0x894f2600).
void XtSynth::legatoNote(int key, int vel) {
    for (Voice& v : voice) {
        if (!v.active || v.releasing || v.damping) continue;
        const Controls& Z = zc(v);                     // its own zone's
        v.note = key;
        v.raw = keys.cur;
        v.srcKey = shiftKey(keys.prevMono);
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

// Truncate (0x894d5ba0 → 0x894f5500): the TVA holds its gain and fades out
// linearly over the Truncate Time (0x51f, 0.70 ms; 0x894f5570).
void XtSynth::truncate(Voice& v) {
    if (v.damping) return;
    v.damping = true;
    v.damp = 1.0f;
}

// The part's note-off (0x894dbea0): the key state (0x894d63c0); a MONO part
// whose sounding key was released while others are held takes the highest
// of them (Legato on or off).  Then the keys' release for the notes on that key (0x894d4e60).
void XtSynth::tgNoteOff(int note, float velocity) {
    keys.release(note);
    const int r = keys.noteOff(note);
    if (ctl.mono && r >= 0)
        for (const Voice& v : voice)
            if (v.active && !v.releasing && !v.damping) { legatoNote(shiftKey(r), v.vel); break; }
    lastRelease = (int)std::lround(std::clamp(velocity, 0.0f, 1.0f) * 127.0f);
    for (Voice& v : voice)
        if (v.active && v.raw == note && !v.releasing && !v.damping) keyRelease(v, lastRelease);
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

// The note's release (0x894dc270).  The release time follows the note-off velocity (R-Sens):
// the times are converted again before the release starts.
void XtSynth::voiceOff(Voice& v) {
    const Controls& Z = zc(v);
    v.releasing = true;
    v.relVel = v.relHeld;
    matrixRelease(v);
    v.env.update(envParams(v));
    v.env.noteOff();
    v.tlfo.noteOff();
    auto oscRelease = [&](OscVoice& s, const OscControls& o) {
        s.penv.update(oscEnvParams(v, s, 0, o.pAttack, o.pDecay, o.pSustain, o.pRelease));
        s.penv.noteOff();
        s.tenv.update(oscEnvParams(v, s, 1, o.tAttack, o.tDecay, o.tSustain, o.tRelease));
        s.tenv.noteOff();
        s.fenv.update(oscEnvParams(v, s, 2, o.fAttack, o.fDecay, o.fSustain, o.fRelease));
        s.fenv.noteOff();
        s.oenv.update(ampEnvParams(v, o));
        s.oenv.noteOff();
        s.lfo.noteOff();
    };
    if (v.on) oscRelease(v, Z);
    if (v.osc2.on) oscRelease(v.osc2, Z.osc2);
    for (int k = 0; k < 2; ++k) {
        Voice::CosmVoice& c = v.cs[k];
        if (!c.on) continue;
        c.envA.update(cosmEnvParams(v, k, Z.cosm[k].envA));
        c.envA.noteOff();
        c.envB.update(cosmEnvParams(v, k, Z.cosm[k].envB));
        c.envB.noteOff();
        c.lfo.noteOff();
    }
}

// The panic of the plugin and the check, not a message of the XT's: everything stops at once.
void XtSynth::tgAllNotesOff() {
    for (Voice& v : voice) v.active = false;
    keysCleared();
    hold = sost = 0;
    std::fill(std::begin(sostKeys), std::end(sostKeys), (uint16_t)0);
}

// What the mode messages do to the key state (0x894d6040, 0x894d6f80): no key is held.
void XtSynth::keysCleared() {
    for (uint16_t& w : keys.held) w = 0;
    keys.lastMonoHeld = keys.prevMonoHeld = keys.lastPolyHeld = keys.prevPolyHeld = false;
}

// The conversion pass only runs in the tone update (0x894dc0b0: the only caller of
// 0x894ebbd0, and of 0x894dba00), so a bender move reaches a sounding tone as an update:
// the COSMs and the MOD get a new block, as for any knob (setControls).
void XtSynth::pitchBend(int value) {
    const int b = std::clamp(value, 0, 16383);
    if (b == bender) return;
    bender = b;
    for (Voice& v : voice)
        if (v.active) newBlocks(v);
}

// The channel's controllers at power-on (0x89475290): a patch sounds as stored at these.
void XtSynth::ccDefaults() {
    std::fill(std::begin(cc), std::end(cc), 0);
    cc[7] = cc[11] = cc[91] = cc[93] = 127;
    cc[10] = 64;
}

// A controller.  The channel takes the value if it keeps that number (0x89475370), then its handler
// runs (0x894d6f10; the table is built at 0x894d7400).  Nearly all of them are the plain handler,
// 0x894d7760, an update of the part's notes (0x894d4fe0), whatever the number and whether or not the
// value moved: the same pass as the bender's.  It is queued (0x894dc2c0), so it runs after the rest.
void XtSynth::tgController(int number, int value) {
    if (number < 0 || number > 127) return;
    const int x = std::clamp(value, 0, 127);
    if (number == 121 && x == 0) {                 // the channel's part of Reset All Controllers (0x89475200)
        for (int n : { 1, 2, 11, 16, 17, 18, 19, 34, 48, 49, 50, 51, 64, 66, 67, 69, 80, 81, 82, 83 })
            cc[n] = n == 11 ? 127 : 0;
        bender = 8192;
        pressure = 0;
        std::fill(std::begin(polyPress), std::end(polyPress), 0);
    }
    if (number < 96) cc[number] = x;
    // the mode messages: no update, and only at these values
    const bool cleared = number == 120 || (number >= 123 && number <= 125) || number == 127 ? x == 0 : number == 126 && x <= 16;
    if (number == 120 || (number >= 123 && number <= 127)) {
        if (!cleared) return;
        keysCleared();
        for (Voice& v : voice) {
            if (!v.active || v.releasing || v.damping) continue;
            if (number == 120) truncate(v);            // All Sound Off (0x894d4f40)
            else keyRelease(v, lastRelease);           // the others (0x894d4f90)
        }
        return;
    }
    if (number == 64 || number == 121) {           // Hold (0x894d77f0); Reset All Controllers (0x894d7940) lets both go
        hold = number == 64 ? x : 0;
        if (hold < 64)                             // 0x894d4ec0, 0x894d5970
            for (Voice& v : voice)
                if (v.active && !v.releasing && !v.damping && (v.keyFlags & 2) && !(v.keyFlags & 1)) {
                    v.keyFlags &= ~2;
                    if (!(v.keyFlags & 7)) voiceOff(v);
                }
    }
    if (number == 66 || number == 121) {           // Sostenuto (0x894d7880): the keys held as it goes down (0x894d5fd0)
        const int y = number == 66 ? x : 0;
        if ((sost ^ y) & 0x40) {
            if (y >= 64) std::copy(std::begin(keys.held), std::end(keys.held), sostKeys);
            else std::fill(std::begin(sostKeys), std::end(sostKeys), (uint16_t)0);
        }
        sost = y;
        if (sost < 64)                             // 0x894d4f00, 0x894d59d0
            for (Voice& v : voice)
                if (v.active && !v.releasing && !v.damping && (v.keyFlags & 4) && !(v.keyFlags & 1)) {
                    v.keyFlags &= ~4;
                    if (!(v.keyFlags & 7)) voiceOff(v);
                }
    }
    padController(number, x);                      // then 0x894d6f10 gives it to the pad; the queued update is after that
    for (Voice& v : voice)
        if (v.active) newBlocks(v);
}

// The pressures: as a controller (0x894d6ff0, 0x894d7010), an update of the part's notes.
void XtSynth::channelPressure(int value) {
    pressure = std::clamp(value, 0, 127);
    for (Voice& v : voice)
        if (v.active) newBlocks(v);
}

void XtSynth::polyPressure(int key, int value) {
    polyPress[key & 127] = std::clamp(value, 0, 127);
    for (Voice& v : voice)
        if (v.active) newBlocks(v);
}

