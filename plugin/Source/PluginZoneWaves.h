#pragma once
// The waves a patch's zones play (v732, from PluginZones.cpp's loadZones as they stood, when a Rhythm Kit's other four
// patches came to share them): each wave's file read once, found by its Wave Number in the project's Wave folder, its
// tuning and loop on the zone's controls; then each encoded once, as its own type, on the pool.  A zone is by its
// number in the synth, slot × 16 + zone (XtSynthZones.h); the slot 0 for a patch alone.
#include "XtFiles.h"
#include "XtSynth.h"
#include <juce_core/juce_core.h>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// What an OSC's settings hold of its wave, which no patch does (v737): its key and tempo, and its loop,
// the switch too, on for a wave that loops whatever its patch says, which a save leaves out
struct PluginWaveSet {
    int rootKey = 60, origTempo = 1200000, loopMode = 1;
    float loopStart = 0.0f, loopEnd = 1.0f;
    bool loop = false;
    static PluginWaveSet of(const XtSynth::OscControls& o);
    void onto(XtSynth::OscControls& o) const;
    // As the cells of a session's "zoneWaves" line, and from those at `at` on; none in a line from before v737
    juce::String cells() const;
    static std::optional<PluginWaveSet> read(const juce::StringArray& cells, int at);
};

// A wave of a zone the panel left, as a session keeps it: its file (none for no wave) and its settings
struct PluginZoneKept {
    juce::File file;
    std::optional<PluginWaveSet> set;
};

// Which zone's OSC plays a wave, and what it reads of the patch: its Wave Number, and the file the panel left it (a
// session's, PluginZoneFiles).  `own`: the wave's own key, tempo and loop go on the zone, else its settings have them
struct ZoneWaveOf {
    int zone, osc, number;
    std::optional<juce::File> kept;
    bool own = true;
};

class PluginZoneWaves {
public:
    explicit PluginZoneWaves(juce::File waveFolder) : folder_(std::move(waveFolder)) {}
    // `z`'s wave for the encodes to come, its settings on `o`; the file it plays, none for an OSC that plays no wave or
    // one that isn't here, which `missing` then holds (none: a zone no key reaches, passed over)
    std::optional<juce::File> take(const ZoneWaveOf& z, XtSynth::OscControls& o, juce::StringArray* missing);
    bool empty() const { return want_.empty(); }
    // Whether zone `zone`'s OSC `osc` has its wave among them
    bool taken(int zone, int osc) const;
    // The encode pool's: `set` with its waves, a kit's parts' among them; none once `stop` says so
    std::shared_ptr<XtSynth::Zones> encoded(const XtSynth::Zones& set, const std::function<bool()>& stop) const;

private:
    struct Want {
        int zone, osc;
        juce::String path;
    };
    juce::File folder_;
    std::vector<Want> want_;
    std::map<juce::String, XtWaveFile> files_;   // each wave once, by its file's path
};
