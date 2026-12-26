// A V-Synth patch onto the processor: moved out of PluginProcessor.cpp as it stood (v683), which was near the kit's line
// limit.  Zone `zone` (a load's Current Zone, PluginPatchFiles.cpp) to the parameters, the effects, and the waves that
// zone names (PluginPatchParts.h, v736); every other zone to the synth as the patch's data (PluginZonePanel.h).
#include "PluginPatchParts.h"
#include "PluginProcessor.h"
#include "PluginShaper.h"
#include "XtArpeggioPatch.h"
#include "XtPatch.h"

void VSynthEmuProcessor::applyPatch(const std::string& name, const std::vector<uint8_t>& store, int zone,
                                    const juce::File& waveFolder, const PluginKit& kit,
                                    const juce::StringArray& missing) {
    compare_.stop();
    random_.forget();
    PluginShaper::forget(*this);   // v743: a template's setup is its own patch's
    XtSynth::Controls c = xtWithPatchArp(store, xtPatchControls(store, zone, xtControls()));   // and its arpeggio (v190)
    // Its waves first, for what they say of themselves
    std::array<PatchOscWave, 2> waves;
    juce::StringArray notes = missing;
    for (int k = 0; k < 2; ++k) waves[(size_t)k].find(waveFolder, xtPatchWaveNumber(store, zone, k), c, k, notes);
    setPatchControls(c);   // and the Multi Step Modulator stopped, as the XT's patch load does (PluginMsm.cpp, v193)
    PluginPatchParts::effects(*this, store);
    for (int k = 0; k < 2; ++k) PluginPatchParts::wave(*this, waves[(size_t)k], k);
    PluginZonePanel::loadZones(*this, store, waveFolder, zone, notes, kit);   // every zone but `zone` (v683)
    for (int z = 0; z < xtPatchZones(store); ++z)
        for (const auto& m : xtPatchMissing(store, z)) notes.addIfNotAlreadyThere(m);
    patchName_ = juce::String(name);
    patchNote_ = notes.joinIntoString(", ");
    apvts.state.setProperty("patchName", patchName_, nullptr);
    apvts.state.setProperty("patchNote", patchNote_, nullptr);
    if (!waves[0].found && !waves[1].found) setStatus("Patch: " + patchName_);
}
