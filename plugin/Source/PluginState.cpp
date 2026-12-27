// A session's state for the host: the parameters, the effects' edits by ID, and the paths and patch store a project needs
// back.  Moved here from PluginProcessor.cpp in v172, when what doesn't come back began to say so: a wave whose file has
// gone, and a patch's zone waves that aren't in its folder, go with what isn't here of the patch and in the status line.
#include "PluginProcessor.h"
#include "PluginParamIds.h"

void VSynthEmuProcessor::getStateInformation(juce::MemoryBlock& destData) {
    midi_.edits.flush();   // v462: a MIDI edit not yet on its parameter goes with it
    auto state = apvts.copyState();
    juce::String edits;
    for (int id = 0; id < PluginFxState::kIds; ++id) {
        const int v = fx_.edits[id].load(std::memory_order_relaxed);
        if (v != PluginFxState::kNoEdit) edits << id << "=" << v << ",";
    }
    state.setProperty("fxEdits", edits, nullptr);
    state.setProperty("midiMap", midi_.learn.toText(), nullptr);   // v463: MIDI learn's, by parameter ID (d-4)
    vc2PatchToState(vc2Patch_, state);   // PluginVc2Patch.cpp, v452: the VC-2 patch's store and name
    vc2Play().mics().toState(state);   // v807
    vc2Play().chords().toState(state);   // v809
    vc2Play().palette().toState(state);   // v814
    vc2Play().ownWaves().toState(state);   // v810
    PluginWaveEdits::toState(*this, state);   // v479: the WAVE page's edits of each OSC's wave
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void VSynthEmuProcessor::setStateInformation(const void* data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (!xml || !xml->hasTagName(apvts.state.getType()))
        return;

    const juce::ValueTree saved = juce::ValueTree::fromXml(*xml);
    const bool hadSplits = saved.getChildWithProperty("id", Params::zoneUpperId(0)).isValid();   // v195 on
    compare_.stop();
    random_.forget();
    midi_.edits.drop();   // v462: the session's values, not a MIDI edit made before it came
    apvts.replaceState(saved);
    restoreArpPattern();   // v190: a session before it has none
    for (auto& e : fx_.edits) e.store(PluginFxState::kNoEdit, std::memory_order_relaxed);
    for (const auto& pair : juce::StringArray::fromTokens(apvts.state.getProperty("fxEdits").toString(), ",", ""))
        if (pair.contains("=")) setFxParam(pair.upToFirstOccurrenceOf("=", false, false).getIntValue(),
                                           pair.fromFirstOccurrenceOf("=", false, false).getIntValue());
    fx_.patchPending = true;
    midi_.learn.fromText(apvts.state.getProperty("midiMap").toString());   // v463: none from a session before it

    // The firmware image and the file, if their paths were persisted
    const juce::String rom = apvts.state.getProperty("romPath").toString();
    if (rom.isNotEmpty() && !xtSynthRomReady() && juce::File(rom).existsAsFile())
        openRom(juce::File(rom));
    // v499: a mode a build, each restoring its own: the VC-2's patch (v452: none from a session before it), or the
    // V-Synth's waves, patch and zones below.  A session saved before v499 in the other mode has that mode's, passed
    // over
    if (mode_ == PluginMode::vc2) {
        vc2PatchFromState(vc2Patch_, apvts.state);
        vc2Play().mics().fromState(apvts.state);   // v807
        vc2Play().chords().fromState(apvts.state);   // v809
        vc2Play().palette().fromState(apvts.state);   // v814
        vc2Play().ownWaves().fromState(apvts.state);   // v810
        return;
    }
    juce::StringArray gone;   // what the session names and isn't here now
    PluginWaveEdits::fromState(*this, apvts.state);   // v479: before the waves, whose encodes put them on
    for (int k = 0; k < 2; ++k) {
        const juce::String path = apvts.state.getProperty(k ? "loadedFilePath2" : "loadedFilePath").toString();
        if (path.isEmpty()) continue;
        const juce::File f(path);
        if (f.existsAsFile())
            loadFile(f, k, false);
        else
            gone.add(juce::String(k ? "OSC 2" : "OSC 1") + "'s wave " + f.getFileName() + ", not in " +
                     f.getParentDirectory().getFullPathName());
    }
    patchName_ = apvts.state.getProperty("patchName").toString();
    patchNote_ = apvts.state.getProperty("patchNote").toString();
    PluginZonePanel::restoreZones(*this, gone, hadSplits);   // PluginZones.cpp; the panel's zone too (v683)
    // What the session said already is left as it was; anything new goes with it, and in the status line
    juce::StringArray fresh;
    for (const auto& n : gone)
        if (!(", " + patchNote_ + ", ").contains(", " + n + ", ")) fresh.add(n);
    if (fresh.isEmpty()) return;
    patchNote_ << (patchNote_.isEmpty() ? "" : ", ") << fresh.joinIntoString(", ");
    setStatus("Not here: " + fresh.joinIntoString(", "));
}
