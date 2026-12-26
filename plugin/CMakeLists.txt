cmake_minimum_required(VERSION 3.22)
project(VSynthEmu VERSION 0.1.7)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(Platform.cmake)   # v493: VSE_COPY_PLUGIN, VSE_LTO and the compiler, by platform (Windows: BUILD_WINDOWS.md)

# ─── JUCE ────────────────────────────────────────────────────────────────────
# JUCE 8.0.7 (10a5896) is the submodule at ./JUCE (.gitmodules). In a fresh clone:
#   git submodule update --init JUCE
# Or point JUCE_PATH at another checkout of it.

# Local JUCE path (adjust if needed)
set(JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE"
    CACHE PATH "Path to JUCE framework")

if(NOT EXISTS "${JUCE_PATH}/CMakeLists.txt")
    message(FATAL_ERROR
        "JUCE not found at ${JUCE_PATH}. "
        "Clone JUCE alongside this directory or set JUCE_PATH.")
endif()

add_subdirectory(${JUCE_PATH} JUCE)

# ─── Plugin Target ───────────────────────────────────────────────────────────
juce_add_plugin(VSynthEmu
    COMPANY_NAME            "Gato Gordo Labs"
    # JUCE's default id is com.<company>.<target>, which would hold the name's spaces
    BUNDLE_ID               com.GatoGordoLabs.VSynthEmu
    # The AU's identity (aumu VsEm Gato) and the VST3's class id, which JUCE builds from these two codes: a new code is a
    # new plugin to every host, so sessions saved with the old one don't find it (Ystu until v186, the user's choice).
    PLUGIN_MANUFACTURER_CODE Gato
    PLUGIN_CODE             VsEm
    FORMATS                 VST3 AU   # no Standalone from v650 (VC2_MODE_PLAN.md step 6, d-8): heard in a host
    PRODUCT_NAME            "V-Synth Emu"

    IS_SYNTH                TRUE
    NEEDS_MIDI_INPUT        TRUE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    # The EXT IN OSCs' input (v207) is the host's from v650, the host asking for the microphone: the Standalone's
    # MICROPHONE_PERMISSION_* went with it

    COPY_PLUGIN_AFTER_BUILD ${VSE_COPY_PLUGIN}
    # The manifest helper cannot load the ad-hoc-signed bundle on macOS 27
    # ("couldn't be loaded", though dlopen works); moduleinfo.json is optional.
    VST3_AUTO_MANIFEST      FALSE
)

