// xt_vc2chord's two sides: see Vc2ChordMemoryCheck.h (v808).  Every address is rom.4's.
#ifdef XT_VC2CHORD_MAIN
#include "Vc2ChordMemoryCheck.h"
#include "Vc2PatchStore.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {
constexpr uint32_t kObject = 0x899500dcu, kObjectBytes = 0xd40u, kCurrent = 0x899529c8u;
// rom.4's two others of the class, given each patch's settings too; no key reaches them, so they only have to stand
constexpr uint32_t kIdleObjects[] = { 0x89950e34u, 0x89951bfcu }, kMakeBase = 0x893034f0u;
constexpr uint32_t kRouter =0x89953960u, kRouterBytes = 0x190u, kKeyboard = 0x89953c88u;
constexpr uint32_t kChordTable = 0x89950018u, kSystemStore = 0x89961250u, kParts = 0x8950d8e0u;
constexpr uint32_t kTimerWords[] = { 0x8992e328u, 0x8992e32cu, 0x8992e2f8u };   // the timers' list, count; the group
constexpr uint32_t kTimerNow = 0x8992e32cu, kTimerDue = 0x8992e330u;
constexpr uint32_t kTask = 0x8994fe60u, kStepFlag = 0x200u;
// one-off: rom.4's addresses of this object, a list like any check's but none of its values another's
constexpr uint32_t kMakeObject = 0x89304990u, kMakeRouter = 0x89307a80u, kKeyOn = 0x89307c10u, kKeyOff = 0x89307d00u;
constexpr uint32_t kPedal = 0x89303980u, kAdvance = 0x8930f140u, kStep = 0x893024d0u, kTell = 0x89314d90u;
constexpr uint32_t kPatch = 0x8930d610u, kSystem = 0x8930d170u, kChords = 0x893045c0u, kGrid = 0x8930d340u;
constexpr uint32_t kModeWord = 0x899540fcu;
constexpr uint32_t kEventSets[] = { 0x89301830u, 0x89301840u };
// Answered with nothing: the event's clear; the keyboard's channel and transpose given the mode, and the mode's own
// change; the pressed key's way to the panel
constexpr uint32_t kQuiet[] = { 0x89301850u, 0x8930b590u, 0x8930b5d0u, 0x8930b5e0u, 0x8930b8c0u, 0x8930d4a0u,
                                0x89307d60u };
constexpr uint32_t kScratch = kVc2Args, kMode = kVc2Args + 0x100u, kStoreAt = 0x8C100000u;
constexpr uint8_t kPanelSource = 6;      // a key's source the router doesn't send on
constexpr uint32_t kChordSource = 3;     // the chord memory's messages'
constexpr uint32_t kNodes = 0x110u, kEnds = 0x734u, kNodeBytes = 12u;
constexpr long kSaid = 40;

struct Field {
    const char* name;
    uint32_t at;
    int bytes;
    int64_t want;
};
} // namespace

void Vc2ChordCheck::hooks() {
    fw.cpu.hook(kTell, [this](Sh4& c) {
        sent_.push_back(c.rd32(c.r[5]));
        c.ret(0);
    });
    for (const uint32_t at : kEventSets)
        fw.cpu.hook(at, [this](Sh4& c) {
            stepDue_ = stepDue_ || (c.r[4] == kTask && (c.r[5] & kStepFlag) != 0);
            c.ret(0);
        });
    for (const uint32_t at : kQuiet) fw.cpu.hook(at, [](Sh4& c) { c.ret(0); });
}

void Vc2ChordCheck::call(uint32_t at, std::initializer_list<uint32_t> args) {
    if (!failed_.empty() || fw.call(at, args)) return;
    char name[16];
    std::snprintf(name, sizeof name, "%08x: ", at);
    failed_ = name + fw.cpu.error();
}

void Vc2ChordCheck::begin(int channel) {
    for (const uint32_t at : kTimerWords) fw.cpu.wr32(at, 0);
    fw.cpu.wr32(kTimerDue, static_cast<uint32_t>(XtArpeggio::kNever));
    const std::vector<uint8_t> zero(kObjectBytes, 0);
    fw.cpu.write(kObject, zero.data(), kObjectBytes);
    fw.cpu.write(kRouter, zero.data(), kRouterBytes);
    fw.cpu.wr32(kSystemStore, Vc2System::kDAt);
    fw.cpu.wr32(kSystemStore + 4, Vc2System::kRecordAt);
    fw.cpu.wr32(kModeWord, kMode);
    fw.cpu.wr32(kCurrent, kObject);
    const uint32_t part = fw.cpu.rd32(kParts);
    fw.cpu.wr8(part, 1);
    fw.cpu.wr32(part + 8, kStoreAt);
    fw.cpu.wr8(kKeyboard + 0x2, 1);
    fw.cpu.wr8(kKeyboard + 0xc, static_cast<uint8_t>(channel));
    fw.cpu.wr8(kKeyboard + 0xe, 0xff);   // no second zone
    sent_.clear();
    failed_.clear();
    stepDue_ = false;
    for (const uint32_t at : kIdleObjects) {
        fw.cpu.write(at, zero.data(), kObjectBytes);
        call(kMakeBase, { at });
    }
    call(kMakeObject, { kObject });
    port = Vc2ChordMemory();
    port.setChannel(channel);
    call(kMakeRouter, { kRouter });
    systemWritten();
    patchGiven();
    systemGiven();
}

