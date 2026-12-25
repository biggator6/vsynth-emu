#pragma once
// The waves a patch's zones play (v732, from PluginZones.cpp's loadZones as they stood, when a Rhythm Kit's other four
// patches came to share them): each wave's file read once, found by its Wave Number in the project's Wave folder, its
// tuning and loop on the zone's controls; then each encoded once, as its own type, on the pool.  A zone is by its
// number in the synth, slot × 16 + zone (XtSynthZones.h); the slot 0 for a patch alone.
#include "PluginKit.h"
#include "XtFiles.h"
#include "XtSynth.h"
#include <juce_core/juce_core.h>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

// Which zone's OSC plays a wave, and what it reads of the patch: its Wave Number, and the file the panel left it (a
// session's, PluginZoneFiles), which plays on the zone's settings as they are
struct ZoneWaveOf {
    int zone, osc, number;
    std::optional<juce::File> kept;
};

class PluginZoneWaves {
public:
    explicit PluginZoneWaves(juce::File waveFolder) : folder_(std::move(waveFolder)) {}
    // `z`'s wave for the encodes to come, its settings on `o`; the file it plays, none for an OSC that plays no wave or
    // one that isn't here, which `missing` then holds (none: a zone no key reaches, passed over)
    std::optional<juce::File> take(const ZoneWaveOf& z, XtSynth::OscControls& o, juce::StringArray* missing);
    bool empty() const { return want_.empty(); }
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

// A kit's other four patches as the synth plays them (XtZones::kit), each zone's settings its store's and its waves
// taken; none for a patch alone.  `base` for what a store doesn't hold (xtPatchControls)
std::shared_ptr<const XtKitParts> kitPartsOf(const PluginKit& kit, const XtSynth::Controls& base,
                                             PluginZoneWaves& waves, juce::StringArray& missing);
