// Sound Shaper's lists and setups: see XtShaper.h (v743).
#include "XtShaper.h"
#include "XtFiles.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>

namespace {
// [FW] rom.2's lists, 12 bytes a row: the ID, the name's address, the label's.  Those in its .data are read from the
// copy the startup makes it from [FW 0x89834018 to 0x8985858c]
constexpr uint32_t kBase = 0x89300000, kDataRam = 0x8985858c, kDataRom = 0x89834018;
constexpr uint32_t kKnobs = 0x89859f7c, kSwitches = 0x8985afd8, kRow = 12;       // [FW 0x8936fa50, 0x8936fcc4]
constexpr int kKnobRows = 0x15d, kSwitchRows = 0x51;                             // [FW 0x8936f9a0, 0x8936fa60]
constexpr uint32_t kMfx = 0x8976c03a, kChorus = 0x8976bfea, kReverb = 0x8976c00e;           // [FW 0x893b9240]
constexpr uint32_t kMfxNames = 0x8985e98c, kReverbNames = 0x8985e934;                       // [FW 0x893b8cc0]
constexpr int kMfxTypes = 42, kChorusTypes = 9, kReverbTypes = 11, kReverbSend = 0x2a2;

// Rows whose control is of COSM 1 or of COSM 2 [FW 0x8936f9a0, 0x8936fa60]
struct Lines {
    int first1, last1, first2, last2;
    std::optional<int> of(int row) const {
        if (row >= first1 && row <= last1) return 0;
        if (row >= first2 && row <= last2) return 1;
        return std::nullopt;
    }
};
constexpr Lines kKnobLines { 0x63, 0xc9, 0xd7, 0x13d }, kSwitchLines { 0x25, 0x32, 0x37, 0x44 };

struct Named {
    int row, osc;
    uint32_t labels;
};
constexpr std::array<Named, 4> kByWave { { { 0x13, 0, 0x8985b3a4 }, { 0x22, 0, 0x8985b3c0 },      // [FW 0x8936fb20]
                                           { 0x41, 1, 0x8985b3dc }, { 0x50, 1, 0x8985b3f8 } } };

class ShaperImage {
public:
    explicit ShaperImage(const std::string& path) {
        std::ifstream f(path, std::ios::binary);
        d_.assign(std::istreambuf_iterator<char>(f), {});
    }
    int half(uint32_t at) const { return static_cast<int16_t>(number<uint16_t>(at)); }
    // The name whose address is at `at`: a line's break a space, the spaces around it gone
    std::string name(uint32_t at) const {
        std::string s;
        for (uint32_t c = number<uint32_t>(at); byte(c) != 0; ++c) s += byte(c) == '\n' ? ' ' : byte(c);
        const size_t from = s.find_first_not_of(' ');
        return from == std::string::npos ? std::string() : s.substr(from, s.find_last_not_of(' ') - from + 1);
    }

private:
    std::vector<uint8_t> d_;
    static size_t place(uint32_t at) { return (at >= kDataRam ? at - kDataRam + kDataRom : at) - kBase; }
    char byte(uint32_t at) const { return static_cast<char>(number<uint8_t>(at)); }
    template <class T>
    T number(uint32_t at) const {
        T v = 0;
        if (at >= kBase && place(at) + sizeof v <= d_.size()) std::memcpy(&v, &d_[place(at)], sizeof v);
        return v;
    }
};

std::vector<XtShaperControl> controlRows(const ShaperImage& rom, uint32_t at, int rows, const Lines& lines) {
    std::vector<XtShaperControl> list;
    for (int i = 0; i < rows; ++i, at += kRow)
        list.push_back({ rom.half(at), lines.of(i), rom.name(at + 4), rom.name(at + 8) });
    return list;
}

// `count` IDs a Type, `names` theirs by Type or none
std::vector<XtShaperEffect> effectRows(const ShaperImage& rom, uint32_t at, int types, uint32_t count,
                                       std::optional<uint32_t> names) {
    std::vector<XtShaperEffect> list(static_cast<size_t>(types));
    uint32_t n = 0;
    for (XtShaperEffect& e : list)
        for (uint32_t k = 0; k < count; ++k, ++n) {
            e.ids[k] = rom.half(at + 2 * n);
            if (names) e.names[k] = rom.name(*names + 4 * n);
        }
    return list;
}
} // namespace