# ─── Sources ─────────────────────────────────────────────────────────────────
target_sources(VSynthEmu PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginParams.cpp
    Source/PluginParamsOsc.cpp
    Source/PluginStartOffset.cpp
    Source/PluginWaveEdit.cpp
    Source/PluginWaveCut.cpp
    Source/PluginWaveEvents.cpp
    Source/PluginWaveSave.cpp
    Source/PluginParamsCosm.cpp
    Source/PluginParamsTone.cpp
    Source/PluginControlReads.cpp
    Source/PluginControlsRead.cpp
    Source/PluginControlsWrite.cpp
    Source/PluginCosmControls.cpp
    Source/PluginOsc2Controls.cpp
    Source/PluginArp.cpp
    Source/PluginSetting.cpp
    Source/PluginMsm.cpp
    Source/PluginZones.cpp
    Source/PluginZonePanel.cpp      # v683: the switch between zones
    Source/PluginZoneWaves.cpp      # v732: the waves a patch's zones play, a kit's among them
    Source/PluginKit.cpp            # v732: a Rhythm Kit loaded
    Source/PluginKitKeys.cpp        # v733: its 61 keys, the panel on one
    Source/PluginKitTools.cpp       # v735: its name, Init and Delete
    Source/PluginPatchApply.cpp     # v683: applyPatch, moved out of PluginProcessor.cpp
    Source/PluginPatchFiles.cpp
    Source/PluginPresetWaves.cpp
    Source/PluginProject.cpp
    Source/PluginFactoryBank.cpp
    Source/PluginPatchSave.cpp
    Source/PluginPatchInit.cpp
    Source/PluginProjectSave.cpp
    Source/PluginProjectWaves.cpp   # v703: a wave from outside a saved project
    Source/PluginPlayedWave.cpp     # v703: what plays a wave, and Save Wave's edits of it
    Source/PluginLibrary.cpp        # v611: a project as the LIBRARY page lists it
    Source/PluginLibraryEdits.cpp   # v612: and edits it
    Source/PluginLibraryFile.cpp    # v613: and New, Save, Save As, Clean, Import Wave
    Source/PluginEncodes.cpp
    Source/PluginEffects.cpp
    Source/PluginState.cpp
    Source/PluginWaveView.cpp
    Source/PluginProcess.cpp
    Source/UiLook.cpp
    Source/UiKnob.cpp
    Source/UiHeader.cpp
    Source/UiPatchBox.cpp
    Source/UiPatchBoxKit.cpp        # v735: a kit's tools in the box
    Source/UiPatchSave.cpp
    Source/UiPatchList.cpp          # v732: what the patch box browses, patches or kits
    Source/UiRhythmSwitch.cpp       # v732: its PATCH / RHYTHM switch
    Source/UiPageBar.cpp
    Source/UiSkin.cpp               # v720: the skins' palettes, the one worn and kept
    Source/UiViewMenu.cpp           # v719: the View menu, the window's sizes; v720 the skins
    Source/UiWindowSize.cpp
    Source/UiZoneSelector.cpp       # v684: the panel's zone at the page bar's right end
    Source/UiTypedValue.cpp         # v686: a bar's value typed
    Source/UiStartKnobs.cpp         # v688: the WAVE page's Start Offset, coarse and fine
    Source/UiWaveEditSight.cpp      # v689: the WAVE page's points kept in sight when zoomed
    Source/UiNextEvent.cpp          # v690: the WAVE page's NEXT NOTE, the step STEP's next note plays
    Source/PluginMsmCc.cpp          # v691: the MSM's tracks to MIDI CC, into MIDI learn
    Source/UiStructureFlow.cpp      # v695: the Structure's flow beside its box
    Source/UiPath.cpp
    Source/UiFooter.cpp
    Source/UiEditor.cpp
    Source/UiEditorView.cpp         # v719: its size and the View menu
    Source/UiControls.cpp
    Source/UiFacedPanel.cpp
    Source/UiOscPanel.cpp
    Source/UiCosmPanel.cpp
    Source/UiTripColumn.cpp
    Source/UiRack.cpp
    Source/UiTabs.cpp
    Source/UiBlockKinds.cpp
    Source/UiBlockColours.cpp
    Source/UiDetailTables.cpp
    Source/UiWatch.cpp
    Source/UiFields.cpp
    Source/UiEnvelope.cpp
    Source/UiLfo.cpp
    Source/UiRoutes.cpp
    Source/UiDetails.cpp
    Source/UiOverviews.cpp
    Source/UiLowerPanel.cpp
    Source/UiControlGrid.cpp
    Source/UiCard.cpp
    Source/UiPages.cpp
    Source/UiMsm.cpp Source/UiMsmMenu.cpp
    Source/UiBars.cpp
    Source/UiMatrix.cpp
    Source/UiModPage.cpp
    Source/UiArpPattern.cpp
    Source/UiArpPatternEdit.cpp
    Source/UiArpRecord.cpp
    Source/UiPlayPage.cpp
    Source/UiZoneStrip.cpp
    Source/UiZonesPage.cpp
    Source/UiKitPage.cpp            # v733: the ZONES page in Rhythm mode
    Source/UiLibraryPage.cpp        # v611: the LIBRARY page, its panes and columns
    Source/UiLibraryPane.cpp
    Source/UiLibraryColumn.cpp
    Source/UiLibraryColumnEdit.cpp
    Source/UiLibraryPaneEdit.cpp    # v612: their edits
    Source/UiLibraryPaneFile.cpp    # v613: their project's actions
    Source/UiWaveDisplay.cpp
    Source/UiWaveEdit.cpp
    Source/UiWaveEditPaint.cpp
    Source/UiWaveEditEvents.cpp
    Source/UiWavePage.cpp
    Source/UiTripPad.cpp
    Source/UiShowingTimer.cpp
    Source/FxPanel.cpp
    Source/ContentClassifier.cpp
    Source/XtSoloEncoder.cpp
    Source/XtEnvelope.cpp
    Source/XtLfo.cpp
    Source/XtOsc.cpp
    Source/XtCosm.cpp
    Source/XtAnalog.cpp
    Source/XtSoloVoice.cpp
    Source/XtLinearPlayer.cpp
    Source/XtLitePlayer.cpp
    Source/XtSynth.cpp
    Source/XtSynthStart.cpp
    Source/XtSynthOscStart.cpp
    Source/XtSynthTrip.cpp
    Source/XtSynthBlock.cpp
    Source/XtSynthTva.cpp
    Source/XtSynthClock.cpp
    Source/XtSynthOut.cpp
    Source/XtSynthPreview.cpp
    Source/XtPreview.cpp
    Source/XtSynthEncode.cpp
    Source/XtSynthImport.cpp
    Source/XtSinc.cpp
    Source/XtRateOut.cpp
    Source/XtExtIn.cpp
    Source/XtSynthArp.cpp
    Source/XtSynthZones.cpp
    Source/XtSynthNotes.cpp
    Source/XtSynthUpdate.cpp
    Source/XtSynthKnobs.cpp
    Source/XtSynthEnvKnobs.cpp
    Source/XtSynthMsm.cpp
    Source/XtMsm.cpp
    Source/XtMsmTrack.cpp Source/XtMsmGraph.cpp
    Source/XtMsmPatch.cpp
    Source/XtTempoTicks.cpp
    Source/XtArpeggio.cpp
    Source/XtArpeggioStep.cpp
    Source/XtArpeggioMotifs.cpp
    Source/XtArpeggioPatch.cpp
    Source/XtArpPatternEdit.cpp
    Source/XtArpRecorder.cpp       # v741: Real Rec and Step Rec
    Source/XtArpRecorderKeys.cpp
    Source/XtArpRecording.cpp
    Source/XtSynthRom.cpp
    Source/XtMultiBandPlayer.cpp
    Source/Sh4Interp.cpp
    Source/Sh4Setup.cpp
    Source/PluginRom.cpp
    Source/PluginAppFolder.cpp
    Source/XtFirmware.cpp
    Source/XtFwEncode.cpp
    Source/XtFwEvents.cpp
    Source/XtFwMachine.cpp
    Source/XtFiles.cpp
    Source/XtPatchStore.cpp
    Source/XtWaveFile.cpp
    Source/XtDiskImage.cpp
    Source/XtPresetWaves.cpp
    Source/XtProject.cpp
    Source/XtProjectNames.cpp
    Source/XtProjectImport.cpp
    Source/XtFwImport.cpp
    Source/XtProjectClean.cpp
    Source/XtProjectEdit.cpp
    Source/XtProjectEditPut.cpp
    Source/XtProjectEditMany.cpp
    Source/XtProjectEditClean.cpp
    Source/XtProjectEditImport.cpp
    Source/XtProjectSave.cpp
    Source/XtFwClean.cpp
    Source/XtFwSave.cpp
    Source/XtFwPatchFile.cpp
    Source/XtFwFileOut.cpp
    Source/XtFwWaveEdit.cpp
    Source/XtFwWaveFile.cpp
    Source/XtFwWaveLoad.cpp
    Source/XtFwPatchInit.cpp
    Source/XtPatchIds.cpp
    Source/XtPatch.cpp
    Source/XtFxChip.cpp
    Source/XtFxControl.cpp
    Source/XtFxUnit.cpp
    Source/XtFxImage.cpp
    Source/XtFxInput.cpp
    Source/XtFxSampling.cpp
    Source/PluginExtIn.cpp
    Source/PluginVc2Params.cpp
    Source/PluginVc2Patch.cpp
    Source/PluginVc2Play.cpp
    Source/PluginVc2Fx.cpp
    Source/PluginRender.cpp
    Source/XtHostInput.cpp
    Source/XtFxValueText.cpp
    Source/XtBuildId.cpp
)
include(Vc2Sources.cmake)   # the VC-2 mode's ports, rom.4's (v251: moved out of this list as they stood)
include(SamplingSources.cmake)   # the sampler and its page (v723)
include(PatchToolSources.cmake)  # PATCH Copy and what follows it (v736)
include(Vc2UiSources.cmake)   # the VC-2 mode's pages in the editor (v453)
include(MidiSources.cmake)    # the plugin's MIDI ahead of the firmware's (v462)

