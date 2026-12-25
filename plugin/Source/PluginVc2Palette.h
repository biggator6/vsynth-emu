#pragma once
// The VC-2's Patch Palette in the plugin (v814; HARDWARE_FIRMWARE.md {#vc2-patch-palette}): 64 entries in eight banks,
// each a patch's file and the mic setting that goes with it, kept as the chords are (PluginVc2Chords.h): the factory
// project's until one is registered or a project's are read, by asking, and from then on the session's, saved with it
// and, those of the project's own patches, into a project saved from it.  Any thread but the audio's.
#include "Vc2PaletteStore.h"
#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

class PluginVc2Palette final {
public:
    struct Favourite {
        juce::File patch;   // none for an empty one; its slot's file, whatever its name is now (`there`)
        int mic = 1;        // the mic setting, 1 to 8
        bool operator==(const Favourite&) const = default;
    };
    using Favourites = std::array<Favourite, kVc2PaletteEntries>;   // bank by bank
    // The palette as it stands: none of it before `ready`; `own` once it is the session's; `seq` moves whenever it may
    // have
    struct Now {
        Favourites all;
        bool ready = false, own = false;
        uint64_t seq = 0;
    };
    Now now() const;

    void begin();   // the control thread, rom.4's parameters in: the factory's, once
    void put(size_t at, const Favourite& f);
    // The file that has the patch now: its own, or, renamed since, the one at its slot in the same folder; none for
    // neither.  Reads the folder
    static juce::File there(const juce::File& patch);
    // A project's own, out of its folder's file; false, and why, with no such file in it, and nothing changed
    [[nodiscard]] bool readProject(const juce::File& project, std::string* why = nullptr);
    // The session's into the file of a project just saved from the patches in `from`: a patch of that folder, or one the
    // project has by the same name, at its slot; the others are empty there, `left` how many.  The project's own left
    // while these are the factory's.  False, and why, for a file that can't be written
    [[nodiscard]] bool writeProject(const juce::File& project, const juce::File& from, int& left,
                                    std::string* why = nullptr) const;
    // The session's state: nothing in it while it is the factory's
    void toState(juce::ValueTree& state) const;
    void fromState(const juce::ValueTree& state);

private:
    void take(const Favourites& all, bool own);   // under the lock
    mutable std::mutex lock_;
    Now now_;
    Favourites factory_;
    std::vector<uint8_t> file_;   // the factory's file, for a project that has none
};