bool xtShaperLists(const std::string& rom, XtShaperLists& out, std::string* why) {
    const ShaperImage image(rom);
    out.knobs = controlRows(image, kKnobs, kKnobRows, kKnobLines);
    out.switches = controlRows(image, kSwitches, kSwitchRows, kSwitchLines);
    if (out.knobs[0].id != kXtShaperNoAssign || out.switches[0].id != kXtShaperNoAssign)
        return xtfile::fail(why, "the firmware image holds no Sound Shaper");
    out.mfx = effectRows(image, kMfx, kMfxTypes, 3, kMfxNames);
    out.chorus = effectRows(image, kChorus, kChorusTypes, 2, std::nullopt);
    for (XtShaperEffect& e : out.chorus)
        if (e.ids[0] != kXtShaperNoAssign) e.names = { "RATE", "DEPTH", "" };   // [FW 0x893b8cc0]
    out.reverb = effectRows(image, kReverb, kReverbTypes, 2, kReverbNames);
    for (XtShaperEffect& e : out.reverb) {
        e.ids = { kReverbSend, e.ids[0], e.ids[1] };
        e.names = { "SEND", e.names[0], e.names[1] };
    }
    std::ranges::transform(kByWave, out.byWave.begin(), [&image](const Named& n) {
        XtShaperLists::ByWave w { n.row, n.osc, {} };
        for (uint32_t kind = 0; kind < w.labels.size(); ++kind) w.labels[kind] = image.name(n.labels + 4 * kind);
        return w;
    });
    return true;
}

std::optional<XtShaperSetup> xtShaperSetup(const std::vector<uint8_t>& bytes) {
    if (bytes.size() != kXtShaperBytes) return std::nullopt;
    const auto half = [&bytes](size_t at) {
        return static_cast<int>(static_cast<int16_t>(bytes[at] | bytes[at + 1] << 8));
    };
    const auto rowIn = [](int row, int rows) { return row < 0 || row >= rows ? 0 : row; };
    const auto knobOf = [&bytes](size_t at) {
        const uint8_t k = bytes[at];
        return k < kXtShaperControls ? std::optional<int>(k) : std::nullopt;
    };
    XtShaperSetup out;
    for (size_t i = 0; i < out.knobs.size(); ++i) {
        out.knobs[i] = rowIn(half(2 * i), kKnobRows);
        out.switches[i] = rowIn(half(0x10 + 2 * i), kSwitchRows);
    }
    for (size_t i = 0; i < out.pads.size(); ++i) {   // [FW 0x893bf210], each kind of number for both pads together
        XtShaperPadSetup& p = out.pads[i];
        p.x = knobOf(0x20 + i);
        p.y = knobOf(0x22 + i);
        p.xMax = half(0x24 + 2 * i);
        p.xMin = half(0x28 + 2 * i);
        p.yMax = half(0x2c + 2 * i);
        p.yMin = half(0x30 + 2 * i);
        p.on = half(0x34 + 2 * i) == 1;   // [FW 0x8936fc80]
    }
    return out;
}

int xtShaperWaveKind(int waveform, int subOctave) {
    constexpr int kFirstPlain = 6, kLastPlain = 8, kFirstOwn = 11, kLastOwn = 13;
    if (waveform >= kFirstOwn && waveform <= kLastOwn) return waveform - kFirstOwn + 2;
    const bool plain = waveform < 0 || waveform > kLastOwn || (waveform >= kFirstPlain && waveform <= kLastPlain);
    return !plain && subOctave != 0 ? 1 : 0;
}

const std::string& xtShaperLabel(const XtShaperLists& lists, int row, const std::array<int, 2>& waveKinds) {
    const auto w = std::ranges::find(lists.byWave, row, &XtShaperLists::ByWave::row);
    if (w == lists.byWave.end()) return lists.knobs[static_cast<size_t>(row)].label;
    return w->labels[static_cast<size_t>(waveKinds[static_cast<size_t>(w->osc)])];
}
