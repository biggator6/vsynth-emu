# ─── Tests of the processor (not built by default) ───────────────────────────
# Moved out of CMakeLists.txt as they stood (v683), which was at the kit's line limit; CMakeLists.txt includes this after
# the plugin's targets.
# A test linked to the plugin's shared code, with JUCE's headers and settings as that code sees them
function(vse_add_test name)
    add_executable(${name} EXCLUDE_FROM_ALL ${ARGN})
    target_link_libraries(${name} PRIVATE VSynthEmu)
    target_include_directories(${name} PRIVATE $<TARGET_PROPERTY:VSynthEmu,INCLUDE_DIRECTORIES>)
    target_compile_definitions(${name} PRIVATE $<TARGET_PROPERTY:VSynthEmu,COMPILE_DEFINITIONS>)
endfunction()
vse_add_test(VSynthEmuTest Tests/PluginTest.cpp)   # the XT path end to end
vse_add_test(VSynthEmuTeardownTest Tests/TeardownTest.cpp Tests/TestMain.cpp Tests/TestWave.cpp)   # closed mid-encode
vse_add_test(VSynthEmuWaveFileTest Tests/WaveFileTest.cpp)     # a wave whose header claims more than its data holds
vse_add_test(VSynthEmuRestoreTest Tests/RestoreTest.cpp Tests/TestMain.cpp Tests/TestWave.cpp)   # reopened, parts gone
vse_add_test(VSynthEmuRomTest Tests/RomTest.cpp Tests/RomWavesTest.cpp Tests/RomWavesShownTest.cpp Tests/TestMain.cpp Tests/TestNote.cpp)   # another image while one plays; the VC-2's waves at the start (v504), and what its PCM OSC shows of them (v704)
# The harnesses' switches set in the plugin's environment, which it doesn't read
vse_add_test(VSynthEmuSwitchTest Tests/SwitchTest.cpp Tests/TestMain.cpp Tests/TestNote.cpp Tests/TestWave.cpp)
# A firmware routine that loops, on each way the plugin runs one: it gives up within its step limit
vse_add_test(VSynthEmuStepTest Tests/StepTest.cpp Tests/TestMain.cpp Tests/TestNote.cpp Tests/TestWave.cpp)
# The firmware's disk image reader on damaged images: refused, or each cluster once
vse_add_test(VSynthEmuDiskImageTest Tests/DiskImageTest.cpp Tests/TestMain.cpp)
# XtSynth's arpeggiator heard: a note a quarter at two tempos, the Switch off, the Hold pedal (v189)
# its recorders (v741)
vse_add_test(VSynthEmuArpTest Tests/ArpTest.cpp Tests/ArpRecordTest.cpp Tests/TestAllocations.cpp
             Tests/TestMain.cpp)
# The arpeggio's plugin side: its parameters, a patch's arpeggio, a session's, and a chord through the processor (v190);
# then the Multi Step Modulator's: its parameters, the image's patches with it on, a note, a patch's load stopping it (v193);
# the VC-2's parameters against rom.4 (v451), and a .p02 onto them and the session (v452); XtSynth's panel (v682) and
# the processor's zone switch (v683)
vse_add_test(VSynthEmuArpPluginTest Tests/ArpPluginTest.cpp Tests/MsmPluginTest.cpp Tests/MsmCcPluginTest.cpp Tests/ZonePluginTest.cpp Tests/ZonePanelTest.cpp
             Tests/Vc2ParamPluginTest.cpp Tests/Vc2PatchPluginTest.cpp Tests/StartOffsetPluginTest.cpp Tests/TestMain.cpp
             Tests/Vc2PatchSaveTest.cpp Tests/Vc2CosmTypePluginTest.cpp   # a VC-2 patch's save, a COSM's types (v802)
             Tests/Vc2ProjectSaveTest.cpp Tests/Vc2ManageTest.cpp   # a VC-2 project's (v803), its patches managed (v804)
             Tests/Vc2MicsTest.cpp Tests/Vc2ChordsTest.cpp Tests/Vc2PaletteTest.cpp Tests/Vc2WavesKeptTest.cpp   # mic settings, chords, waves (v807 on)
             Tests/ZoneSwitchTest.cpp Tests/TestNote.cpp Tests/ZoneProjectTest.cpp Tests/TestWave.cpp
             Tests/KitPluginTest.cpp Tests/KitKeysTest.cpp Tests/KitProjectTest.cpp   # a Rhythm Kit (v732), its keys edited (v733)
             Tests/KitToolsTest.cpp   # its tools (v735)
             Tests/PatchCopyTest.cpp   # PATCH Copy (v736)
             Tests/ZoneSessionTest.cpp   # what a session keeps of the zones left (v737)
             Tests/CategoryTest.cpp      # a patch's Category (v738)
             Tests/CompareTest.cpp       # Compare (v739)
             Tests/RandomTest.cpp)       # Randomize (v740)
