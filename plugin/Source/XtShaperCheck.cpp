// xt_shaper (XT_SHAPER_MAIN; v743; HARDWARE_FIRMWARE.md {#sound-shaper}): Sound Shaper against rom.2 in the
// interpreter.  A setup's bytes put where the XT reads a template's: the controls its own routines assign from them,
// what it calls the knobs named by the OSC's wave, and the Virtual Pad's window made from it, touched, dragged and let
// go, what it sends the patch and what its pads hold after each compared with XtShaper's and XtShaperPad's.  Setups are
// drawn at random and, with the update's file, each template's own.
//   xt_shaper <rom> [cases] [seed] [V-SynthXT.rom]: the update where the user's was unpacked, when none is named
#ifdef XT_SHAPER_MAIN
#include "XtArgs.h"
#include "XtFirmware.h"
#include "XtFwPart0.h"
#include "XtShaperPad.h"
#include "XtUpdateFile.h"
#include <filesystem>
#include <random>

namespace {
constexpr uint32_t kSetupAt = 0x89965a6a, kControls = 0x8996596c;     // a template's bytes; what they assign
constexpr uint32_t kAssignKnob = 0x8936f9a0, kAssignSwitch = 0x8936fa60, kWaveKind = 0x8937cc80;
constexpr uint32_t kKnobName = 0x8936fb20, kPadsOn = 0x8936fc80, kPadsOnAt = 0xf4;
constexpr uint32_t kKnobAt = 0x92, kSwitchAt = 0xc2, kAssigned = 6;   // ID, value, line, each a word
constexpr uint32_t kMakeWindow = 0x893bf210, kDown = 0x893bfc60, kMove = 0x893bfd40, kUp = 0x893bfc30;
constexpr uint32_t kPatch = 0x89968728, kGet = 0x8937a7c0, kSet = 0x8937cf40, kPadOn = 0x89376930;
constexpr uint32_t kDrawn = 0x8985f888, kWindowQuiet[] = { 0x893770b0, 0x89376950, 0x893729a0 };
constexpr uint32_t kWindow = xtfw::kSamp + 0x10000, kTable = kWindow + 0x1000, kNothing = kWindow + 0x3000;
constexpr uint32_t kNew = 0x89310680, kPads = kWindow + 0x4000;       // operator new, and where its two pads go
constexpr uint32_t kPoint = xtfw::kInfo, kFirstButton = 10;
constexpr int kWaveIds[2][2] = { { 0x2b1, 0x30e }, { 0x2e5, 0x311 } };   // an OSC's Waveform and Sub OSC Octave
constexpr int kGesturesACase = 12, kMovesAGesture = 12, kSaid = 20;

using Sends = std::vector<std::array<int, 3>>;   // ID, line, value

class ShaperFw : public xtfw::Part0 {
public:
    std::array<bool, kXtShaperPads> on {};
    Sends sent;

