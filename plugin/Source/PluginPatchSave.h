#pragma once
// A V-Synth patch saved (v602; HARDWARE_FIRMWARE.md, "A patch saved"): the loaded patch's store (the processor's, kept in
// the session; the firmware's default patch with none loaded) with what the plugin now holds written into it, a value
// wherever it differs from the store's own read, by rom.2's setters; then the file as rom.2 writes one (XtFwPatchFile.h).
// So a patch saved unchanged is its file byte for byte and an edited one carries its edits, while the zones not on the
// panel, which a zone switch wrote into the store as the panel left them (v683), and each OSC's Wave Number stay the
// store's.  The panel's at its own zone, and Current Zone that zone (v683; zone 1 before).  In a Rhythm Kit the patch
// is the kit's first, wherever the panel is: off it, the store as the panel left it with what the kit shares (v733).
// Message thread.
#include "XtSynthControls.h"
#include <juce_core/juce_core.h>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class VSynthEmuProcessor;

// Each OSC's Wave Number, where a save gives it one of its own (v603: a project's save, an outside wave at its new slot)
using PatchWaveSlots = std::array<std::optional<int>, 2>;
// The same for each zone (v685: a zone the panel left may play a wave of its own), the panel's at its zone
using ZoneWaveSlots = std::array<PatchWaveSlots, kXtZones>;

// The wave file OSC `osc` plays, as the processor keeps it (its loadedFilePath); none for none (v603)
juce::File oscWaveFile(const VSynthEmuProcessor& p, int osc);

// The patch as a .p00's bytes, named `name` (its first 12 characters, padded with spaces), each zone's OSCs' Wave
// Numbers the store's but where `slots` gives one (v685: every zone's; the panel's at its zone); false (and why) with no
// firmware or a firmware routine that fails
bool patchFileOf(const VSynthEmuProcessor& p, const juce::String& name, const ZoneWaveSlots& slots,
                 std::vector<uint8_t>& file, std::string* why = nullptr);
bool patchFileOf(const VSynthEmuProcessor& p, const juce::String& name, std::vector<uint8_t>& file,
                 std::string* why = nullptr);
// The same of the kit playing's patch of slot `slot` (v735; slot 0 its first, which is the patch above).  Another's name
// is its store's own, and so are its effects and what a kit shares, which the kit doesn't play
struct PatchToSave {
    int slot = 0;
    juce::String name;   // the first's
    ZoneWaveSlots waves {};
};
bool patchFileOf(const VSynthEmuProcessor& p, const PatchToSave& what, std::vector<uint8_t>& file,
                 std::string* why = nullptr);
// The store slot `slot` plays: the loaded patch's or the kit's first (empty with none), then the kit's behind it
std::vector<uint8_t> playingStore(const VSynthEmuProcessor& p, int slot);
// Where the panel's values go in a store: its zone, the Current Zone the store then has, and whether the store is the
// patch's or a kit's first one's, which holds what a kit's patches share (xtSharedOn); a kit's other patch keeps its
// own of that, which the kit doesn't play (v733)
struct PanelPlace {
    int zone, current;
    bool first = true;
};
// The panel's values into `store` at `at` (its zone's own IDs there, the common's): what a save writes but the name,
// the effects and the file; for a zone switch (PluginZonePanel.cpp, v683)
bool panelIntoStore(const VSynthEmuProcessor& p, std::vector<uint8_t>& store, const PanelPlace& at,
                    std::string* why = nullptr);
// And written to `file`; false (and why) as above, or a file that can't be written
bool savePatch(const VSynthEmuProcessor& p, const juce::String& name, const juce::File& file,
               std::string* why = nullptr);