# Its checks hold several processors each, about 1 MB apiece, on the main thread's stack, and optimised whole they are one
# function: past the 8 MB it has by default (v733)
if(APPLE)
    target_link_options(VSynthEmuArpPluginTest PRIVATE "LINKER:-stack_size,0x4000000")
endif()
# The editor, D (research/UI_DESIGN.md; v196): its layout, every control on its parameter, every press's route
vse_add_test(VSynthEmuEditorTest Tests/EditorTest.cpp Tests/EditorRackTest.cpp Tests/EditorLowerTest.cpp
             Tests/EditorPagesTest.cpp Tests/EditorWaveTest.cpp Tests/EditorWavePageTest.cpp Tests/EditorWaveCutTest.cpp
             Tests/EditorWaveEventTest.cpp Tests/EditorWaveZoomTest.cpp Tests/EditorWavePlayTest.cpp
             Tests/EditorWaveEventHelpTest.cpp   # the events' helps (v657)
             Tests/EditorWaveStepTest.cpp        # NEXT NOTE (v690)
             Tests/EditorPatchCopyTest.cpp       # PATCH Copy's window (v736)
             Tests/EditorWavePreviewTest.cpp     # PREVIEW (v696)
             Tests/EditorWaveBurstTest.cpp       # a burst of edits, one encode (v706)
             Tests/EditorWaveSaveTest.cpp Tests/EditorWaveSaveSlotTest.cpp Tests/EditorKeysTest.cpp Tests/EditorPadTest.cpp
             Tests/EditorVc2Test.cpp Tests/EditorVc2TextTest.cpp Tests/EditorPatchBoxTest.cpp Tests/EditorKitBoxTest.cpp Tests/EditorKitPageTest.cpp Tests/EditorArpTest.cpp
             Tests/TestMain.cpp Tests/TestWave.cpp Tests/EditorLearnTest.cpp Tests/LayoutControls.cpp   # MIDI learn (v463)
             Tests/EditorLiveTest.cpp Tests/TestNote.cpp   # MIDI's edits followed (v464); a note heard (v499)
             Tests/EditorColourTest.cpp Tests/EditorColourPanelsTest.cpp   # the blocks' colours (v658, v661)
             Tests/EditorZoneTest.cpp   # the panel's zone (v684)
             Tests/EditorVc2TypesTest.cpp   # the VC-2's effect types' own parameters (v801)
             Tests/EditorVc2MicCardTest.cpp Tests/EditorVc2ChordTest.cpp Tests/EditorVc2PaletteTest.cpp
             Tests/EditorVc2WavesTest.cpp   # the WAVES page's (v811), the mic setting's card (v807), the chords' (v809)
             Tests/EditorCosmCurveTest.cpp   # a COSM display's peak by its resonance (v692)
             Tests/EditorStructureFlowTest.cpp   # the Structure's flow beside its box (v695)
             Tests/EditorLibraryTest.cpp Tests/EditorLibraryEditTest.cpp   # the LIBRARY page (v611), its edits (v612)
             Tests/EditorLibraryFileTest.cpp   # its project's actions (v613)
             Tests/EditorLibraryExchangeTest.cpp   # its Exchange (v730)
             Tests/EditorCategoryTest.cpp   # the categories, the patch box's and the page's (v738)
             Tests/EditorCompareTest.cpp   # the patch box's Compare (v739)
             Tests/EditorRandomTest.cpp   # Randomize's window (v740)
             Tests/EditorSamplingTest.cpp   # the SAMPLING page (v721)
             Tests/EditorArpRecordTest.cpp   # the arpeggio's recorder (v741)
             Tests/EditorSamplingTemplateTest.cpp   # its templates (v725)
             Tests/EditorViewTest.cpp   # the window's size and the View menu (v719)
             Tests/EditorSkinTest.cpp   # the skins (v720)
             Tests/EditorSnapshots.cpp   # the pictures, with a folder
             Tests/EditorUnheardTest.cpp)   # a block nothing of which is heard, faint (v715)