# ─── Which build this is ─────────────────────────────────────────────────────
# Worked out at every build, not at configure, so it can't go stale.  It rewrites the file only when the id changes.
# v716: a release's build (release.yml) is named by its version, the one project() gives the hosts, not git's vNN sha
set(VSE_RELEASE_VERSION "" CACHE STRING "A release's version, its build id (release.yml); empty: git's vNN sha")
if(NOT VSE_RELEASE_VERSION STREQUAL "" AND NOT VSE_RELEASE_VERSION STREQUAL PROJECT_VERSION)
    message(FATAL_ERROR "VSE_RELEASE_VERSION is ${VSE_RELEASE_VERSION}, project() ${PROJECT_VERSION}: one release, one version")
endif()
set(XT_BUILD_ID_H "${CMAKE_CURRENT_BINARY_DIR}/generated/XtBuildIdGenerated.h")
add_custom_target(VSynthEmuBuildId
    COMMAND "${CMAKE_COMMAND}" "-DREPO=${CMAKE_CURRENT_SOURCE_DIR}/.." "-DOUT=${XT_BUILD_ID_H}"
            "-DRELEASE=${VSE_RELEASE_VERSION}" -P "${CMAKE_CURRENT_SOURCE_DIR}/BuildId.cmake"
    BYPRODUCTS "${XT_BUILD_ID_H}"
    VERBATIM)
set_source_files_properties(Source/XtBuildId.cpp PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}/generated")

# ─── JUCE Modules ────────────────────────────────────────────────────────────
# A plugin target's set-up past its sources (v462: the instrument's and the effect build's, FxPlugin.cmake): the build
# id first, the JUCE modules, the definitions, and the one mode it plays (v499, PluginMode.h: vsynth or vc2)
function(vse_plugin_setup target mode)
    add_dependencies(${target} VSynthEmuBuildId)
    target_link_libraries(${target} PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_basics
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_basics
        juce::juce_recommended_config_flags
        ${VSE_LTO}
        juce::juce_recommended_warning_flags
    )
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        VSE_PLUGIN_MODE=${mode}
    )
endfunction()
vse_plugin_setup(VSynthEmu vsynth)   # the instrument: the V-Synth (v499)
include(FxPlugin.cmake)   # the effect build (v462), on the sources above

include(Tests.cmake)   # the processor's tests and VSynthEmuVerify (v683: moved out of this file as they stood)
