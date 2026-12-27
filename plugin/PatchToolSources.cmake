# The tools on a patch and a Rhythm Kit in the plugin's target (v736, CMakeLists.txt at its line limit): PATCH Copy and
# RHYTHM Copy, and what comes after them in research/VSYNTH_FEATURES_PLAN.md's step 4.  A new file of theirs goes here.
target_sources(VSynthEmu PRIVATE
    Source/XtFwPatchCopy.cpp        # v736: rom.2's own copies
    Source/PluginPatchCopy.cpp      # one part of a patch or a key onto the one playing
    Source/PluginPatchParts.cpp     # a patch's effects, arpeggio and waves onto the processor, applyPatch's too
    Source/PluginZoneWaveMove.cpp   # a zone's values and waves onto the panel, the zone switch's too
    Source/UiPatchCopy.cpp          # their window
    Source/XtPatchCategory.cpp      # v738: a patch's Category
    Source/PluginPatchCategory.cpp  # the playing patch's, and the one browsed by
    Source/UiPatchCategory.cpp      # the categories as a menu
    Source/UiLibraryColumnFilter.cpp  # the LIBRARY page's patches by category
    Source/PluginHearing.cpp        # v739: what the synth hears in place of the parameters' patch
    Source/PluginCompare.cpp        # the saved patch, heard so
    Source/UiPatchCompare.cpp       # the patch box's Compare
    Source/UiPatchBoxMenu.cpp       # the patch box's menu, out of UiPatchBox.cpp
    Source/XtPatchBlend.cpp         # v740: a part of a patch moved towards another's
    Source/PluginRandom.cpp         # Randomize: factory patches' parts, and Back
    Source/UiPatchRandom.cpp        # its window
    Source/PluginKit.cpp            # v732: a Rhythm Kit loaded
    Source/PluginKitKeys.cpp        # v733: its 61 keys, the panel on one
    Source/PluginKitTools.cpp       # v735: its name, Init and Delete
    Source/UiPatchBoxKit.cpp        # v735: a kit's tools in the box
    Source/UiRhythmSwitch.cpp       # v732: its PATCH / RHYTHM switch
    Source/UiKitPage.cpp            # v733: the ZONES page in Rhythm mode
)