void Vc2ChordCheck::ask(bool patch) {
    const Vc2ChordAsked a = vc2ChordAsked(store, system);
    if (patch) port.stop();
    port.setSettings(a.settings);
    port.setPattern(a.pattern);
    port.chords = a.chords;
    port.patchCategory = a.patchCategory;
}

void Vc2ChordCheck::patchGiven() {
    fw.cpu.write(kStoreAt, store.data(), store.size());
    call(kPatch, { kScratch, 0 });
    ask(true);
    compare(true);
}

// The areas, and the Switch and Hold read from them
void Vc2ChordCheck::systemWritten() {
    for (const Vc2System::Area& a : Vc2System::kAreas)
        fw.cpu.write(a.at, system.bytes.data() + a.from, static_cast<size_t>(a.size));
    call(kSystem, { kScratch, 0 });
}

void Vc2ChordCheck::systemGiven() {
    systemWritten();
    call(kGrid, { kScratch });
    call(kChords, { kChordTable });
    ask(false);
    compare(true);
}

void Vc2ChordCheck::route(uint32_t at, int status, int key, int velocity) {
    const uint8_t m[4] = { static_cast<uint8_t>(status), static_cast<uint8_t>(key), static_cast<uint8_t>(velocity),
                           kPanelSource };
    fw.cpu.write(kScratch, m, sizeof m);
    call(at, { kRouter, kScratch });
}

void Vc2ChordCheck::press(int key, int velocity) {
    route(kKeyOn, 0x90, key, velocity);
    port.press(key, velocity);
    compare(true);
}

void Vc2ChordCheck::release(int key) {
    route(kKeyOff, 0x80, key, 64);
    port.release(key);
    compare(true);
}

void Vc2ChordCheck::pedal(int value) {
    call(kPedal, { kObject, static_cast<uint32_t>(value) });
    port.pedal(value);
    compare(true);
}

// The fields are compared after a tick only when a step ran on either side
void Vc2ChordCheck::tick(int32_t ticks) {
    const int32_t fired = port.fired, before = port.next;
    call(kAdvance, { static_cast<uint32_t>(ticks) });
    const bool ran = stepDue_;
    if (stepDue_ && static_cast<int32_t>(fw.cpu.rd32(kObject + 0x104)) < XtArpeggio::kNever) call(kStep, { kObject });
    stepDue_ = false;
    port.tick(ticks);
    compare(ran || port.fired != fired || port.next != before);
}

// ─── The comparisons ─────────────────────────────────────────────────────────

void Vc2ChordCheck::same(const char* what, uint32_t got, int64_t want, int bytes) {
    const uint32_t mask = bytes == 4 ? ~0u : (1u << (8 * bytes)) - 1u;
    ++values;
    if (got == (static_cast<uint32_t>(want) & mask)) return;
    if (first && different < kSaid)
        std::printf("  %s, op %ld: %s: rom.4 %d, port %d\n", where.c_str(), ops, what, static_cast<int>(got),
                    static_cast<int>(want));
    ++different;
}

void Vc2ChordCheck::compare(bool fields) {
    ++ops;
    if (!failed_.empty()) {
        same(("rom.4's call: " + failed_).c_str(), 0, 1, 4);
        failed_.clear();
    }
    messagesAlike();
    same("the ticks", fw.cpu.rd32(kTimerNow), port.now, 4);
    if (!fields) return;
    fieldsAlike();
    nodesAlike();
}

void Vc2ChordCheck::messagesAlike() {
    const auto count = static_cast<size_t>(port.eventCount());
    messages += static_cast<long>(count);
    same("how many messages", static_cast<uint32_t>(sent_.size()), static_cast<int64_t>(count), 4);
    for (size_t i = 0; i < std::min(count, sent_.size()); ++i) {
        const XtArpEvent& e = port.events()[i];
        same("a message", sent_[i], e.status | e.d1 << 8 | e.d2 << 16 | static_cast<int64_t>(kChordSource) << 24, 4);
    }
    sent_.clear();
    port.clearEvents();
}

