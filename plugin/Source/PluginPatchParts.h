#pragma once
// A patch's parts onto the processor (v736, out of applyPatch as v683 had them when PATCH Copy came to put one there
// alone; PluginPatchCopy.h): its effects, its arpeggio's pattern with the Multi Step Modulator, and the wave an OSC
// names, by its number in the project's Wave folder.  Message thread.
#include "XtFiles.h"
#include "XtSynth.h"
#include <juce_core/juce_core.h>
#include <cstdint>
#include <string>
#include <vector>

class VSynthEmuProcessor;

// The settings of OSC `osc` in `c`, by its index
inline XtSynth::OscControls& oscSettings(XtSynth::Controls& c, int osc) {
    return osc != 0 ? c.osc2 : static_cast<XtSynth::OscControls&>(c);
}

// The wave an OSC of a patch names: a V-Synth wave, a plain file (one a save put in the project, v677), or neither
struct PatchOscWave {
    juce::File file;
    XtWaveFile wave;
    bool found = false, plain = false;
    // For OSC `osc` of `c`, where it plays one: wave `number` of `folder`, what it says of itself (its key, tempo and
    // loop) onto the OSC; `notes` told if it isn't there
    void find(const juce::File& folder, int number, XtSynth::Controls& c, int osc, juce::StringArray& notes);
};

struct PluginPatchParts {
    // What plays, in slot `slot` of a kit or alone (0), as a save would write it now (v740)
    static bool now(const VSynthEmuProcessor& p, int slot, std::vector<uint8_t>& store,
                    std::string* why = nullptr);
    // The panel's zone, `zone` of `store`, onto the parameters: its waves stay, as do what a kit shares and the
    // system's (v740)
    static void zone(VSynthEmuProcessor& p, const std::vector<uint8_t>& store, int zone);
    // Every effect's values as the store holds them, onto the parameters and the processor's own
    static void effects(VSynthEmuProcessor& p, const std::vector<uint8_t>& store);
    // The store's arpeggio and pattern, and its Multi Step Modulator
    static void steps(VSynthEmuProcessor& p, const std::vector<uint8_t>& store);
    // An OSC's wave loaded and encoded as its own type, or the OSC's taken off it; the one before it and its edits gone
    static void wave(VSynthEmuProcessor& p, const PatchOscWave& w, int osc);
    // `store` as what plays holds it from now, in slot `slot` of a kit or alone; and what isn't here added to the note
    static void keep(VSynthEmuProcessor& p, const std::vector<uint8_t>& store, int slot);
    static void missing(VSynthEmuProcessor& p, const juce::StringArray& notes);
};
