// What plays a wave on an OSC, and what Save Wave… and a project's save write of it: see PluginPlayedWave.h (v703).
#include "PluginPlayedWave.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>
#include <array>

namespace {
constexpr int kPlayedChannels = 2;      // the plugin plays a file's first two (PluginEncodes.cpp's encodeWave)
constexpr double kXtRate = 44100.0;     // [FW] the rate the XT's import gives every wave (xtSynthImport)
constexpr int kXtBits = 16, kLeftJustify = 16;   // its samples' width, and how far up a writer's 32-bit ints take them

// The loops the wave plays, in its frames: the forward loop the OSC's Loop Start and End as XtSynth reads them, the
// backward loop the session's or the wave's own (`bwd`), else the forward's (v486, moved here from PluginWaveSave.cpp)
XtWaveLoops loopsOf(const PluginPlayedWave& w, const PluginWaveEdit& bwd) {
    XtWaveLoops l { waveLoopFrameOfShare(w.loopStart, w.frames), waveLoopFrameOfShare(w.loopEnd, w.frames), 0, 0 };
    l.bwdStart = bwd.backward ? bwd.bwdStart : l.loopStart;
    l.bwdEnd = bwd.backward ? bwd.bwdEnd : l.loopEnd;
    return l;
}

// The encode the saved wave needs to be what the synth plays (v491): the type the session encoded it as, at the OSC's
// Encode Depth, with the session's event edits; none where the wave plays LITE, or where the file's own encode already
// is that, nothing cut and no event edits
std::optional<XtWaveEncode> encodeOf(const PluginPlayedWave& w) {
    const int played = w.encoded ? w.encoded->type : 0;
    const bool asItsOwn = played == w.ownType && !w.edit.cut && w.edit.events.empty();
    if (played == 0 || asItsOwn) return std::nullopt;
    return XtWaveEncode { played, w.depth, w.edit.events };
}

XtWaveInfo infoOf(const PluginPlayedWave& w, const PluginWaveEdit& bwd) {
    return { w.originalKey, w.encoded ? w.encoded->headerCents : 0, w.tempo, w.loopMode,
             bwd.backward ? bwd.bwdMode : w.loopMode };
}

// A file's own Information as the OSC takes it: xtWaveOntoControls' and xtWaveBackwardOnto's ranges, and Original
// Tempo's parameter's
XtWaveInfo infoTaken(const XtWaveFile& own) {
    constexpr int kKeys = 127, kModes = 2, kTempoLeast = 200'000, kTempoMost = 3'000'000;
    return { std::clamp(own.originalKey, 0, kKeys), own.headerCents, std::clamp(own.tempo, kTempoLeast, kTempoMost),
             std::clamp(own.fwdMode, 0, kModes), std::clamp(own.bwdMode, 0, kModes) };
}
} // namespace

PluginWaveEdit waveBackwardOf(const XtEncoded* e) {
    PluginWaveEdit bwd;
    if (e != nullptr && e->bwdMode >= 0) waveEditBackward(bwd, e->bwdMode, e->bwdStart, e->bwdEnd);
    return bwd;
}

XtWaveEdits playedWaveEdits(const PluginPlayedWave& w) {
    XtWaveEdits edits;
    if (w.edit.cut) edits.cut = XtWaveCut { w.edit.keepFrom, w.edit.keepTo };
    const PluginWaveEdit bwd = waveBackwardOf(w.encoded.get());
    edits.loops = loopsOf(w, bwd);
    edits.encode = encodeOf(w);
    edits.info = infoOf(w, bwd);   // v730
    return edits;
}

bool playedAsItsFile(const PluginPlayedWave& w, const XtWaveFile& own) {
    const XtWaveEdits e = playedWaveEdits(w);
    if (e.cut || e.encode || !e.loops) return false;
    const std::array<int64_t, 4> played { e.loops->loopStart, e.loops->loopEnd, e.loops->bwdStart, e.loops->bwdEnd };
    const std::array<int64_t, 4> its { own.loopStart, own.loopEnd, own.bwdStart, own.bwdEnd };
    return played == its && e.info == infoTaken(own);
}

std::optional<std::vector<uint8_t>> playedPcmWav(const PluginPlayedWave& w) {
    const int channels = std::min(kPlayedChannels, w.audio.getNumChannels());
    if (channels <= 0 || w.audio.getNumSamples() <= 0) return std::nullopt;
    std::vector<std::vector<float>> chans;
    for (int c = 0; c < channels; ++c)
        chans.emplace_back(w.audio.getReadPointer(c), w.audio.getReadPointer(c) + w.audio.getNumSamples());
    const std::vector<int16_t> imported = xtSynthImport(chans, w.rate, w.bits);   // interleaved frames
    return pcm16Wav(imported, channels);
}

std::optional<std::vector<uint8_t>> pcm16Wav(const std::vector<int16_t>& imported, int channels) {
    const size_t frames = imported.size() / static_cast<size_t>(channels);
    std::vector<std::vector<int>> parts(static_cast<size_t>(channels), std::vector<int>(frames));
    for (size_t i = 0; i < imported.size(); ++i)
        parts[i % static_cast<size_t>(channels)][i / static_cast<size_t>(channels)] = imported[i] * (1 << kLeftJustify);
    std::vector<const int*> rows;
    for (const auto& part : parts) rows.push_back(part.data());
    rows.push_back(nullptr);
    juce::MemoryBlock block;
    {
        juce::WavAudioFormat wav;
        auto stream = std::make_unique<juce::MemoryOutputStream>(block, false);
        std::unique_ptr<juce::AudioFormatWriter> writer(
            wav.createWriterFor(stream.get(), kXtRate, static_cast<unsigned>(channels), kXtBits, {}, 0));
        if (!writer) return std::nullopt;
        stream.release();   // the writer owns it now, and flushes it as it goes
        if (!writer->write(rows.data(), static_cast<int>(frames))) return std::nullopt;
    }
    const auto* data = static_cast<const uint8_t*>(block.getData());
    return std::vector<uint8_t>(data, data + block.getSize());
}