    explicit ShaperFw(const std::string& rom) : Part0(rom) {
        if (!m.ok) return;
        for (const uint32_t a : kWindowQuiet) answerNothing(a);
        answerNothing(kNothing);
        m.cpu.hook(kNew, [this](Sh4& c) { c.ret(kPads + 0x100 * made_++); });
        m.cpu.hook(kPadOn, [this](Sh4& c) { c.ret(on[c.r[4] - kFirstButton] ? 1 : 0); });
    }
    void setup(const std::vector<uint8_t>& bytes) {
        m.cpu.write(kSetupAt, bytes.data(), bytes.size());
        for (uint32_t i = 0; i < kXtShaperControls; ++i) {
            call(kAssignKnob, { kControls, i });
            call(kAssignSwitch, { kControls, i });
        }
    }
    int assigned(uint32_t kind, size_t i) { return signedAt(controlAt(kind, i)); }
    int line(uint32_t kind, size_t i) { return signedAt(controlAt(kind, i) + 4); }
    int waveKind(size_t osc) { return answer(kWaveKind, { kPatch, static_cast<uint32_t>(osc) }) & 0xff; }
    // A knob's name as the XT writes it: a line's break a space, the spaces around it gone
    std::string name(size_t knob) {
        std::string s;
        uint32_t at = static_cast<uint32_t>(answer(kKnobName, { kControls, static_cast<uint32_t>(knob) }));
        for (; m.cpu.rd8(at) != 0; ++at) s += m.cpu.rd8(at) == '\n' ? ' ' : static_cast<char>(m.cpu.rd8(at));
        s.erase(0, s.find_first_not_of(' '));
        return s.substr(0, s.find_last_not_of(' ') + 1);
    }
    std::array<int, kXtShaperPads> padsOn() {
        call(kPadsOn, { kControls });
        return { signedAt(kControls + kPadsOnAt), signedAt(kControls + kPadsOnAt + 4) };
    }
    int value(int id, int line) {
        return answer(kGet, { kPatch, static_cast<uint32_t>(id), 0xffffffffu, static_cast<uint32_t>(line) });
    }
    // The window made as the XT opens it, its drawing left out; what it sends the patch kept
    void window() {
        m.cpu.wr32(kWindow + 0x18, kTable);
        m.cpu.wr32(kTable + 0x258, 0);
        m.cpu.wr32(kTable + 0x260, kNothing);
        made_ = 0;
        call(kMakeWindow, { kWindow });
        m.cpu.wr32(kDrawn, 1);   // its making clears it
        m.cpu.hook(kSet, [this](Sh4& c) {
            sent.push_back({ static_cast<int16_t>(c.r[5]), static_cast<int16_t>(c.r[7]),
                             static_cast<int16_t>(c.rd32(c.r[15])) });
            c.ret(0);
        });
    }
    void closed() { m.cpu.unhook(kSet); }
    void point(uint32_t what, XtShaperPoint p) {
        m.cpu.wr16(kPoint, static_cast<uint16_t>(p.x));
        m.cpu.wr16(kPoint + 2, static_cast<uint16_t>(p.y));
        call(what, { kWindow, kPoint });
    }
    // A pad's X, Y and whether it's held
    std::array<int, 3> held(size_t pad) {
        const uint32_t at = m.cpu.rd32(kWindow + 0x20 + 4 * static_cast<uint32_t>(pad));
        return { signedAt(at + 0x34), signedAt(at + 0x36), m.cpu.rd32(at) != 0 ? 1 : 0 };
    }

private:
    uint32_t made_ = 0;
    static uint32_t controlAt(uint32_t kind, size_t i) {
        return kControls + kind + kAssigned * static_cast<uint32_t>(i);
    }
    int signedAt(uint32_t at) { return static_cast<int16_t>(m.cpu.rd16(at)); }
    int answer(uint32_t at, std::initializer_list<uint32_t> args) {
        call(at, args);
        return static_cast<int>(m.cpu.r[0]);
    }
};

struct ShaperTally {
    long compared = 0, different = 0;
    bool first = false;
    void operator()(long n, const char* what, int fw, int port) {
        ++compared;
        if (fw != port && ++different <= kSaid && first)
            std::printf("case %ld, %s: firmware %d, port %d\n", n, what, fw, port);
    }
};

struct ShaperCase {
    ShaperFw& fw;
    const XtShaperLists& lists;
    std::mt19937& r;
    ShaperTally& tally;
    long n = 0;
    int pick(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(r); }

