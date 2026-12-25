// A V-Synth patch onto the processor: moved out of PluginProcessor.cpp as it stood (v683), which was near the kit's line
// limit.  Zone `zone` (a load's Current Zone, PluginPatchFiles.cpp) to the parameters, the effects, and the waves that
// zone names; every other zone to the synth as the patch's data (PluginZonePanel.h).
#include "PluginParamIds.h"
#include "PluginPatchFiles.h"
#include "PluginProcessor.h"
#include "XtArpeggioPatch.h"
#include "XtPatch.h"

void VSynthEmuProcessor::applyPatch(const std::string& name, const std::vector<uint8_t>& store, int zone,
                                    const juce::File& waveFolder, const PluginKit& kit,
                                    const juce::StringArray& missing) {
    XtSynth::Controls c = xtWithPatchArp(store, xtPatchControls(store, zone, xtControls()));   // and its arpeggio (v190)
    // Its waves first, for what they say of themselves
    juce::File files[2];
    XtWaveFile waves[2];
    bool found[2] = {}, plain[2] = {};
    juce::StringArray notes = missing;
    for (int k = 0; k < 2; ++k) {
        XtSynth::OscControls& o = k ? c.osc2 : static_cast<XtSynth::OscControls&>(c);
        const int number = xtPatchWaveNumber(store, zone, k);
        if (o.oscType != 1 || number <= 0) continue;
        files[k] = findWave(waveFolder, number);
        std::string why;
        const bool there = files[k].existsAsFile();
        found[k] = there && readVSynthWave(files[k], waves[k], &why);
        plain[k] = there && !found[k] && !isVSynthWave(files[k]);   // a plain file a save put in the project (v677)
        const juce::String said = why.empty() ? juce::String() : ": " + juce::String(why);
        if (found[k]) xtWaveOntoControls(waves[k], o);
        else if (!plain[k]) notes.add("no wave " + juce::String(number) + said);
    }
    setPatchControls(c);   // and the Multi Step Modulator stopped, as the XT's patch load does (PluginMsm.cpp, v193)
    for (int k = 0; k < 2; ++k)
        if (auto* p = apvts.getParameter(Params::oscId(k, Params::kEncodeType))) p->setValueNotifyingHost(p->convertTo0to1(0.0f));   // Auto: each wave's own
    for (const auto& fx : xtPatchEffects(store)) {
        const char* knob = fxKnobOf(fx.id);
        if (!knob) { setFxParam(fx.id, fx.value); continue; }
        if (auto* p = apvts.getParameter(knob)) p->setValueNotifyingHost(p->convertTo0to1((float)fx.value));
    }
    fxPatchPending_ = true;
    for (int k = 0; k < 2; ++k) {
        PluginWaveEdits::forget(*this, k);   // a patch's wave is a wave of its own: no edit kept (v479)
        if (found[k]) takeWave(waves[k], files[k], k);
        else if (plain[k]) loadFile(files[k], k, false);   // played as the plugin plays a plain file, the patch's settings kept
        else unloadWave(k);
    }
    PluginZonePanel::loadZones(*this, store, waveFolder, zone, notes, kit);   // every zone but `zone` (v683)
    for (int z = 0; z < xtPatchZones(store); ++z)
        for (const auto& m : xtPatchMissing(store, z)) notes.addIfNotAlreadyThere(m);
    patchName_ = juce::String(name);
    patchNote_ = notes.joinIntoString(", ");
    apvts.state.setProperty("patchName", patchName_, nullptr);
    apvts.state.setProperty("patchNote", patchNote_, nullptr);
    if (!found[0] && !found[1]) setStatus("Patch: " + patchName_);
}
