#pragma once
// A Rhythm Kit with its patches' stores, and the panel put on its keys: what the checks of a kit's keys share
// (KitKeysTest.cpp and KitProjectTest.cpp, v733), on TestKits.h's R01.
#include "TestKitPlays.h"
#include "../Source/PluginKitKeys.h"
#include "../Source/PluginPatchFiles.h"
#include "../Source/XtPatch.h"

inline constexpr int kKit = 1;

struct Kit {
    TestChecks& check;
    juce::File rom, work;
    ProjectPatches from;
    std::array<std::vector<uint8_t>, kXtKitSlots> stores;   // its patches as their files have them

    Processor loaded() const { return withKit(check, rom, from, kKit); }
    // The panel on `key`, said if it isn't.  The first try acts on the load's own Encode Type change, which a host's
    // message loop would have by now, and is refused while that encodes
    void to(VSynthEmuProcessor& p, int key) const {
        juce::String why;
        const bool there = PluginKitKeys::select(p, key) || (encodesDone(p) && PluginKitKeys::select(p, key, &why));
        check(there && PluginKitKeys::current(p) == key, "the panel on key " + std::to_string(key) + ": "
              + why.toStdString());
    }
    // One processor's keys against another's
    void same(VSynthEmuProcessor& a, VSynthEmuProcessor& b, const std::vector<int>& keys,
              const std::string& what) const {
        const std::vector<float> x = played(a, keys), y = played(b, keys);
        check(!silent(x), what + ": it should sound");
        check(x == y, what + ": " + parting(x, y));
    }
};

// The zone a key of octave `slot` plays, by its patch's splits and Octave Shift
inline int zoneOf(const Kit& k, int slot, int key) {
    const XtSynth::Controls common = xtPatchControls(k.stores[(size_t)slot], 0, XtSynth::Controls {});
    return XtSynth::xtZoneOf(common.zoneUpper, key + kOctave * common.octave);
}

// Whether a zone of patch `slot` has OSC 1 on a wave
inline bool playsWave(const Kit& k, int slot, int zone) {
    const XtSynth::Controls c = xtPatchControls(k.stores[(size_t)slot], zone, XtSynth::Controls {});
    return c.on && c.oscType == 1;
}

// A key of octave `slot`, not its first zone's nor the zone's of the key before it, whose OSC 1 plays a wave; 0 for none
inline int waveKeyOf(const Kit& k, int slot) {
    for (int key : octaveOf(slot)) {
        const int zone = zoneOf(k, slot, key);
        if (zone > 0 && zone != zoneOf(k, slot, key - 1) && playsWave(k, slot, zone)) return key;
    }
    return 0;
}

// The length of the wave numbered `number` in a saved project; 0 for none
inline long savedWaveLength(const juce::File& project, int number) {
    for (const juce::File& f : project.getChildFile("Wave").findChildFiles(juce::File::findFiles, false)) {
        XtWaveFile wave;
        if (slotOfFile(f) == number && readVSynthWave(f, wave)) return static_cast<long>(wave.frames);
    }
    return 0;
}

// A project saved from a kit (KitProjectTest.cpp), the panel on a key of patch `slot`
void kitProjectChecks(const Kit& k, int slot);