    // Each list's rows in turn, one past either end too, then any
    std::vector<uint8_t> drawn(int number) {
        std::vector<uint8_t> b(kXtShaperBytes);
        const auto put = [&b](size_t at, int v) {
            b[at] = static_cast<uint8_t>(v);
            b[at + 1] = static_cast<uint8_t>(v >> 8);
        };
        for (size_t i = 0; i < kXtShaperControls; ++i) {
            const int next = number * kXtShaperControls + static_cast<int>(i) - 1;
            const auto row = [&](size_t rows) {
                const int past = static_cast<int>(rows);
                return next <= past ? next : pick(-2, past + 1);
            };
            put(2 * i, row(lists.knobs.size()));
            put(0x10 + 2 * i, row(lists.switches.size()));
        }
        for (size_t at = 0x20; at < 0x24; ++at) b[at] = static_cast<uint8_t>(pick(-1, kXtShaperControls - 1));
        for (size_t at = 0x24; at < 0x34; at += 2) put(at, pick(-128, 127));
        for (size_t at = 0x34; at < kXtShaperBytes; at += 2) put(at, pick(-1, 2));
        return b;
    }
    void assigned(const XtShaperSetup& s) {
        for (size_t i = 0; i < s.knobs.size(); ++i) {
            const XtShaperControl& k = lists.knobs[static_cast<size_t>(s.knobs[i])];
            const XtShaperControl& w = lists.switches[static_cast<size_t>(s.switches[i])];
            tally(n, "a knob", fw.assigned(kKnobAt, i), k.id);
            tally(n, "a knob's line", fw.line(kKnobAt, i), k.line.value_or(-1));
            tally(n, "a switch", fw.assigned(kSwitchAt, i), w.id);
            tally(n, "a switch's line", fw.line(kSwitchAt, i), w.line.value_or(-1));
        }
    }
    void waveKinds(const XtShaperSetup& s) {
        std::array<int, 2> kinds {};
        for (size_t osc = 0; osc < std::size(kWaveIds); ++osc) {
            const int waveform = pick(0, 13), octave = pick(0, 2);
            fw.set(kWaveIds[osc][0], -1, waveform);
            fw.set(kWaveIds[osc][1], -1, octave);
            kinds[osc] = xtShaperWaveKind(waveform, octave);
            tally(n, "a wave's kind", fw.waveKind(osc), kinds[osc]);
        }
        for (size_t i = 0; i < s.knobs.size(); ++i)
            tally(n, "a knob's name", 1, fw.name(i) == xtShaperLabel(lists, s.knobs[i], kinds) ? 1 : 0);
    }
    // A knob the pad moves; none for no assign, which the firmware sends nowhere
    const XtShaperControl* moved(const XtShaperSetup& s, std::optional<int> knob) const {
        if (!knob) return nullptr;
        const XtShaperControl& c = lists.knobs[static_cast<size_t>(s.knobs[static_cast<size_t>(*knob)])];
        return c.id == kXtShaperNoAssign ? nullptr : &c;
    }
    int valueOf(const XtShaperSetup& s, std::optional<int> knob) {
        const XtShaperControl* c = moved(s, knob);
        return c ? static_cast<int16_t>(fw.value(c->id, c->line.value_or(-1))) : 0;
    }
    Sends sentBy(const XtShaperSetup& s, const XtShaperPads::Sent& sent) const {
        Sends out;
        const auto one = [&](std::optional<int> knob, std::optional<int> v) {
            const XtShaperControl* c = moved(s, knob);
            if (c && v) out.push_back({ c->id, c->line.value_or(-1), *v });
        };
        for (size_t i = 0; i < sent.size(); ++i) {   // Y first [FW 0x893bedb0]
            one(s.pads[i].y, sent[i].y);
            one(s.pads[i].x, sent[i].x);
        }
        return out;
    }
    void compare(const XtShaperSetup& s, const XtShaperPads& pads, const XtShaperPads::Sent& sent) {
        std::erase_if(fw.sent, [](const auto& a) { return a[0] == kXtShaperNoAssign; });
        const Sends mine = sentBy(s, sent);
        tally(n, "how many values are sent", static_cast<int>(fw.sent.size()), static_cast<int>(mine.size()));
        for (size_t i = 0; i < std::min(mine.size(), fw.sent.size()); ++i)
            for (size_t k = 0; k < mine[i].size(); ++k) tally(n, "what's sent", fw.sent[i][k], mine[i][k]);
        for (size_t i = 0; i < pads.pad.size(); ++i) {
            const std::array<int, 3> port { pads.pad[i].x(), pads.pad[i].y(), pads.pad[i].held() ? 1 : 0 };
            const std::array<int, 3> held = fw.held(i);
            for (size_t k = 0; k < port.size(); ++k) tally(n, "what a pad holds", held[k], port[k]);
        }
        fw.sent.clear();
    }
    void window(const XtShaperSetup& s) {
        XtShaperPads pads;
        for (size_t i = 0; i < pads.pad.size(); ++i)
            pads.pad[i] = { s.pads[i], static_cast<int>(i), valueOf(s, s.pads[i].x), valueOf(s, s.pads[i].y) };
        fw.window();
        for (int g = 0; g < kGesturesACase && fw.ok(); ++g) {
            for (size_t i = 0; i < pads.on.size(); ++i) fw.on[i] = pads.on[i] = pick(0, 1) == 1;
            XtShaperPoint p { pick(-4, kXtShaperPadW + 4), pick(-4, kXtShaperPadH + 4) };
            fw.point(kDown, p);
            compare(s, pads, pads.down(p));
            for (int d = 0; d < kMovesAGesture; ++d) {
                p = { p.x + pick(-30, 30), p.y + pick(-30, 30) };
                fw.point(kMove, p);
                compare(s, pads, pads.move(p));
            }
            fw.point(kUp, p);
            pads.up();
            compare(s, pads, {});
        }
        fw.closed();
    }
    void run(const std::vector<uint8_t>& bytes) {
        fw.setup(bytes);
        const std::optional<XtShaperSetup> s = xtShaperSetup(bytes);
        tally(n, "a setup read", 1, s ? 1 : 0);
        if (!s) return;
        assigned(*s);
        waveKinds(*s);
        const auto on = fw.padsOn();
        for (size_t i = 0; i < on.size(); ++i) tally(n, "a pad's switch", on[i], s->pads[i].on ? 1 : 0);
        window(*s);
    }
};

// Each template's setup, from the update
std::vector<std::vector<uint8_t>> setupsIn(const std::string& path) {
    XtUpdateFile update;
    std::string why;
    if (!update.open(path, &why)) std::printf("%s: %s\n", path.c_str(), why.c_str());
    std::vector<std::vector<uint8_t>> all;
    for (const XtUpdateFile::File& f : update.drive())
        if (f.path.ends_with(".ssp")) all.push_back(update.read(f));
    return all;
}
} // namespace

