#pragma once
// The Multi Chord Memory in front of the plugin's part (v808), as rom.4's router and task 0x8994fe60 stand in front of
// the XT's: with the Switch on the host's notes and its Hold pedal go to Vc2ChordMemory alone, and what it plays comes
// back as messages of source 3, which the part takes as it takes the keyboard's.  Its steps count the ticks the part's
// own clock gives its tempo timers, so the chords keep the Patch Tempo or the host's as the part does.
// Real-time but for its construction: Vc2PartPlayer's, on the audio thread.
#include "Vc2ChordMemory.h"
#include "Vc2SystemStore.h"
#include <cstdint>
#include <span>
#include <vector>

class Vc2PartChords final {
public:
    static constexpr uint8_t kSource = 3;   // [FW 0x89304a32] its messages'
    Vc2PartChords();                        // rom.4's tables in, or nothing played
    // The system as given: true when the Switch moved, of which the part is told (its routing's message)
    bool system(const Vc2System& system);
    // A patch given: the chord stops, and the patch's own are read, its category with them (0x8930d610); none, the
    // defaults
    void patch(const std::vector<uint8_t>* store);
    // Its arpeggio edited (0x8930d4a0): the chord goes on.  An edit of the category waits for the next patch, as rom.4's
    void edited(const std::vector<uint8_t>& store);
    // A host's channel message: true when it went to the chord memory, not to the part
    bool take(uint8_t status, uint8_t data1, uint8_t data2);
    // The ticks the part's clock has given its timers so far
    void clock(uint32_t fed);
    // What it has played since the last taken()
    std::span<const XtArpEvent> played() const {
        return { chords_.events(), static_cast<size_t>(chords_.eventCount()) };
    }
    void taken() { chords_.clearEvents(); }
    bool on() const { return chords_.on; }

private:
    int ask();   // the settings, pattern and chords given; the patch's category back
    Vc2ChordMemory chords_;
    Vc2System system_;
    std::vector<uint8_t> store_;
    const std::vector<uint8_t> empty_ {};   // no patch: every ID its default
    bool none_ = true;
    uint32_t fed_ = 0;
};
