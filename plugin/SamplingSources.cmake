# The sampler and the SAMPLING page in the plugin's target: CMakeLists.txt includes this after its own list (v723: moved
# out of it as they stood, that file at its line limit), and the WAVE page's edits of the samples (v727).  A new file of
# theirs goes here.
target_sources(VSynthEmu PRIVATE
    Source/PluginSampleEdit.cpp  # v727: the XT's SAMPLE edits on an OSC's wave, and Undo
    Source/PluginSampleEditRun.cpp   # v728: their job, out of it
    Source/UiSampleEditRow.cpp   # v727: their row on the WAVE page
    Source/UiWaveEditSamples.cpp
    Source/XtFwWaveAids.cpp      # v729: the SAMPLE screens' aids, rom.2's own, and their row
    Source/UiWaveEditAids.cpp
    Source/UiWaveAidsRow.cpp
    Source/UiWaveInfo.cpp
    Source/UiLoopMeter.cpp
    Source/UiValueBar.cpp        # v729: a number in a bar, both rows'
    Source/PluginSampling.cpp    # v721: the SAMPLING page's recorder
    Source/PluginSamplingRoute.cpp   # v724: its routing through the effect chip
    Source/PluginSamplingSettings.cpp    # v725: its settings, out of PluginSampling.cpp
    Source/PluginSamplingTemplates.cpp   # v725: the eight templates that hold them
    Source/XtFwTemplates.cpp
    Source/UiAsk.cpp             # v725: a question and a name's editor, the LIBRARY page's too
    Source/UiSamplingTemplates.cpp
    Source/UiSamplingCards.cpp   # v724: the page's cards' tables
    Source/UiSamplingMeter.cpp
    Source/UiSamplingPage.cpp
    Source/UiSamplingRows.cpp    # v723: a card's switches and knobs
    Source/PluginShaper.cpp      # v743: Sound Shaper: the update's templates, their controls, the Virtual Pad
    Source/PluginShaperIds.cpp
    Source/UiShaperControls.cpp
    Source/UiShaperEffects.cpp
    Source/UiShaperPad.cpp
    Source/UiShaperPage.cpp
    Source/XtShaper.cpp
    Source/XtShaperPad.cpp
    Source/XtUpdateFile.cpp
    Source/XtSampling.cpp    # v721: the sampler at the synth's output
    Source/XtSampler.cpp
    Source/XtSamplerLevels.cpp   # v722: Trigger Level's words
    Source/XtMetronome.cpp       # v723: its metronome
    Source/XtMetronomeSound.cpp
)