int main(int argc, char** argv) {
    const auto args = xtHarnessArgs(argc, argv, "xt_shaper", 100, "XT_SHAPER_FIRST", "XT_SHAPER_STOP");
    if (!args) return 2;
    XtShaperLists lists;
    std::string why;
    ShaperFw fw(args->rom);
    const uint8_t none = 0;
    std::vector<uint8_t> blank;
    if (!fw.ok() || !xtFwOpen(args->rom) || !xtFwPatchStore(&none, 0, blank)
        || !xtShaperLists(args->rom, lists, &why)) {
        std::printf("no patch or no lists: %s\n", why.c_str());
        return 1;
    }
    const std::filesystem::path firmware = std::filesystem::path(args->rom).parent_path().parent_path();
    const auto beside = firmware / "extracted/VSYNTHXTv202/Update Files/V-SynthXT.rom";
    const auto setups = setupsIn(argc > 4 ? argv[4] : beside.string());
    std::mt19937 r(args->seed);
    ShaperTally tally { 0, 0, args->first };
    ShaperCase c { fw, lists, r, tally };
    const long all = static_cast<long>(setups.size()) + args->cases;
    for (; c.n < all && fw.ok() && !(args->stop && tally.different); ++c.n) {
        fw.load(blank);
        const size_t i = static_cast<size_t>(c.n);
        c.run(i < setups.size() ? setups[i] : c.drawn(static_cast<int>(i - setups.size())));
    }
    if (!fw.ok()) std::printf("a routine failed: %s\n", fw.failed.c_str());
    std::printf("%zu templates, %ld cases, %ld values\nxt_shaper: %ld different\n", setups.size(), c.n,
                tally.compared, tally.different);
    return tally.different || !fw.ok() ? 1 : 0;
}
#endif
