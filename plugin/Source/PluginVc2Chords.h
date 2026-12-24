#pragma once
// The VC-2's twelve chords in the plugin (v809; HARDWARE_FIRMWARE.md {#vc2-chord-file}), for the Multi Chord Memory, kept
// as the mic settings are (PluginVc2Mics.h): the factory's out of the disk image until one is moved or a project's are
// read, by asking, and from then on the session's, saved with it and into a project saved from it, the Grid beside them.
// The Switch, Hold and the Grid are host parameters.  Any thread but the audio's.
#include "Vc2ChordStore.h"
#include <juce_data_structures/juce_data_structures.h>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <vector>

class PluginVc2Chords final {
public:
    // The chords as they stand: none of them before `ready`; `own` once they are the session's; `seq` moves whenever they
    // may have
    struct Now {
        Vc2Chords chords;
        bool ready = false, own = false;
        uint64_t seq = 0;
    };
    Now now() const;

    void begin();   // the control thread, rom.4's parameters in: the factory's chords, once
    void set(size_t name, size_t n, int note);                  // a key name's nth note; kOff plays none
    void store(size_t name, std::span<const uint8_t> notes);    // its chord: these, in their order, the rest OFF
    // A project's own, out of its folder's file, and the Grid it was kept with; none, and why, with no such file
    [[nodiscard]] std::optional<int> readProject(const juce::File& project, std::string* why = nullptr);
    // The session's and the Grid into the file of a project saved; the project's own left while both are where a session
    // starts.  False, and why, for a file that can't be written
    [[nodiscard]] bool writeProject(const juce::File& project, int grid, std::string* why = nullptr) const;
    // The session's state: nothing in it while they are the factory's
    void toState(juce::ValueTree& state) const;
    void fromState(const juce::ValueTree& state);

private:
    void put(const Vc2Chords& chords);   // the session's own from here, where they move
    mutable std::mutex lock_;
    Now now_;
    Vc2Chords factory_;
    std::vector<uint8_t> file_;   // the factory's file, for a project that has none
};
