#pragma once
// A patch's zones on the processor's side (v683): which zone the parameters show, the panel (the patch's Current Zone,
// ID 0x123, as on the XT), and the switch between zones (the XT's SHIFT + cursor).  The panel's values are the
// parameters, and its waves the processor's own (PluginLoadedWave); every other zone is the set XtSynth plays (XtZones)
// with, here, what a store can't hold of its waves.  A switch keeps every voice (XtZones::move, v682).  A patch's zones
// are in PluginZones.cpp (the processor's loadZones and restoreZones, made this one's), the switch in
// PluginZonePanel.cpp.  In a Rhythm Kit (v733) a zone is by its number in the synth, slot × 16 + zone, and the panel goes
// to any of the five patches' zones: the patch-wide values change with the patch, what a kit shares and the system's
// stay (xtSharedOn, xtSystemOn), as do the effects.
#include "PluginKit.h"
#include "PluginPlayedWave.h"
#include "PluginWaveEdit.h"
#include "PluginZoneWaves.h"
#include "XtFiles.h"
#include "XtSynth.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

class VSynthEmuProcessor;

constexpr int kKitZones = kXtZones * kXtKitSlots;   // a kit's, slot × 16 + zone; a patch alone has the first sixteen
constexpr int kCurrentZoneId = 0x123;   // [FW 0x89790338 "Current Zone"; 0x897a167c: offset 0x14, 4 bits, 0…15]
inline constexpr const char* kZoneSwitchBusy = "the waves are still encoding";   // why a switch is refused (busy)

// A zone's OSC wave as the panel left it, or as a patch's load found it (its file alone, the buffer empty): what the
// processor's own wave holds that the zones' set doesn't.  Message thread
struct PluginZoneWave {
    juce::AudioBuffer<float> buffer;
    double rate = 44100.0;
    int bits = 16, ownType = -1;
    bool isOwn = false;
    XtWaveFile own;                         // what a V-Synth wave says of itself, its audio left out
    juce::File file;
    PluginWaveEdit edit;                    // the WAVE page's edits of it (v479)
    int encodeType = 0, encodeDepth = 64;   // as loadZones encodes a zone's wave: Auto (its own type), at 64
    bool kept = false;                      // the panel left it: the session keeps its file ("zoneWaves")
};

// The waves of the zones the panel left, by (zone, OSC), as a session keeps them
using PluginZoneFiles = std::map<std::pair<int, int>, PluginZoneKept>;

// The processor's zone state.  The message thread's, but for `posted`, which the zones' encode job sets too (under
// `lock`), and the atomics, which the audio thread and the editor read
struct PluginZoneModel {
    std::atomic<int> gen { 0 }, zones { 1 }, panel { 0 };   // a load's count, the panel's patch's zones, its number
    std::atomic<bool> ready { true };                         // every zone's waves encoded and in the synth
    std::atomic<uint32_t> moves { 0 };   // the switches made; each set sent carries the count (XtZones::gen)
    std::mutex lock;
    std::shared_ptr<const XtSynth::Zones> posted;             // the set sent last, under `lock`
    std::array<std::array<PluginZoneWave, 2>, kKitZones> wave;
    std::atomic<bool> switching { false };   // a switch writing its zone's Encode Type and Depth: no encode queued
};

// What an OSC of a zone plays, copied (v736): its wave with its audio and its encode, and its settings
struct PluginWaveTaken {
    PluginZoneWave wave;
    std::shared_ptr<const XtEncoded> encoded;
    XtSynth::OscControls osc;
};

