// A wave saved as the XT saves one from the WAVE page: PluginWaveEdit.h's PluginWaveEdits::save (v489, d-8's file).
#include "PluginWaveEdit.h"
#include "PluginParamIds.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "XtFwWaveFile.h"
#include <array>

namespace {
// Where the session keeps each OSC's file (PluginProcessor.cpp's loads)
const std::array<const char*, 2> kFileKeys { "loadedFilePath", "loadedFilePath2" };
const juce::String kEdited = " edit", kWav = "wav";   // what Save Wave… offers: the wave's name with " edit", a .wav

// The loops the wave plays, in its frames: the forward loop the OSC's Loop Start and End (percents) as XtSynth reads
// them, the backward loop the session's or the wave's own (`bwd`), else the forward's
XtWaveLoops loopsOf(float startPercent, float endPercent, long frames, const PluginWaveEdit& bwd) {
    XtWaveLoops l { waveLoopFrame(startPercent, frames), waveLoopFrame(endPercent, frames), 0, 0 };
    l.bwdStart = bwd.backward ? bwd.bwdStart : l.loopStart;
    l.bwdEnd = bwd.backward ? bwd.bwdEnd : l.loopEnd;
    return l;
}

// The encode the saved wave needs to be what the synth plays (v491): the type the session encoded it as (`played`), at
// the OSC's Encode Depth, with the session's event edits; none where the wave plays LITE, or where the file's own encode
// (`own`) already is that, nothing cut and no event edits
std::optional<XtWaveEncode> encodeOf(int played, int own, const PluginWaveEdit& kept, int depth) {
    const bool asItsOwn = played == own && !kept.cut && kept.events.empty();
    if (played == 0 || asItsOwn) return std::nullopt;
    return XtWaveEncode { played, depth, kept.events };
}
} // namespace

juce::File PluginWaveEdits::fileOf(const VSynthEmuProcessor& p, int osc) {
    return juce::File(p.apvts.state.getProperty(kFileKeys[(size_t)(osc != 0)]).toString());
}

void PluginWaveEdits::save(VSynthEmuProcessor& p, int osc, const juce::File& to) {
    const juce::String name = "OSC " + juce::String(osc + 1), who = name + ": Save Wave: ";
    const juce::File from = fileOf(p, osc);
    const auto view = p.waveView(osc);
    if (!p.hasFileLoaded(osc) || !from.existsAsFile() || !view) return p.setStatus(who + "no file to save from");
    const PluginWaveEdit kept = edit(p, osc);
    XtWaveEdits edits;
    if (kept.cut) edits.cut = XtWaveCut { kept.keepFrom, kept.keepTo };
    const float start = p.raw(Params::oscId(osc, Params::kLoopStart));
    const float end = p.raw(Params::oscId(osc, Params::kLoopEnd));
    edits.loops = loopsOf(start, end, view->frames, backward(p, osc));
    int played = 0, own = -1;
    {
        const juce::ScopedLock lock(p.bufferLock_);
        played = p.wave_[osc].encoded ? p.wave_[osc].encoded->type : 0;
        own = p.wave_[osc].ownType;
    }
    const int depth = juce::roundToInt(p.raw(Params::oscId(osc, Params::kEncodeDepth)));
    edits.encode = encodeOf(played, own, kept, depth);
    juce::MemoryBlock bytes;
    if (!from.loadFileAsData(bytes)) return p.setStatus(who + "couldn't read " + from.getFileName());
    std::vector<uint8_t> wave((const uint8_t*)bytes.getData(), (const uint8_t*)bytes.getData() + bytes.getSize());
    p.addEncode([&p, wave = std::move(wave), edits, to, from, osc, name, who](const std::atomic<bool>&) {
        std::vector<uint8_t> file;
        std::string why;
        if (!xtFwWaveFile(wave, file, &why, edits)) return p.setStatus(who + juce::String(why));
        if (!to.replaceWithData(file.data(), file.size()))
            return p.setStatus(who + "couldn't write " + to.getFileName());
        {
            const juce::ScopedLock lock(p.bufferLock_);
            p.wave_[osc].saved = to;
            p.wave_[osc].savedFrom = from;
        }
        p.setStatus(name + ": Saved " + to.getFileName());
        p.triggerAsyncUpdate();   // the OSC on the saved file, on the message thread (loadSaved)
    });
}

juce::File PluginWaveEdits::offered(const juce::File& from) {
    if (slotOfFile(from)) return nextSlotFile(from.getParentDirectory(), patchNameOfFile(from) + kEdited, kWav);
    return from.getSiblingFile(from.getFileNameWithoutExtension() + kEdited + "." + kWav);
}

void PluginWaveEdits::loadSaved(VSynthEmuProcessor& p) {
    for (int osc = 0; osc < static_cast<int>(kFileKeys.size()); ++osc) {
        juce::File to, from;
        {
            const juce::ScopedLock lock(p.bufferLock_);
            std::swap(to, p.wave_[osc].saved);
            std::swap(from, p.wave_[osc].savedFrom);
        }
        if (to.existsAsFile() && fileOf(p, osc) == from) p.loadFile(to, osc);
    }
}
