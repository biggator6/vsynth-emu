// A patch's parts onto the processor: see PluginPatchParts.h (v736).
#include "PluginPatchParts.h"
#include "PluginParamIds.h"
#include "PluginPatchFiles.h"
#include "PluginPatchSave.h"
#include "PluginProcessor.h"
#include "XtArpeggioPatch.h"
#include "XtPatch.h"
#include "XtSynthZones.h"
#include <utility>

namespace {
void hostSets(VSynthEmuProcessor& p, const juce::String& id, int value) {
    if (auto* prm = p.apvts.getParameter(id)) prm->setValueNotifyingHost(prm->convertTo0to1((float)value));
}
} // namespace

void PatchOscWave::find(const juce::File& folder, int number, XtSynth::Controls& c, int osc,
                        juce::StringArray& notes) {
    XtSynth::OscControls& o = oscSettings(c, osc);
    if (o.oscType != 1 || number <= 0) return;
    file = findWave(folder, number);
    std::string why;
    const bool there = file.existsAsFile();
    found = there && readVSynthWave(file, wave, &why);
    plain = there && !found && !isVSynthWave(file);
    const juce::String said = why.empty() ? juce::String() : ": " + juce::String(why);
    if (found) xtWaveOntoControls(wave, o);
    else if (!plain) notes.add("no wave " + juce::String(number) + said);
}

bool PluginPatchParts::now(const VSynthEmuProcessor& p, int slot, std::vector<uint8_t>& store,
                           std::string* why) {
    std::vector<uint8_t> bytes;
    XtPatchFile read;
    if (!patchFileOf(p, PatchToSave { slot, p.getPatchName() }, bytes, why)) return false;
    if (!xtPatchRead(bytes.data(), bytes.size(), read, why)) return false;
    store = std::move(read.store);
    return true;
}

void PluginPatchParts::zone(VSynthEmuProcessor& p, const std::vector<uint8_t>& store, int zone) {
    const XtSynth::Controls was = p.currentControls();
    XtSynth::Controls c = xtPatchControls(store, zone, was);
    xtSystemOn(c, was);
    xtSharedOn(c, was);
    c.loop = was.loop;   // a wave that loops whatever its switch says goes on so
    c.osc2.loop = was.osc2.loop;
    PluginZonePanel::put(p, c, {});
}

void PluginPatchParts::effects(VSynthEmuProcessor& p, const std::vector<uint8_t>& store) {
    for (const XtPatchFx& fx : xtPatchEffects(store)) {
        const char* knob = VSynthEmuProcessor::fxKnobOf(fx.id);
        if (knob != nullptr) hostSets(p, knob, fx.value);
        else p.setFxParam(fx.id, fx.value);
    }
    p.fx_.patchPending = true;
}

void PluginPatchParts::steps(VSynthEmuProcessor& p, const std::vector<uint8_t>& store) {
    const XtSynth::Controls c = xtWithPatchArp(store, xtPatchControls(store, 0, p.currentControls()));
    p.writeArpControls(c);
    p.writeMsmControls(c);
}

void PluginPatchParts::wave(VSynthEmuProcessor& p, const PatchOscWave& w, int osc) {
    hostSets(p, Params::oscId(osc, Params::kEncodeType), 0);   // Auto: each wave's own
    PluginWaveEdits::forget(p, osc);   // a patch's wave is a wave of its own: no edit kept (v479)
    if (w.found) p.takeWave(w.wave, w.file, osc);
    else if (w.plain) p.loadFile(w.file, osc, false);   // as the plugin plays a plain file, the patch's settings kept
    else p.unloadWave(osc);
}

void PluginPatchParts::keep(VSynthEmuProcessor& p, const std::vector<uint8_t>& store, int slot) {
    if (slot == 0) {
        p.apvts.state.setProperty("patchStore", juce::Base64::toBase64(store.data(), store.size()), nullptr);
        return;
    }
    PluginKit kit = kitFromState(p.apvts.state);
    kit.stores[(size_t)slot - 1] = store;
    kitToState(p.apvts.state, kit);
}

void PluginPatchParts::missing(VSynthEmuProcessor& p, const juce::StringArray& notes) {
    juce::StringArray all = juce::StringArray::fromTokens(p.patchNote_, ",", "");
    all.trim();
    all.removeEmptyStrings();
    for (const juce::String& note : notes) all.addIfNotAlreadyThere(note);
    p.patchNote_ = all.joinIntoString(", ");
    p.apvts.state.setProperty("patchNote", p.patchNote_, nullptr);
}
