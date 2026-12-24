// The VC-2's Multi Chord Memory: see Vc2ChordMemory.h (v808).  Each routine is rom.4's at the address beside it.
#include "Vc2ChordMemory.h"

namespace {
constexpr int kGrids = 6, kGridPast = 120;                             // [FW 0x89301e10] a Grid past the last's
constexpr int kTicks[kGrids] = { 240, 160, 120, 80, 60, 30 };          // [FW 0x89301e10]
constexpr int kProcessor = 10;                                         // [FW 0x89303112] Patch Category's first such
constexpr int kOctave = 12, kChordOctave = 5;                          // [FW 0x89303134] the octave chords are kept in
} // namespace

int Vc2ChordMemory::gridTicks() const { return grid < kGrids ? kTicks[grid] : kGridPast; }

// 0x89307c10: a key already down goes in twice, which starts its chord again
void Vc2ChordMemory::press(int key, int velocity) {
    if (velocity == 0) {
        release(key);
        return;
    }
    if (xtArpBit(down.data(), key)) keyOn(key, velocity);
    xtArpSetBit(down.data(), key);
    keyOn(key, velocity);
}

void Vc2ChordMemory::release(int key) {
    if (!xtArpBit(down.data(), key)) return;
    xtArpClearBit(down.data(), key);
    noteOff(key);
}

// 0x89303670: another key than the chord's lets that one go first (0x893038e0, which Hold and the pedal don't stop)
void Vc2ChordMemory::keyOn(int key, int velocity) {
    if (chordKey != kNoKey && chordKey != key) {
        xtArpClearBit(held, chordKey);
        letGo(chordKey);
        start();
    }
    chordKey = (int8_t)key;
    noteOn(key, velocity);
}

// 0x893030d0: the last key's chord, its next note moved by the key's octaves; a note that is OFF holds the chord there
void Vc2ChordMemory::stepNotes() {
    if (keyHead < 0) return;
    const int16_t node = keys[keyHead].prev;
    curKey = keys[node].key;
    curNode = node;
    if (patchCategory >= kProcessor || chordNote >= Vc2Chords::kNotes) return;
    const int note = chords.note[(size_t)(curKey % kOctave)][chordNote];
    if (note >= Vc2Chords::kOff) return;
    playNote(note + kOctave * (curKey / kOctave - kChordOctave), keys[node].vel);
    ++chordNote;
}

// 0x89302460: the chord from its first note again, where any note sounded
void Vc2ChordMemory::halt() {
    if (offHead >= 0) chordNote = 0;
    XtArpeggio::halt();
}