struct PluginZonePanel {
    // Message thread: the panel to zone `zone` (0…15, in a kit 0…79), as the XT's SHIFT + cursor.  The panel's values go to the zone it
    // leaves (the set, and the kept store's zone with Current Zone `zone`), the zone's own onto the parameters, its
    // encoded waves onto the panel's OSCs (no encode), and a move to the synth, which keeps every note.  False, `why`
    // saying why, while a wave is being encoded (a patch's zones' or an OSC's), or for a zone past the last.  With no patch, the
    // firmware's default patch is the store first, as a save makes it
    static bool select(VSynthEmuProcessor& p, int zone, juce::String* why = nullptr);
    // A patch's zones but the panel's (zone `panel`), their settings to the synth at once and again with their waves once
    // the pool has encoded them; the store and the wave folder kept in the session (PluginZones.cpp, v195).  A zone in
    // `kept` (a session's, of the zones the panel left) plays its kept file, its settings the store's.  `kit`: the Rhythm
    // Kit it is the first patch of, or none, kept in the session (v732)
    static void loadZones(VSynthEmuProcessor& p, const std::vector<uint8_t>& store, const juce::File& waveFolder,
                          int panel, juce::StringArray& notes, const PluginKit& kit = {},
                          const PluginZoneFiles& kept = {});
    // A session's zones back, the panel on its zone ("panelZone", zone 1 before v683), what isn't there in notes; its
    // splits from its store if it has none (before v195)
    static void restoreZones(VSynthEmuProcessor& p, juce::StringArray& notes, bool hadSplits);
    // `set` to the synth and kept as the last sent, with the count of switches made unless it is a switch's own
    static void post(VSynthEmuProcessor& p, std::shared_ptr<XtSynth::Zones> set);
    // The set sent last, none before a patch or a switch; takes `lock` (v733)
    static std::shared_ptr<const XtSynth::Zones> sent(VSynthEmuProcessor& p);
    // What each zone plays, a line each, the panel's empty: the processor's "zonePlays" for the editor
    static void setPlays(VSynthEmuProcessor& p, const juce::StringArray& plays);
    // Whether a switch would be refused now: a patch's zones' waves or an OSC's wave being encoded (an Encode Type or
    // Depth change still waiting for the message loop, select acts on first)
    static bool busy(const VSynthEmuProcessor& p);
    static bool settled(VSynthEmuProcessor& p);   // that change acted on now, and then whether it wouldn't (v736)
    // The file zone `zone`'s OSC `osc` plays as the panel left it (v685: for a project's save); none for the panel's
    // own zone (the processor's waves), a zone the panel never left (the store's Wave Numbers name its waves), or none
    static juce::File keptWave(const VSynthEmuProcessor& p, int zone, int osc);
    // v703: what plays it (PluginPlayedWave.h): the kept wave, its encode in the set sent last and that zone's Loop Start
    // and End there; none where keptWave is none, or the set has no wave there.  Takes `lock`
    static std::optional<PluginPlayedWave> played(VSynthEmuProcessor& p, int zone, int osc);

    // What a switch puts on the panel, and PATCH Copy a part of (v736; PluginZoneWaveMove.cpp): a zone's own blocks and
    // its patch's splits onto the parameters, only those that differ moving; what OSC `osc` of the panel plays, without
    // its audio (the processor's buffer) or `kept`; and `r`, with its encode, onto that OSC, no encode asked for.  A
    // caller holds `switching` meanwhile
    static void controlsOnto(VSynthEmuProcessor& p, const XtSynth::Controls& c);
    static PluginZoneWave waveOf(VSynthEmuProcessor& p, int osc);
    static void waveOnto(VSynthEmuProcessor& p, int osc, PluginZoneWave& r, const std::shared_ptr<const XtEncoded>& e);

    // PATCH Copy's (v736): OSC `osc` of zone `number` as it plays, the panel's or another's; and `c` onto the parameters
    // with the waves taken for its OSCs onto them (none: the OSC keeps its own), no encode asked for
    static PluginWaveTaken taken(VSynthEmuProcessor& p, int number, int osc);
    static void put(VSynthEmuProcessor& p, const XtSynth::Controls& c,
                    std::array<std::optional<PluginWaveTaken>, 2> waves);

private:   // the switch's steps (PluginZonePanel.cpp)
    static XtSynth::Zones postedOr(VSynthEmuProcessor& p, const std::vector<uint8_t>& store);
    static void leave(VSynthEmuProcessor& p, XtZoneSet& part, int zone, const std::vector<uint8_t>& store);
    static void arrive(VSynthEmuProcessor& p, const XtZoneSet& part, int zone, const XtSynth::Controls& common);
};

// The waves of the zones the panel left (PluginZoneWave::kept), into the session's "zoneWaves": a line each, its zone,
// OSC and file, and its key, tempo and loop as `set` has them (v737), which restoreZones reads back
void keepZoneWaves(juce::ValueTree& state, const PluginZoneModel& m, const XtSynth::Zones& set);

// A store's Current Zone: the zone a patch opens on
int currentZoneOf(const std::vector<uint8_t>& store);

// Which zones' OSC waves are here, by zone and OSC
using PluginZonesHere = std::array<std::array<bool, 2>, kXtZones>;
// What each zone of the panel's patch plays, a line each, the panel's (`panel`, in it) empty: each OSC on, ANALOG or its
// wave by number (a wave not here said so); with neither on, why it is silent (PluginZones.cpp)
juce::StringArray zonePlaysOf(const XtZoneSet& set, int panel, const std::vector<uint8_t>& store,
                              const PluginZonesHere& here);
