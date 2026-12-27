#pragma once
// What plays a wave on an OSC (v703; the user's d-29 and d-30, 2026-12-15): its file, the session's edits of it, the
// wave as the synth plays it and the file's audio as the processor read it.  The panel's OSCs' from the processor
// (PluginWaveEdits::played), every other zone's from the zones' set and the zone panel's kept waves
// (PluginZonePanel::played).  And what Save Wave… (v489 to v491) and a project's save (v703) write of it: the XT's own
// file, with the session's Truncate, loops and encode set by rom.2's routines (xtFwWaveFile).  Message thread.
#include "PluginWaveEdit.h"
#include "XtEncoded.h"
#include "XtFiles.h"
#include "XtFwWaveFile.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

struct PluginPlayedWave {
    juce::File file;                            // the file the OSC plays
    PluginWaveEdit edit;                        // the session's edits of it (v479)
    std::shared_ptr<const XtEncoded> encoded;   // the wave as the synth plays it: its type and backward loop
    long frames = 0;                            // the frames it plays, at 44.1 kHz, which the loops are in
    int ownType = -1;                           // the type the file says it is, -1 for a plain file
    int depth = 64;                             // the Encode Depth it plays at
    float loopStart = 0.0f, loopEnd = 1.0f;     // the OSC's Loop Start and End, shares as XtSynth reads them
    int originalKey = 60, tempo = 1200000;      // v730: the OSC's Original Key and Original Tempo (BPM x 10000), and
    int loopMode = 1;                           // its Loop Mode, the forward loop's
    juce::AudioBuffer<float> audio;             // the file's channels as the processor read them
    double rate = 44100.0;
    int bits = 16;                              // as the processor takes them: a float file's 16
};

// The backward loop as the synth plays a wave (`e`, its encode): the session's edit (the encode holds it), the wave's
// own, or none (PluginWaveEdits::backward's, v479; out for its second user, a zone's wave)
PluginWaveEdit waveBackwardOf(const XtEncoded* e);
// What Save Wave… sets on the wave before the XT writes it: the session's Truncate; the loops as the synth plays them,
// in its frames (the forward the OSC's Loop Start and End, the backward the session's or the wave's own, else the
// forward's); the encode it plays (its type, at its Encode Depth, with the session's event edits) where the file's own
// isn't that, none where it plays LITE; and (v730) its Information: the OSC's Original Key and Original Tempo, the Fine
// Tune it plays with, the forward loop's mode the OSC's and the backward's the wave's own, else the forward's
XtWaveEdits playedWaveEdits(const PluginPlayedWave& w);
// Whether a V-Synth wave plays as its file holds it (v703, d-30: then a project's save copies it as it is): none of
// the session's edits to set, and the loops and Information the file's own (`own`, as readVSynthWave reads it; its
// Information as the OSC takes it, xtWaveOntoControls, held to the parameters' ranges)
bool playedAsItsFile(const PluginPlayedWave& w, const XtWaveFile& own);
// The audio the plugin plays of it (v703, d-29: for a file the XT's loader refuses) as a 16-bit 44.1 kHz WAV: its
// first two channels at its bits through the XT's import (xtSynthImport), whose samples the XT's loader then takes as
// they are; none if it can't be written
std::optional<std::vector<uint8_t>> playedPcmWav(const PluginPlayedWave& w);
// 16-bit samples at 44.1 kHz, `channels` interleaved, as a WAV's bytes (out of playedPcmWav for its second user, the
// sampler's take, v721); none if it can't be written
std::optional<std::vector<uint8_t>> pcm16Wav(const std::vector<int16_t>& samples, int channels);