# The outside input from the plugin's input bus to the EXT IN OSC (v207): the feed alone at each rate, the processor
# against XtSynth given the input by the law, the Effects off and on
vse_add_test(VSynthEmuExtInTest Tests/ExtInTest.cpp Tests/ExtInPluginTest.cpp Tests/TestMain.cpp)
# The output always numbers (v454): a float wave holding NaN and infinities, played with no image, comes out finite
vse_add_test(VSynthEmuOutputTest Tests/OutputTest.cpp Tests/TestAllocations.cpp Tests/TestMain.cpp Tests/TestWave.cpp)
# The VC-2 mode's audio (v455): the processor against the part driven directly, bit for bit, nothing allocated; the
# part's view (v456) and the system's parameters (v457)
vse_add_test(VSynthEmuVc2PlayTest Tests/Vc2PlayTest.cpp Tests/Vc2PlayRun.cpp Tests/Vc2PlayTime.cpp Tests/Vc2PlayView.cpp
             Tests/Vc2PlaySystem.cpp Tests/Vc2PlayFx.cpp Tests/Vc2PlayEdits.cpp Tests/Vc2PlayRender.cpp Tests/TestAllocations.cpp Tests/TestMain.cpp Tests/TestWave.cpp
             Tests/Vc2PlayTypes.cpp Tests/Vc2PlayCarrier.cpp Tests/Vc2PlayBuses.cpp Tests/Vc2PlayMic.cpp Tests/Vc2PlayChords.cpp
             Tests/Vc2PlayWaves.cpp Tests/Vc2PlayPreview.cpp Tests/Vc2PlayTune.cpp Tests/Vc2PlayBreath.cpp
             Tests/Vc2PlayClock.cpp)   # the host's clock (v714), on a patch rom.4's writer makes
# The SAMPLING page's recorder through the processor (v721): the wave kept against the outs by the XT's law
vse_add_test(VSynthEmuSamplingTest Tests/SamplingTest.cpp Tests/SamplingKeepTest.cpp Tests/SamplingTriggerTest.cpp
             Tests/SamplingMetronomeTest.cpp Tests/SamplingPreEffectTest.cpp Tests/SamplingTemplateTest.cpp
             Tests/TestAllocations.cpp
             Tests/TestMain.cpp Tests/TestWave.cpp)
# The Multi Step Modulator's MENU and Hand Draw (v742)
vse_add_test(VSynthEmuMsmGraphTest Tests/MsmGraphTest.cpp Tests/MsmGraphStrokeTest.cpp
             Tests/LayoutControls.cpp Tests/TestMain.cpp)
# Sound Shaper (v743): the templates, their controls, the page and its Virtual Pad
vse_add_test(VSynthEmuShaperTest Tests/ShaperTest.cpp Tests/ShaperPageTest.cpp Tests/ShaperPlayTest.cpp
             Tests/LayoutControls.cpp Tests/TestMain.cpp)
# The WAVE page's edits of the samples (v727): each pressed on the page, its file, Undo
vse_add_test(VSynthEmuSampleEditTest Tests/SampleEditTest.cpp Tests/SampleEditClipboardTest.cpp
             Tests/SampleEditAidsTest.cpp Tests/SampleInfoTest.cpp
             Tests/SampleEditLaws.cpp Tests/TestMain.cpp Tests/TestWave.cpp)
# A project's own files (v600 on): a link to a preset wave followed to the wave it names; the PATCH Init (v473); the
# factory banks (v659)
vse_add_test(VSynthEmuProjectTest Tests/ProjectTest.cpp Tests/ProjectSaveTest.cpp Tests/ProjectSaveAsTest.cpp
             Tests/ProjectSaveWavesTest.cpp Tests/ProjectSavePlayedTest.cpp Tests/ProjectInitTest.cpp
             Tests/FactoryBankTest.cpp Tests/TestMain.cpp Tests/TestWave.cpp Tests/TestNote.cpp)
# The plugin's MIDI ahead of the firmware's (v462): rom.2's edits of the patch from MIDI onto the parameters
vse_add_test(VSynthEmuMidiTest Tests/MidiTest.cpp Tests/ControlsReadTest.cpp Tests/MidiLearnSpanTest.cpp
             Tests/TestAllocations.cpp Tests/TestMain.cpp Tests/TestWave.cpp)
# What verify.sh builds, in one make: the plugin's links and the tests' run side by side
add_custom_target(VSynthEmuVerify)
add_dependencies(VSynthEmuVerify VSynthEmu_All VSynthEmuFx_All VSynthEmuTest VSynthEmuTeardownTest VSynthEmuWaveFileTest
                 VSynthEmuRestoreTest VSynthEmuRomTest VSynthEmuSwitchTest VSynthEmuStepTest
                 VSynthEmuDiskImageTest VSynthEmuArpTest VSynthEmuArpPluginTest VSynthEmuEditorTest
                 VSynthEmuExtInTest VSynthEmuOutputTest VSynthEmuProjectTest VSynthEmuVc2PlayTest VSynthEmuMidiTest
                 VSynthEmuSamplingTest VSynthEmuSampleEditTest VSynthEmuMsmGraphTest
                 VSynthEmuShaperTest)
