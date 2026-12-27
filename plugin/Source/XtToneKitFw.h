#pragma once
// The firmware's Rhythm Kit for xt_tone's kit mode (XtToneKit.cpp, XT_TONE_MAIN only, v731): five parts of its tone
// generator, each with its own patch, on one channel.  Where the other modes give a note to the firmware's tone
// themselves, here its own parts take the keys: the channel's note-on and note-off, each part's (0x894dbcb0, 0x894dbea0)
// with its key filter, key state, zone table, MONO and Legato, and the allocator with its lists of notes (0x894d4af0),
// the truncate, the legato, the keys' release and the Multi Step Modulator's head and questions.  A tone update is queued
// on the XT (0x894dc2c0); here it is noted with the Modulator as it stood, and run once the call that asked has returned
// (the interpreter's calls don't nest).  HARDWARE_FIRMWARE.md, {#rhythm-kit}.
#include <array>
#include <cstdio>
#include <cstring>
#include <functional>
#include <unordered_map>
#include <vector>
#include "XtSynthZones.h"
#include "XtToneFwMsm.h"

struct FwKit {
    static constexpr uint32_t kNotes = 24;                 // [FW 0x897c4500] the pool's notes, by their addresses there
    static constexpr uint32_t kNoteTable = 0x897c4500;
    static constexpr uint32_t kLists = 0x89cf05b0;         // [FW 0x894d5ae8] sounding, free, being started, set aside
    static constexpr uint32_t kBudget = 0x89cf05a8;        // [FW 0x894d4dec] the tones' cost that is too much; +4 a note's
    static constexpr uint32_t kModeByte = 0x89cf5e6c;      // [FW 0x894dbe6c] Rhythm Map Mode, as the key filter reads it
    static constexpr uint32_t kSlotParts = 0x897a0f7a;     // [FW] each slot's part
    static constexpr uint32_t kKeyStates = 0x89cf52d8;     // [FW 0x894dbe80] by source, then part
    static constexpr uint32_t kSteps = 0x89cf7210;         // [FW 0x894e4940] each zone's and OSC's count of notes
    static constexpr uint32_t kBlocks = 0x89cf7f0c;        // [FW 0x894db9b8] the notes' blocks, by the note's number
    static constexpr uint32_t kBlockBytes = 0x6c8;         // [FW 0x894db740]
    static constexpr uint32_t kHeads = kNote, kPartBytes = kRam + 0x1590;  // ours: the lists' heads, each part's number
    static constexpr uint32_t kTag = 0x7a000000;           // ours: a read object's block, by part and zone
    using Ids = std::unordered_map<int, int>;
    struct Asked {
        uint32_t note;
        std::vector<uint8_t> msm;
    };
    // The read objects of a patch: a common block's (object, part) or a zone's (object, part, zone, a COSM's its section)
    enum class Of { patch, zone, cosm };
    struct Reader {
        uint32_t at;
        Of of;
    };
    static constexpr Reader kReaders[] = {
        { 0x89479430, Of::patch }, { 0x89479460, Of::patch }, { 0x89479570, Of::patch }, { 0x894795a0, Of::patch },
        { 0x894795d0, Of::patch }, { 0x89479610, Of::patch }, { 0x89479650, Of::patch }, { 0x89479690, Of::patch },
        { 0x894799a0, Of::patch }, { 0x894799e0, Of::patch }, { 0x89479b70, Of::patch }, { 0x89479bb0, Of::patch },
        { 0x894796d0, Of::zone }, { 0x89479720, Of::zone }, { 0x89479760, Of::zone }, { 0x894797c0, Of::zone },
        { 0x89479810, Of::zone }, { 0x89479860, Of::zone }, { 0x89479920, Of::zone }, { 0x894798a0, Of::cosm },
    };

    Firmware fw;
    FwNote unused[FwMsm::kNotes];
    FwMsm m { fw, unused };
    std::array<FwNote, kNotes> notes;                      // by the note's number
    std::array<int, kNotes> earlier {};                    // and whom each follows, a voice, none -1
    std::array<Ids, kXtKitSlots> par;                      // each slot's patch, and its zones'
    std::array<std::array<Ids, kXtZones>, kXtKitSlots> zpar;
    std::vector<Asked> asked;
    std::function<void(FwNote&, int slot, int zone)> started;   // a note's tone made, before it starts
    long updates = 0;

