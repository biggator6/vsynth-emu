// xt_kit (v731): `xt_kit <rom> [cases] [seed]`, a Rhythm Kit in XtSynth against the firmware's own five parts
// (XtToneKitFw.h: its key filter, key states, allocator, truncate, legato and release run there), on drawn cases
// (XtToneKitDraw.h).  Analog tones, Clock Source INTERNAL, as xt_tone's MSM mode, whose comparisons these are: each
// note's levels, envelopes, LFOs and OSCs, the whole output bus word by word, and the Multi Step Modulator.
// XT_TONE_FIRST=1 says what differs, XT_TONE_STOP=1 ends there, XT_KIT_FROM starts at a case.  HARDWARE_FIRMWARE.md,
// {#rhythm-kit}.
#ifdef XT_TONE_MAIN
#include <cstdio>
#include <cstdlib>
#include "XtToneKitDraw.h"
#include "XtToneKitFw.h"
#include "XtToneMsmCheck.h"

// XtSynth's own, as a friend of the class under XT_TONE_CHECK
struct XtToneKitProbe {
    static void take(XtSynth& s) { s.pickUpSample(); }
    static int sounding(const XtSynth& s) {
        return (int)std::ranges::count_if(s.voice, [](const XtVoice& v) { return v.active; });
    }
};

namespace {
struct Counts {
    long kits = 0;
    long silent = 0;
    long bySlot[kXtKitSlots] = {};
    long legato = 0;
    long edits = 0;
    long moves = 0;
};

struct KitCase : KitDraw {
    int g = 0;
    std::unique_ptr<XtSynth> syn = std::make_unique<XtSynth>();
    FwKit k;
    bool over = false;

