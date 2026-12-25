# The tools on a patch and a Rhythm Kit in the plugin's target (v736, CMakeLists.txt at its line limit): PATCH Copy and
# RHYTHM Copy, and what comes after them in research/VSYNTH_FEATURES_PLAN.md's step 4.  A new file of theirs goes here.
target_sources(VSynthEmu PRIVATE
    Source/XtFwPatchCopy.cpp        # v736: rom.2's own copies
    Source/PluginPatchCopy.cpp      # one part of a patch or a key onto the one playing
    Source/PluginPatchParts.cpp     # a patch's effects, arpeggio and waves onto the processor, applyPatch's too
    Source/PluginZoneWaveMove.cpp   # a zone's values and waves onto the panel, the zone switch's too
    Source/UiPatchCopy.cpp          # their window
)
