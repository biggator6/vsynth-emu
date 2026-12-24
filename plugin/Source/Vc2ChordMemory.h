#pragma once
// The VC-2's Multi Chord Memory (v808): one key plays the chord kept for its note name, a note each step of the Grid.
// rom.4 plays it with the V-Synth's arpeggio object (0x899500dc, constructor 0x89304990), whose step takes the next note
// of the last key's chord where rom.2's walks the pattern; so the port is XtArpeggio with a step of its own:
//   - the first note falls on the key, not 15 ticks after it, and a Grid step is half the V-Synth's (240…30 ticks);
//   - a chord's notes sound until the key is let go (or the next key), never to a time;
//   - another key lets the last one go first, whatever Hold and the pedal say.
// The patch's own arpeggio still counts: its Shuffle moves the notes, its Keyboard Velocity stands in for the key's, and
// a note's velocity is scaled by its pattern's first cell, up to 255 where that cell is empty.
// In front of the object is the router of the keys (0x89307c10, 0x89307d00), which the keyboard and MIDI IN's channel go
// through: with the Switch on they reach the chord memory alone.
// Real-time: no allocation, no locks.  Checked against rom.4's own router and object by xt_vc2chord
// (Vc2ChordMemoryCheck.cpp).  HARDWARE_FIRMWARE.md {#vc2-chord-memory}.
#include "XtArpeggio.h"
#include <array>
#include <cstddef>
#include <cstdint>

// The twelve chords (rom.4's 0x89950018), by the key's note name from C, each four notes with the key in octave 5
// (60…71): 128 or more plays nothing
struct Vc2Chords {
    static constexpr size_t kNames = 12, kNotes = 4;
    static constexpr int kOff = 128;   // [FW 0x8930315e]
    std::array<std::array<uint8_t, kNotes>, kNames> note {};
    bool operator==(const Vc2Chords&) const = default;
};

class Vc2ChordMemory final : public XtArpeggio {
public:
    static constexpr int kNoKey = -1;
    // The router: a key pressed (velocity 0 lets it go), a key let go
    void press(int key, int velocity);   // 0x89307c10
    void release(int key);               // 0x89307d00
    // The object's own note-on
    void keyOn(int key, int velocity);   // 0x89303670

    Vc2Chords chords {};
    int patchCategory = 0;        // the router's word (0x89953ebc): from 10 on, a Processor patch, no chord plays
    uint8_t chordNote = 0;        // +0xfb: the chord's next note
    int8_t chordKey = kNoKey;     // +0xfc: the key whose chord it is
    std::array<uint16_t, 8> down {};   // the router's keys down (its +0x80)

protected:
    int32_t firstDelay() const override { return 0; }   // [FW 0x893023a4]
    int gridTicks() const override;                     // 0x89301e10
    void stepNotes() override;                          // 0x893030d0
    bool endsByTime() const override { return false; }  // [FW 0x89302592]
    void halt() override;                               // 0x89302460
};
