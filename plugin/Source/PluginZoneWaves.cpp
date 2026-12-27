// The waves a patch's zones play: see PluginZoneWaves.h (v732).
#include "PluginZoneWaves.h"
#include "PluginPatchFiles.h"
#include "XtFirmware.h"
#include "XtPatch.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr int kPcm = 1;            // [FW] OSC Type 1, PCM: an OSC that plays a wave
constexpr int kSolo = 1;           // the encode of a wave whose file names no type of the four
constexpr float kFullScale = 32768.0f;
constexpr double kXtRate = 44100.0;
constexpr int kDepth = 64, kBits = 16;

// A wave as its file has it: its own encode type on its own vpdt, its tuning and backward loop
std::shared_ptr<XtEncoded> encodeAsStored(const XtWaveFile& w) {
    std::vector<std::vector<float>> chans((size_t)w.channels);
    for (long i = 0; i < w.frames; ++i)
        for (int c = 0; c < w.channels; ++c)
            chans[(size_t)c].push_back((float)w.pcm[(size_t)(i * w.channels + c)] / kFullScale);
    const bool own = w.encodeType == 0 || w.encodeType == 1 || w.encodeType == 3 || w.encodeType == 5;
    const int type = own ? w.encodeType : kSolo;
    auto e = xtSynthEncode(chans, kXtRate, type, kDepth, nullptr, kBits, &w.events, &w.vpdt);
    if (e) xtWaveOntoEncoded(w, *e);
    return e;
}
} // namespace

PluginWaveSet PluginWaveSet::of(const XtSynth::OscControls& o) {
    return { o.rootKey, o.origTempo, o.loopMode, o.loopStart, o.loopEnd, o.loop };
}

void PluginWaveSet::onto(XtSynth::OscControls& o) const {
    o.rootKey = rootKey;
    o.origTempo = origTempo;
    o.loopMode = loopMode;
    o.loopStart = loopStart;
    o.loopEnd = loopEnd;
    o.loop = loop;
}

juce::String PluginWaveSet::cells() const {
    constexpr int kDigits = 9;   // after the first: a float comes back as it was
    juce::StringArray out { juce::String(rootKey), juce::String(origTempo), juce::String(loopMode) };
    for (const float at : { loopStart, loopEnd }) out.add(juce::String(static_cast<double>(at), kDigits, true));
    out.add(loop ? "1" : "0");
    return out.joinIntoString("\t");
}

std::optional<PluginWaveSet> PluginWaveSet::read(const juce::StringArray& cells, int at) {
    constexpr int kCells = 6, kTopKey = 127, kModes = 3;
    if (cells.size() < at + kCells) return std::nullopt;
    const auto part = [&](int i) {
        const double v = cells[at + i].getDoubleValue();
        return std::isfinite(v) ? static_cast<float>(std::clamp(v, 0.0, 1.0)) : 0.0f;
    };
    return PluginWaveSet { std::clamp(cells[at].getIntValue(), 0, kTopKey), std::max(1, cells[at + 1].getIntValue()),
                           std::clamp(cells[at + 2].getIntValue(), 0, kModes - 1), part(3), part(4),
                           cells[at + 5].getIntValue() != 0 };
}

std::optional<juce::File> PluginZoneWaves::take(const ZoneWaveOf& z, XtSynth::OscControls& o,
                                                juce::StringArray* missing) {
    if (o.oscType != kPcm || (z.number <= 0 && !z.kept)) return std::nullopt;
    const juce::File f = z.kept ? *z.kept : findWave(folder_, z.number);
    const juce::String path = f.getFullPathName();
    if (!files_.count(path)) {
        XtWaveFile w;
        if (!(f.existsAsFile() && readVSynthWave(f, w))) w = XtWaveFile {};
        files_[path] = std::move(w);
    }
    const XtWaveFile& w = files_[path];
    if (w.frames <= 0) {
        if (missing != nullptr) missing->addIfNotAlreadyThere("no wave " + juce::String(z.number));
        return std::nullopt;
    }
    if (z.own) xtWaveOntoControls(w, o);
    want_.push_back({ z.zone, z.osc, path });
    return f;
}

bool PluginZoneWaves::taken(int zone, int osc) const {
    return std::ranges::any_of(want_, [zone, osc](const Want& w) { return w.zone == zone && w.osc == osc; });
}

std::shared_ptr<XtSynth::Zones> PluginZoneWaves::encoded(const XtSynth::Zones& set,
                                                         const std::function<bool()>& stop) const {
    std::map<juce::String, std::shared_ptr<XtEncoded>> enc;
    for (const auto& [path, w] : files_) {
        if (stop()) return nullptr;
        if (w.frames <= 0) continue;
        if (auto e = encodeAsStored(w)) enc[path] = std::move(e);
    }
    auto out = std::make_shared<XtSynth::Zones>(set);
    auto kit = set.kit ? std::make_shared<XtKitParts>(*set.kit) : nullptr;
    for (const Want& x : want_) {
        const auto it = enc.find(x.path);
        if (it == enc.end()) continue;
        const int slot = x.zone / kXtZones;
        XtZoneSet& part = slot > 0 ? kit->part[slot - 1] : *out;
        part.wave[x.zone % kXtZones][x.osc] = it->second;
    }
    out->kit = std::move(kit);
    return stop() ? nullptr : out;
}
