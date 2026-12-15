// A wave saved as the XT saves one from the WAVE page: PluginWaveEdit.h's PluginWaveEdits::save (v489, d-8's file).
#include "PluginWaveEdit.h"
#include "PluginParamIds.h"
#include "PluginPlayedWave.h"
#include "PluginProcessor.h"
#include "PluginProject.h"
#include "XtFwWaveFile.h"
#include <array>

namespace {
// Where the session keeps each OSC's file (PluginProcessor.cpp's loads)
const std::array<const char*, 2> kFileKeys { "loadedFilePath", "loadedFilePath2" };
const juce::String kEdited = " edit", kWav = "wav";   // what Save Wave… offers: the wave's name with " edit", a .wav
} // namespace

juce::File PluginWaveEdits::fileOf(const VSynthEmuProcessor& p, int osc) {
    return juce::File(p.apvts.state.getProperty(kFileKeys[(size_t)(osc != 0)]).toString());
}

void PluginWaveEdits::save(VSynthEmuProcessor& p, int osc, const juce::File& to) {
    const juce::String name = "OSC " + juce::String(osc + 1), who = name + ": Save Wave: ";
    const juce::File from = fileOf(p, osc);
    const auto view = p.waveView(osc);
    if (!p.hasFileLoaded(osc) || !from.existsAsFile() || !view) return p.setStatus(who + "no file to save from");
    const XtWaveEdits edits = playedWaveEdits(played(p, osc, view->frames));   // v703: one builder, a project's too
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

void PluginWaveEdits::onPool(VSynthEmuProcessor& p, const juce::String& status,
                             std::function<juce::String(const std::atomic<bool>& stop)> job) {
    p.setStatus(status);
    p.addEncode([&p, run = std::move(job)](const std::atomic<bool>& stop) {
        const juce::String said = run(stop);
        if (said.isNotEmpty()) p.setStatus(said);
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
