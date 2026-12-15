#pragma once
// What the VC-2's PCM OSC shows of its wave (v704; the display is UiVc2PcmDisplay): its Wave Number's library record's
// name, and the frames of the sample a note plays there, found as PCM's start finds them (Vc2WaveSets::waveWordsOf: the
// store's record, or its set's index by the velocity and the key) and read where rom.4's loader left them.  A record's
// band 0 (its data's word 0, the wave's words' +0x30) is its frames, 16 bits, the channels interleaved, their count the
// vpsc's frames (+0x1c) and their width its stereo flag (+0xc).  Band 0 is the audio of a LITE or a SOLO sample and a
// BACKING sample's residual (VC2_VOCAL_DESIGNER.md, "The wave reader, run": all 192 samples, 179 LITE, 12 SOLO, one
// BACKING), so only a LITE's or a SOLO's frames are taken.  The sets' lookups write their buffers, so they run on a copy
// of the sets.  Message thread.  HARDWARE_FIRMWARE.md, "The VC-2's PCM display" {#vc2-pcm-display}.
#include "Vc2WaveBoot.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

struct Vc2WaveShown {
    std::string name;              // the library record's, its trailing spaces gone
    bool sample = false;           // whether the sets give a sample at the key and velocity
    int type = 0;                  // the type it plays as (the words' +7: a library sample's index kind, as the sets
                                   // give it, else its vpsc's): 0 LITE, 1 SOLO, 3 BACKING, 5 ENSEMBLE
    int channels = 1;
    std::vector<int16_t> frames;   // its frames, interleaved; none for a type whose band 0 isn't its audio
};

// Wave Number `number`'s record in `w` and the sample it plays at `key` and `velocity`; none when the library holds no
// record of the number
std::optional<Vc2WaveShown> vc2WaveShown(const Vc2LoadedWaves& w, uint16_t number, uint8_t key, uint8_t velocity);
// Whether a sample of vpsc type `type` keeps its audio in band 0, so its frames are drawn
bool vc2WaveTypeDrawn(int type);