    uint32_t part(int slot) { return fw.c.rd8(kSlotParts + (uint32_t)slot); }
    static uint32_t partAt(int slot) { return kPartBytes + 8 * (uint32_t)slot; }
    uint32_t keysAt(int slot) { return kKeyStates + 0x24 * part(slot); }
    int slotOf(uint32_t number) {
        for (int s = 0; s < kXtKitSlots; ++s)
            if (part(s) == number) return s;
        return 0;
    }
    bool call(uint32_t at, std::initializer_list<uint32_t> args) {
        if (fw.c.call(at, args, kSp)) return true;
        std::fprintf(stderr, "kit %08x: %s\n", at, fw.c.error().c_str());
        return false;
    }

    // A patch's value, by the part and zone its read object was pointed at: its zone's, or its common
    uint32_t value(const Sh4& c) {
        const int id = (int16_t)c.r[5];
        const bool tagged = (c.r[4] & 0xffff0000u) == kTag;
        const auto slot = (size_t)(tagged ? slotOf((c.r[4] >> 8) & 0xff) : 0);
        const Ids& p = Firmware::zoned(id) && tagged ? zpar[slot][c.r[4] & 0xf] : par[slot];
        const bool cosm = id == 0x3e7 || id == 0x3e8 || (id >= 0x8d0 && id <= 0x954);
        const auto it = p.find(cosm && fw.cosmSection ? id + kCosm2 : id);
        return (uint32_t)(it != p.end() ? it->second : fw.defaultOf(id));
    }
    // one-off: this tag carries the part beside the zone, for a kit's five patches; Firmware's own hooks, the check of
    // one patch, carry the zone alone
    void point(Sh4& s, Of of) {
        const uint32_t zone = of == Of::patch ? 0 : s.r[6] & 0xff;
        if (of == Of::cosm) fw.cosmSection = (int)s.r[7];
        s.wr32(s.r[4] + 4, kTag | (s.r[5] & 0xff) << 8 | zone);
        s.ret(s.r[4]);
    }
    // A tone update asked for (0x894dc2c0), kept with the Modulator as it is now
    void ask(Sh4& s) {
        Asked a { s.r[4], std::vector<uint8_t>(kFwMsmBytes) };
        s.read(kFwMsmObj, a.msm.data(), kFwMsmBytes);
        asked.push_back(std::move(a));
        s.ret(0);
    }
    // A note's block tied to the earlier one's (0x894db830), its tone not started
    void tied(Sh4& s) {
        const uint32_t number = (s.r[4] - kBlocks) / kBlockBytes;
        FwNote& n = notes[number];
        const uint32_t before = s.r[5];                    // the earlier note's block, 0 for none
        earlier[number] = before ? notes[(before - kBlocks) / kBlockBytes].vi : -1;
        n = {};
        n.note = s.rd32(kNoteTable + 4 * number);
        n.BL = s.r[4];
        n.IN = s.rd32(n.note + 0x5c);
        n.TN = s.rd32(n.BL + 0x6bc);
        n.live = true;
        started(n, slotOf(s.rd8(n.BL + 0x6c5)), s.rd8(n.BL + 0x6c6));
    }
    void hook() {
        Sh4& c = fw.c;
        for (const Reader& r : kReaders)
            c.hook(r.at, [this, of = r.of](Sh4& s) { point(s, of); });
        for (uint32_t a : { 0x8947d310u, 0x8947d330u })
            c.hook(a, [this](Sh4& s) { s.ret(value(s)); });
        for (uint32_t a : { FwMsm::kHead, FwMsm::kHeadEnd, FwMsm::kHeld, FwMsm::kSounding })
            c.unhook(a);                                   // the firmware's own, on its own lists
        // the Modulator's tone update: every note of its part, which it keeps by pointer (0x894d72f0 → 0x894d50d0)
        c.hook(FwMsm::kUpdate, [](Sh4& s) {
            s.r[4] = partAt(0);
            s.pc = 0x894d50d0;
        });
        c.hook(0x894dc2c0, [this](Sh4& s) { ask(s); });
        c.hook(0x894db830, [this](Sh4& s) { tied(s); });
    }
    // The pool as at boot: every note free, by its number; the four lists' heads each on itself
    void pool() {
        Sh4& c = fw.c;
        for (uint32_t l = 0; l < 4; ++l) {
            const uint32_t head = kHeads + 0x40 * l;
            c.wr32(kLists + 4 * l, head);
            c.wr32(head + 0x14, head);
            c.wr32(head + 0x18, head);
        }
        const uint32_t free = c.rd32(kLists + 4);
        for (uint32_t i = 0; i < kNotes; ++i) {
            const uint32_t n = c.rd32(kNoteTable + 4 * i);
            const uint32_t last = c.rd32(free + 0x14);
            c.write(n, std::vector<uint8_t>(0x60, 0).data(), 0x60);
            c.wr8(n + 0xc, (uint8_t)i);                    // its place in the tone task's list, and its blocks'
            c.wr8(n + 0x40, (uint8_t)i);
            c.wr8(n + 0x2c, 2);
            c.wr32(n + 0x44, 0x894d58a0);                  // [FW 0x894d5ae4] what a free note does as it's taken: nothing
            c.wr32(n + 0x14, last);
            c.wr32(n + 0x18, free);
            c.wr32(last + 0x18, n);
            c.wr32(free + 0x14, n);
        }
        const float plenty = 1e9f;                         // no note is stopped for the processor's time
        uint32_t bits = 0;
        std::memcpy(&bits, &plenty, 4);
        c.wr32(kBudget, bits);
        c.wr32(kBudget + 4, 0);
    }
    bool open(const char* rom, bool kit) {
        fw.par = par[0];
        fw.cosmBuf = kRam + 0x1000000;                     // the COSMs' buffers, as xt_tone's cases have them
        if (!fw.open(rom) || !m.begin()) return false;
        hook();
        pool();
        fw.c.wr8(kModeByte, kit ? 1 : 0);
        for (int s = 0; s < kXtKitSlots; ++s) {
            fw.c.wr8(partAt(s), (uint8_t)part(s));
            fw.c.wr32(keysAt(s), kN);
            if (!call(0x894d6420, { keysAt(s) })) return false;
        }
        return true;
    }

