#pragma once
// A Rhythm Kit's 61 keys (v733; research/UI_DESIGN.md {#kit-page}): each key's zone, found as the synth finds it (its
// octave's patch, that patch's Octave Shift and splits), what the XT's Setup screen shows of it [MAN p. 103], and the
// one the panel is on, chosen by its key.  Two keys may play one zone, where a patch splits no further: the session keeps
// the key chosen ("kitKey"), which counts while its zone is the panel's.  Message thread
#include "XtSynthControls.h"
#include <juce_core/juce_core.h>
#include <array>
#include <optional>
#include <vector>

class VSynthEmuProcessor;

inline constexpr int kKitFirstKey = 36, kKitLastKey = 96;   // C2…C7 [MAN p. 102] [FW 0x897a0f58]
inline constexpr int kKitKeys = kKitLastKey - kKitFirstKey + 1;

// What the Setup screen's knobs edit and its graph shows, in its tabs' order: a zone's TVA Level and Pan and its sends
struct KitAmount {
    const char* name;
    const char* id;            // the parameter, the panel's
    int XtControls::*value;    // the same of any zone
};
inline constexpr std::array<KitAmount, 5> kKitAmounts { { { "Level", "tvaLevel", &XtControls::tvaLevel },
                                                          { "Pan", "tvaPan", &XtControls::tvaPan },
                                                          { "MFX", "mfxSend", &XtControls::mfxSend },
                                                          { "Cho", "tvaChoSend", &XtControls::chorusSend },
                                                          { "Rev", "tvaRevSend", &XtControls::reverbSend } } };

// A key as the page draws it: its zone's number in the synth, whether an OSC of it is on, and its amounts
struct KitKey {
    int number = 0;
    bool sounds = false;
    std::array<int, kKitAmounts.size()> amount {};
    bool operator==(const KitKey&) const = default;
};

struct PluginKitKeys {
    // Every key from C2 up, as the synth has it now; none with no kit playing
    static std::vector<KitKey> all(VSynthEmuProcessor& p);
    // The key the panel is on: the one chosen while its zone is the panel's, else the lowest key that plays that zone;
    // none with no kit, or on a zone no key of the kit reaches
    static std::optional<int> current(VSynthEmuProcessor& p);
    // The panel to key `key`'s zone, whichever patch it is of; false, `why` saying why, as PluginZonePanel::select, or
    // for a key outside the kit
    static bool select(VSynthEmuProcessor& p, int key, juce::String* why = nullptr);
};