void Vc2ChordCheck::fieldsAlike() {
    const Vc2ChordMemory& a = port;
    const Field fields[] = {
        { "the timer's time", 0x08, 4, a.due },        { "fired at", 0x0c, 4, a.fired },
        { "the place", 0x1c, 4, a.pos },               { "the start", 0x20, 4, a.base },
        { "the shuffle's rate", 0x30, 1, a.shuffleRate }, { "its resolution", 0x31, 1, a.shuffleRes },
        { "the timer's mode", 0xaa, 1, a.timerMode },  { "Hold", 0xac, 1, a.hold },
        { "Motif", 0xad, 1, a.motif },                 { "Shuffle Rate", 0xae, 1, a.rate },
        { "Shuffle Resolution", 0xaf, 1, a.res },      { "Duration", 0xb0, 1, a.duration },
        { "Grid", 0xb1, 1, a.grid },                   { "End Point", 0xb2, 1, a.endPoint },
        { "Octave Range", 0xb3, 1, a.octaveRange },    { "Keyboard Velocity", 0xb4, 1, a.keyVelocity },
        { "the channel", 0xbc, 1, a.channel },         { "the last note", 0xbe, 1, a.lastNote },
        { "the last velocity", 0xbf, 1, a.lastVelocity }, { "the octave", 0xc0, 1, a.octave },
        { "the direction", 0xc1, 1, a.direction },     { "the pedal", 0xce, 1, a.pedalValue },
        { "the step", 0xe4, 1, a.step },               { "the line", 0xe5, 1, a.line },
        { "started", 0xe6, 1, a.started },             { "the chord's next note", 0xfb, 1, a.chordNote },
        { "the chord's key", 0xfc, 1, a.chordKey },    { "the next step", 0x104, 4, a.next },
        { "the step's time", 0x108, 4, a.nominal },    { "the current key", 0x724, 1, a.curKey },
        { "the notes sounding", 0x725, 1, a.soundingCount }, { "the Switch", 0xd3c, 1, a.on },
    };
    for (const Field& f : fields) {
        const uint32_t at = kObject + f.at;
        same(f.name, f.bytes == 1 ? fw.cpu.rd8(at) : fw.cpu.rd32(at), f.want, f.bytes);
    }
    for (uint32_t k = 0; k < XtArpeggio::kShuffle; ++k)
        same("the shuffle", fw.cpu.rd8(kObject + 0x32 + k), a.shuffle[k], 1);
    for (uint32_t w = 0; w < 8; ++w) {
        same("the keys held", fw.cpu.rd16(kObject + 0xd0 + 2 * w), a.held[w], 2);
        same("the notes' bits", fw.cpu.rd16(kObject + 0x710 + 2 * w), a.sounding[w], 2);
        same("the router's keys", fw.cpu.rd16(kRouter + 0x80 + 2 * w), a.down[w], 2);
    }
}

// The keys' and the notes' lists, a link as the address of the node the port's names
void Vc2ChordCheck::nodesAlike() {
    const auto key = [](int k) { return k < 0 ? 0 : static_cast<int64_t>(kObject + kNodes) + kNodeBytes * k; };
    const auto end = [](int n) { return n < 0 ? 0 : static_cast<int64_t>(kObject + kEnds) + kNodeBytes * n; };
    same("the first key", fw.cpu.rd32(kObject + 0x10c), key(port.keyHead), 4);
    same("the current key's node", fw.cpu.rd32(kObject + 0x728), key(port.curNode), 4);
    same("the first note to end", fw.cpu.rd32(kObject + 0x730), end(port.offHead), 4);
    for (int k = 0; k < XtArpeggio::kKeys; ++k) {
        const auto at = static_cast<uint32_t>(key(k)), off = static_cast<uint32_t>(end(k));
        const XtArpKeyNode& n = port.keys[k];
        const XtArpOffNode& o = port.offs[k];
        same("a key's velocity", fw.cpu.rd8(at + 1), n.vel, 1);
        same("a note's channel", fw.cpu.rd8(off), o.ch, 1);
        same("a note's end", fw.cpu.rd32(off + 4), o.time, 4);
        if (n.vel != 0) same("a key's next", fw.cpu.rd32(at + 8), key(n.next), 4);
        if (n.vel != 0) same("a key's before", fw.cpu.rd32(at + 4), key(n.prev), 4);
        if (o.time != XtArpeggio::kNever) same("a note's next", fw.cpu.rd32(off + 8), end(o.next), 4);
    }
}
#endif
