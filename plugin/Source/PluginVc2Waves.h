#pragma once
// The VC-2's waves of a session (v810; HARDWARE_FIRMWARE.md {#vc2-session-waves}): the factory's library, which the
// process loads once (Vc2WavesInUse.h), until a wave is imported, a tool used or a project's are read, by asking; from
// then on the session's own, loaded by rom.4 again on a thread of its own, about 2 s, and played once they are in.  A
// session is saved with where each came from, as the V-Synth's is with its waves' files: a factory link by its number,
// a wave by its path; one that isn't there when the session opens is said, and stays in the session.  A project saved
// from it has the files.  One load at a time: while it runs a change is refused.  Any thread but the audio's.
#include "Vc2WaveLibrary.h"
#include <juce_data_structures/juce_data_structures.h>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

class PluginVc2Waves final {
public:
    using Waves = std::shared_ptr<const Vc2LoadedWaves>;
    // The library as it stands: nothing in it before `ready`; `own` once it's the session's; `loading` while another is
    // on its way; `said` what the last change came to, when there is something to say; `seq` moves whenever any did
    struct Now {
        Vc2WaveLibrary library;
        bool ready = false, own = false, loading = false;
        juce::String said;
        uint64_t seq = 0;
    };
    PluginVc2Waves() = default;
    ~PluginVc2Waves();
    PluginVc2Waves(const PluginVc2Waves&) = delete;
    PluginVc2Waves& operator=(const PluginVc2Waves&) = delete;
    Now now() const;
    // What a part plays from: the session's loaded waves, or the process's; none until those are in
    Waves waves() const;

    void begin();   // the control thread's tick: the factory's once they're in, and a session's that waited for them
    // `change` made to the library and loaded: false, and why, while another loads or when it does nothing.  A wave
    // rom.4 refuses, or one there's no room for, undoes the change, and `said` tells why
    using Change = std::function<bool(Vc2WaveLibrary&)>;
    [[nodiscard]] bool change(const Change& change, std::string* why = nullptr);
    // A wave file at an empty number, the first with none asked for; false, and why, for a number taken or a file whose
    // extension no loader of rom.4's takes
    [[nodiscard]] bool importFile(const juce::File& file, std::optional<int> number, std::string* why = nullptr);
    // What a session keeps, as the mic settings and the chords are kept (PluginVc2Mics.h, PluginVc2Chords.h).
    // one-off: declarations alone; the bodies keep files on a thread, where those keep one record of the system file
    // A project's Wave folder whole, what rom.4 refuses left out and said; false, and why, for a folder without one
    [[nodiscard]] bool readProject(const juce::File& project, std::string* why = nullptr);
    // The session's files as the Wave folder of a project just saved; the project's own left while they're the factory's
    [[nodiscard]] bool writeProject(const juce::File& project, std::string* why = nullptr) const;
    // The session's state: nothing in it while they are the factory's
    void toState(juce::ValueTree& state) const;
    void fromState(const juce::ValueTree& state);

private:
    // A number of a session's that isn't the factory's: its file's name past the digits and its path, a factory wave's
    // number instead, or neither for one emptied
    struct Row {
        int number = 0, factory = 0;
        juce::String rest, from;
    };
    // A library on its way: made on the load's thread, as its files may be large; `whole` when a refusal undoes it
    struct Job {
        std::function<Vc2WaveLibrary(juce::StringArray& said)> make;
        bool whole = false;
    };
    static std::vector<Row> rowsOf(const juce::ValueTree& state);
    std::vector<Row> rows() const;   // the session's as it stands, those not found among them
    void start(Job job);             // under the lock, with none running
    void run(const Job& job);        // the load's thread
    void missingAfter(const Vc2WaveLibrary& library, bool taken);   // under the lock, before `library` is taken
    bool idle(std::string* why) const;
    void restore(const std::vector<Row>& session);   // under the lock, with none running

    mutable std::mutex lock_;
    Now now_;
    Waves loaded_;               // the session's, none while the factory's play
    std::vector<Row> missing_;   // a session's waves not found, or not loaded, saved with it again
    // A session's that waits for the factory's waves or for a load to end, and one whose load runs
    std::optional<std::vector<Row>> waiting_, restoring_;
    std::thread thread_;
    std::atomic<bool> stop_ { false };
};

// A wave of the library out of `file`, named `rest` past its number's digits
Vc2LibraryFile vc2WaveOutOf(const juce::File& file, const std::string& rest);
