#pragma once
// The VC-2's eight mic settings in the plugin (v807; HARDWARE_FIRMWARE.md {#vc2-mic-settings}): the eight, the one that is
// on, and the effect driver's word of it.  On the XT they are the project's, in its "VC-2 Template.s00", and one edited
// is saved there at once.  Here they are the session's: the factory's eight out of the disk image until one is moved or
// renamed or a project's are read, by asking (so browsing patches never takes a voice's setting away), and from then on
// saved with the session, and into a project saved from it.  Any thread but the audio's.
#include "Vc2MicStore.h"
#include <juce_data_structures/juce_data_structures.h>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

class PluginVc2Mics final {
public:
    // The settings as they stand: none of them before `ready`; `own` once they are the session's, not the factory's
    struct Now {
        Vc2MicBank bank;
        int at = 0;
        bool ready = false, own = false;
    };
    Now now() const;
    // The one that's on, for the effects' driver, by a number that moves whenever it may have
    struct Asked {
        Vc2MicSetting setting;
        uint64_t seq = 0;
    };
    Asked asked() const;

    void begin();   // the control thread, rom.4's parameters in: the factory's settings, once
    void choose(int at);
    void set(int id, int value);   // of the one that's on, within the ID's range
    void rename(const std::string& name);
    // A project's own, out of its folder's file; false, and why, with no such file in it, and nothing changed
    [[nodiscard]] bool readProject(const juce::File& project, std::string* why = nullptr);
    // The session's into the file of a project saved; the project's own left when these are still the factory's.  False,
    // and why, for a file that can't be written
    [[nodiscard]] bool writeProject(const juce::File& project, std::string* why = nullptr) const;
    // The session's state: nothing in it while they are the factory's
    void toState(juce::ValueTree& state) const;
    void fromState(const juce::ValueTree& state);

private:
    Vc2MicNamed& on() { return now_.bank[static_cast<size_t>(now_.at)]; }
    void moved();   // the session's own from here
    mutable std::mutex lock_;
    Now now_;
    Vc2MicBank factory_;
    std::vector<uint8_t> file_;   // the factory's file, for a project that has none
    uint64_t seq_ = 1;
};
