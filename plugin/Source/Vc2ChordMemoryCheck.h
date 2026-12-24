#pragma once
// xt_vc2chord's two sides (XT_VC2CHORD_MAIN only, v808): rom.4's own chord memory, its router of the keys (0x89307a80's)
// in front of its arpeggio object (0x899500dc) in the interpreter, a patch and a system given it by rom.4's loaders, and
// the port beside it (Vc2ChordMemory, asked by vc2ChordAsked).  The cases and main: Vc2ChordMemoryCases.cpp.
#ifdef XT_VC2CHORD_MAIN
#include "Vc2CheckRig.h"
#include "Vc2ChordMemory.h"
#include "Vc2ChordSettings.h"
#include "Vc2SystemStore.h"
#include <string>
#include <vector>

struct Vc2ChordCheck {
    Vc2Fw fw;
    Vc2ChordMemory port;
    std::vector<uint8_t> store;    // the patch both have
    Vc2System system;              // and the system
    long ops = 0, messages = 0, values = 0, different = 0;
    bool first = false;            // XT_VC2CHORD_FIRST: say what differs
    std::string where;             // the case, for what's said

    void hooks();                  // once, rom.4 in: the OS's calls answered, the messages taken
    void begin(int channel);       // both as built, on the store and the system as they stand
    // The hands on both, each compared after it
    void press(int key, int velocity);
    void release(int key);
    void pedal(int value);
    void tick(int32_t ticks);
    void patchGiven();             // 0x8930d610
    void systemGiven();            // 0x8930d170, and the chords' own load, 0x893045c0

private:
    std::vector<uint32_t> sent_;   // rom.4's messages: status, data 1, data 2, source, a byte each from the lowest
    std::string failed_;
    bool stepDue_ = false;
    void call(uint32_t at, std::initializer_list<uint32_t> args);
    void route(uint32_t at, int status, int key, int velocity);
    void ask(bool patch);          // the port's
    void systemWritten();
    void compare(bool fields);
    void messagesAlike();
    void fieldsAlike();
    void nodesAlike();
    void same(const char* what, uint32_t got, int64_t want, int bytes);
};

// v809: the chords in a project's system file, the image's `file` and `cases` drawn ones, against rom.4's reads
// (Vc2ChordStoreCheck.cpp); how many differ
long vc2ChordFileCheck(Vc2ChordCheck& c, const std::vector<uint8_t>& file, int cases, int seed);
#endif
