#pragma once
// VSynthEmuVc2PlayTest's run with the sidechain's input beside the mic's (Vc2PlayCarrier.cpp's from v800, shared in v806
// with the mic's path, Vc2PlayMic.cpp): the processor's, and the part driven directly on the same frames.
#include "Vc2PlayDirect.h"
#include "Vc2PlayRig.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Vc2Buses {

enum class Carrier { stereo, mono, silent, off };

struct Played {
    std::vector<float> out;   // L and R a frame
    int64_t allocations = 0;
    double power() const;
    bool finite() const;
};

// `frames` of the saw on the mic and `c` on the sidechain, the saw a fifth up, through processBlock, `block` at a time,
// `before(at, midi)` ahead of each block, for its MIDI (none without) and a patch loaded
Played play(VSynthEmuProcessor& p, Carrier c, int frames, int block,
            const std::function<void(int, juce::MidiBuffer&)>& before = {});

// The same frames through the part driven directly, `c`'s carrier in word 4 or none; or `then`'s
struct Then {
    std::vector<Vc2PlayDirect::Message> messages;   // its MIDI
    const std::vector<uint8_t>* next = nullptr;     // the patch given in the first's place, at frame `from`
    int from = 0;
    long ahead = 0;                                 // answered: the blocks made in waits
    const std::string* fxRom = nullptr;             // v806: through rom.4's effects, ticked before each block
};
std::vector<float> directly(const std::vector<uint8_t>& store, Carrier c, int frames, int block,
                            Then* then = nullptr);

long differ(const std::vector<float>& a, const std::vector<float>& b);

} // namespace Vc2Buses

// v806: the mic's path with the effects on (Vc2PlayMic.cpp), on a Processor patch
void vc2PlayMicChecks(TestChecks& check, const juce::File& file, const std::vector<uint8_t>& store);