    // The updates asked for, each with the Modulator as it stood
    bool run() {
        if (asked.empty()) return true;
        std::vector<uint8_t> now(kFwMsmBytes);
        fw.c.read(kFwMsmObj, now.data(), kFwMsmBytes);
        std::vector<Asked> due;
        due.swap(asked);
        for (const Asked& a : due) {
            ++updates;
            fw.c.write(kFwMsmObj, a.msm.data(), kFwMsmBytes);
            if (!call(0x894dc0b0, { a.note })) return false;
        }
        fw.c.write(kFwMsmObj, now.data(), kFwMsmBytes);
        return true;
    }
    bool act(uint32_t at, std::initializer_list<uint32_t> args) { return call(at, args) && run(); }

    // The channel's note-on, then each part's, as the dispatch goes through them (0x894d6de0)
    bool noteOn(int slots, int key, int vel) {
        bool ok = act(0x894d5ef0, { kN, (uint32_t)key, (uint32_t)vel });
        for (int s = 0; ok && s < slots; ++s) ok = act(0x894dbcb0, { partAt(s), kN, partAt(s), (uint32_t)key });
        return ok;
    }
    // And the note-off (0x894d6e70): each part's, then the release of the key's notes and its two counts
    bool noteOff(int slots, int key, int vel) {
        bool ok = act(0x894d5f50, { kN, (uint32_t)key, (uint32_t)vel });
        for (int s = 0; ok && s < slots; ++s) ok = act(0x894dbea0, { partAt(s), kN, partAt(s) });
        if (!ok || !act(0x894d4e60, { kN })) return false;
        const uint32_t on = kN + 0x1c + (uint32_t)key, off = kN + 0x9c + (uint32_t)key;
        if (fw.c.rd8(on) != fw.c.rd8(off)) return true;
        fw.c.wr8(on, 0);
        fw.c.wr8(off, 0);
        return true;
    }
    // A mode message's reset: the channel's held keys (0x894d6040) and each part's key state (0x894d6f80)
    bool keysCleared(int slots) {
        for (int s = 0; s < slots; ++s)
            for (uint32_t held : { 0x1bu, 0x1du, 0x21u, 0x23u }) fw.c.wr8(keysAt(s) + held, 0);
        return act(0x894d6040, { kN });
    }
    // Every note of the channel (0x894d7760's, as any controller's), or of one part (0x894d50d0)
    bool updateAll() { return act(0x894d4fe0, { fw.c.rd32(kN) }); }
    bool updatePart(int slot) { return act(0x894d50d0, { partAt(slot) }); }
    // The tables of every part, and the system's (Firmware::updatePatch, part 0's)
    bool tables(int slots) {
        fw.par = par[0];
        bool ok = fw.updatePatch();
        for (int s = 1; ok && s < slots; ++s) ok = call(0x894dfe10, { part(s) });
        return ok;
    }
    void bend(int value) { fw.c.wr16(fw.c.rd32(kN), (uint16_t)value); }   // the channel's bender, 14 bits
};