    void ids(int slot) {
        const XtZoneSet& s = set[slot];
        k.par[(size_t)slot] = withMsmIds(patchOf(s.ctl[0]), s.ctl[0].msm);
        for (int z = 0; z < kXtZones; ++z) k.zpar[(size_t)slot][(size_t)z] = patchOf(s.ctl[z]);
    }
    void allIds() {
        for (int s = 0; s < kXtKitSlots; ++s) ids(s);
    }
    bool setUp(const char* rom) {
        drawPatches();
        allIds();
        k.started = [this](FwNote& n, int slot, int zone) {
            const XtVoice* v = XtToneMsmProbe::next(*syn, n.vi);
            xtToneCarry(k.fw, n, v, n.vi, set[slot].ctl[zone]);
        };
        if (!k.open(rom, slots > 1)) return false;
        drawModulators(k.fw.rom);
        allIds();
        syn->prepare(44100.0);
        syn->msmPatch();
        syn->setZones(zones(false));
        XtToneKitProbe::take(*syn);     // the zones first, so the knobs are their panel's
        syn->setControls(knobs());
        XtToneMsmProbe::controllers(*syn, k.fw);
        k.bend(kBendCentre);
        return k.tables(slots) && k.m.settings(true) && k.run();
    }
    // A knob of the panel's: its part's notes are updated, and no other part's; the Modulator's, the first part's
    bool edit() {
        const bool msm = drawEdit();
        const int part = msm ? 0 : slotOfPanel();
        ids(part);
        const bool ok = k.tables(slots) && (!msm || (k.m.settings(false) && k.run())) && k.updatePart(part);
        syn->setControls(knobs());
        return ok;
    }
    // The panel to any zone: XtSynth's alone, which nothing sounding may hear
    void movePanel() {
        panel = r.range(0, slots * kXtZones - 1);
        syn->setZones(zones(true));
        XtToneKitProbe::take(*syn);
    }
    bool controller(const KitMove& m) {
        const auto value = (uint32_t)m.value;
        k.fw.setCc(m.number, m.value);
        bool ok = k.updateAll();
        if (m.number == kHoldCc) ok = ok && k.act(0x894d5fc0, { kN, value }) && k.act(0x894d4ec0, { kN });
        if (m.number == kSostenutoCc) ok = ok && k.act(0x894d5fd0, { kN, value }) && k.act(0x894d4f00, { kN });
        for (int s = 0; ok && s < slots; ++s) ok = k.act(0x894d8360, { k.part(s), (uint32_t)m.number, value });
        syn->controller(m.number, m.value);
        return ok;
    }
    bool bender(int value) {
        k.bend(value);
        syn->pitchBend(value);
        return k.updateAll();
    }
    // All Sound Off or All Notes Off: every part's, and no update
    bool modeMessage(int number) {
        syn->controller(number, 0);
        return k.keysCleared(slots) && k.act(number == kSoundOffCc ? 0x894d4f40 : 0x894d4f90, { kN });
    }
    bool move(const KitMove& m) {
        if (m.number == kBender) return bender(m.value << 7);
        return m.number == kSoundOffCc || m.number == kNotesOffCc ? modeMessage(m.number) : controller(m);
    }
    bool movesAt(int blk) {
        return std::ranges::all_of(moves, [this, blk](const KitMove& m) { return blk != m.at || move(m); });
    }
    bool press(KitKey& key, Tally& t, Counts& n) {
        key.down = true;
        const int before = live();
        if (!k.noteOn(slots, key.raw, key.vel)) return false;
        const std::optional<int> slot = slots > 1 ? xtKitSlot(key.raw) : 0;
        n.silent += !slot;
        if (slot) {
            ++n.bySlot[*slot];
            n.legato += live() == before;
        }
        syn->noteOn(key.raw, (float)key.vel / 127.0f);
        ++t.notes;
        return true;
    }
    bool lift(KitKey& key) {
        if (!key.down) return true;
        key.down = false;
        const int velocity = 64;
        if (!k.noteOff(slots, key.raw, velocity)) return false;
        syn->noteOff(key.raw, (float)velocity / 127.0f);
        return true;
    }
    bool events(int blk, Tally& t, Counts& n) {
        k.fw.frames = XtToneMsmProbe::frames(*syn);
        const bool moved = blk == moveAt;
        const bool edited = blk == editAt;
        n.moves += moved;
        n.edits += edited;
        if (moved) movePanel();
        bool ok = !edited || edit();
        if (!movesLast) ok = ok && movesAt(blk);
        for (KitKey& key : keys) {
            if (ok && blk == key.on) ok = press(key, t, n);
            if (ok && blk == key.off) ok = lift(key);
        }
        return ok && (!movesLast || movesAt(blk));
    }
    // What holds each note, as a block's events leave it: a truncated note is gone by the block's end
    void keyFlags(Tally& t) {
        for (const FwNote* n : inOrder())
            t.same("key flags", k.fw.c.rd8(n->note + 0x48) & 7, XtToneMsmProbe::voice(*syn, n->vi).keyFlags);
    }
    int live() const {
        return (int)std::ranges::count_if(k.notes, [](const FwNote& n) { return n.live; });
    }
    // The firmware's sounding notes in XtSynth's voice order, so the bus adds them up in the same order
    std::vector<FwNote*> inOrder() {
        std::vector<FwNote*> v;
        for (FwNote& n : k.notes)
            if (n.live && !n.ended) v.push_back(&n);
        std::ranges::sort(v, {}, &FwNote::vi);
        return v;
    }
    // The firmware's block in XtSynth's order (mixBlock): the tempo clock, the ms with the Modulator's, the update, the
    // render
    bool fwBlock() {
        const long at = XtToneMsmProbe::frames(*syn);
        k.fw.frames = at;
        bool ok = true;
        for (int c = XtToneMsmProbe::clocksDue(*syn); ok && c > 0; --c) ok = k.fw.clock((uint32_t)(at / 32));
        int32_t d[4] = {};
        const int ms = XtToneMsmProbe::msDue(*syn);
        XtToneMsmProbe::ticks(*syn, ms, d);
        for (int i = 0; ok && i < ms; ++i) ok = k.m.ms(d[i]) && k.run();
        const bool tick = XtToneMsmProbe::tick(*syn);
        if (!ok || (tick && !k.fw.tickFree())) return false;
        k.fw.clearBus();
        for (FwNote* n : inOrder()) {
            if (tick && !k.fw.tick(*n)) return false;
            n->ended = k.fw.c.rd32(n->TN + 0xc) != 2;
            if (!n->ended && !k.fw.render(*n)) return false;
        }
        return true;
    }
    // After a block, a note over on one side only ends the case; one over on both goes back to the pool (0x894d5a30)
    bool ends(Tally& t) {
        for (FwNote& n : k.notes) {
            if (!n.live) continue;
            const bool fwDone = n.ended || k.fw.c.rd32(Firmware::tva(n) + 0x44) != 0;
            const bool synDone = !XtToneMsmProbe::voice(*syn, n.vi).active;
            t.same("voice end", fwDone, synDone);
            over = over || fwDone != synDone;
            if (!fwDone) continue;
            // A tone truncated in the block its release ends: its delete waits for the fade (0x894f6710), which the XT's
            // rendering task runs meanwhile, on a level under 2^-16.  Nothing renders inside a call here: it's run out
            k.fw.c.wr32(Firmware::tva(n) + 0x54, 0);
            if (!k.act(0x894d5a30, { n.note })) return false;  // its tone and its input go with it (0x894dc390)
            n.live = false;
        }
        const int sounding = XtToneKitProbe::sounding(*syn);
        t.same("voices", live(), sounding);
        over = over || live() != sounding;
        return true;
    }
};

void sayKitCase(const KitCase& c) {
    std::printf("  case %d: %d parts, panel %d, edit at %d, move at %d\n", c.g, c.slots, c.panel, c.editAt, c.moveAt);
    for (int s = 0; s < c.slots; ++s) {
        const Ctl& p = c.set[s].ctl[0];
        std::printf("    slot %d: mono %d legato %d portamento %d octave %d\n", s, p.mono, p.legato, p.portamento,
                    p.octave);
    }
    for (const KitKey& key : c.keys) std::printf("    key %d vel %d: %d to %d\n", key.raw, key.vel, key.on, key.off);
    for (const KitMove& m : c.moves) std::printf("    CC %d to %d at %d\n", m.number, m.value, m.at);
}

bool runKitCase(const char* rom, int g, uint32_t seed, Tally& t, Counts& n) {
    auto c = std::make_unique<KitCase>();
    c->g = g;
    c->r = Rng { seed + 7919u * (uint32_t)g };
    if (!c->setUp(rom)) return false;
    c->drawEvents();
    ++t.cases;
    n.kits += c->slots > 1;
    float L[32];
    float R[32];
    const long before = t.different;
    bool told = false;
    const bool stop = xtSwitch("XT_TONE_STOP") != nullptr;   // at the first block that differs
    for (int blk = 0; blk < c->blocks && !c->over && !(stop && t.different > before); ++blk) {
        t.g = g;
        t.blk = blk;
        if (!c->events(blk, t, n)) return false;
        c->keyFlags(t);
        if (!c->fwBlock()) return false;
        c->syn->render(L, R, 32);
        ++t.blocks;
        if (!c->ends(t)) return false;
        if (!c->over)
            for (const FwNote* note : c->inOrder()) {
                compareNote(t, c->k.fw, *note, *c->syn);
                const XtVoice& v = XtToneMsmProbe::voice(*c->syn, note->vi);
                t.same("chain key", c->k.fw.c.rd8(note->BL + 0x6c4), v.chainKey);
                t.same("earlier note", c->k.earlier[(size_t)(note - c->k.notes.data())], v.earlier);
            }
        compare(t, c->k.fw, *c->syn);
        if (!t.first || told || t.different == before) continue;
        told = true;
        sayKitCase(*c);
    }
    t.updates += c->k.updates;
    return true;
}

long numberOr(int argc, char** argv, int at, long otherwise) {
    return argc > at ? std::strtol(argv[at], nullptr, 10) : otherwise;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2 || !xtSynthSetRom(argv[1])) return std::puts("usage: xt_kit rom.2.bin [cases] [seed]"), 2;
    const auto seed = (uint32_t)numberOr(argc, argv, 3, 2024);
    const long from = xtSwitchInt("XT_KIT_FROM", 0);
    const long end = from + numberOr(argc, argv, 2, 60);
    const bool stop = xtSwitch("XT_TONE_STOP") != nullptr;
    Tally t;
    Counts n;
    for (long g = from; g < end && !(stop && t.different > 0); ++g) {
        if (runKitCase(argv[1], (int)g, seed, t, n)) continue;
        std::printf("kit: case %ld: the firmware failed\n", g);
        ++t.different;
    }
    std::printf("kit: %ld cases, %ld of them kits, %ld notes (by octave", t.cases, n.kits, t.notes);
    for (const long c : n.bySlot) std::printf(" %ld", c);
    std::printf(", %ld outside), %ld taken by a sounding tone, %ld edits, %ld panel moves\n", n.silent, n.legato,
                n.edits, n.moves);
    std::printf("kit: %ld blocks, %ld tone updates, %ld checks\n", t.blocks, t.updates, t.checks);
    std::printf("kit: %ld different\n", t.different);
    return t.different ? 1 : 0;
}
#endif
