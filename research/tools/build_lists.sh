# build_lists.sh: sourced by build.sh in plugin/Source (out of it in v673, at its line limit).  The lists of sources
# the programs are made from, each file taken only where the tree has it, so an older tree still builds: FW (the
# firmware's routines), SH4 (the interpreter), VF (V-Synth's files), SARP (XtSynth's parts), V4 (rom.4's tables).
FW=(XtFirmware.cpp $( [ -f XtFwMachine.cpp ] && echo XtFwMachine.cpp ))   # the routines and their machine (v175 on)
FW+=($( [ -f XtFwEncode.cpp ] && echo XtFwEncode.cpp XtFwEvents.cpp ))   # the encodes, out of XtFirmware.cpp (v481)
SH4=(Sh4Interp.cpp $( [ -f Sh4Setup.cpp ] && echo Sh4Setup.cpp ))   # the interpreter and its setup (v197 on)
# the XtSynth command line, out of XtSynth.cpp (v674)
SYNK=($( [ -f XtSynthCli.cpp ] && echo XtSynthCli.cpp XtSynthCliKnobs.cpp XtSynthCliCosm.cpp ))
# xt_osc's check, out of XtOsc.cpp (v673)
OSCK=($( [ -f XtOscCheck.cpp ] && echo XtOscCheck.cpp XtOscPitchCheck.cpp XtOscPortaCheck.cpp ))
# xt_cosm's check, out of XtCosm.cpp (v675); mutate.sh's cosm port takes the same list
COSMK=($( [ -f XtCosmCheck.cpp ] && echo XtCosmCheck.cpp XtCosmDualTbCheck.cpp XtCosmCombResCheck.cpp \
   XtCosmSbfCheck.cpp XtCosmFsLofiCheck.cpp XtCosmDynamicsCheck.cpp XtCosmDriveCheck.cpp XtCosmAmpCheck.cpp \
   XtCosmStereoCheck.cpp ))
# xt_analog's check, out of XtAnalog.cpp (v676)
ANAK=($( [ -f XtAnalogCheck.cpp ] && echo XtAnalogCheck.cpp XtAnalogVoiceCheck.cpp XtAnalogVoiceCaseCheck.cpp \
   XtAnalogToneCheck.cpp XtAnalogToneCaseCheck.cpp XtAnalogOrderCheck.cpp XtAnalogModCheck.cpp \
   XtAnalogStructCheck.cpp XtAnalogStructCaseCheck.cpp XtAnalogPcmCheck.cpp XtAnalogPcmCaseCheck.cpp \
   $( [ -f XtAnalogPcmBlockCheck.cpp ] && echo XtAnalogPcmBlockCheck.cpp ) XtAnalogFlagCheck.cpp ))   # v680
# V-Synth's files: patches, a wave's chunks, and the firmware's disk image (its own file from v177 on); the patch store's
# layout and xt_files' checks of patches and of a wave's own chunks (their own files from v187 on); the preset waves a
# project's link reaches, and their check (v600); a patch's save by the firmware's routines, and its check (v602); the
# PATCH Init by the firmware's, its check, and the shorter patch's check moved out of the store's (v473); a wave's save
# by the firmware's writer, its check, and both writers' file calls (v482)
VF=(XtFiles.cpp XtWaveFile.cpp $( [ -f XtDiskImage.cpp ] && echo XtDiskImage.cpp )
    $( [ -f XtPatchStore.cpp ] && echo XtPatchStore.cpp XtPatchStoreCheck.cpp XtWaveFileCheck.cpp )
    $( [ -f XtPresetWaves.cpp ] && echo XtPresetWaves.cpp XtPresetWavesCheck.cpp )
    $( [ -f XtFwPatchFile.cpp ] && echo XtFwPatchFile.cpp XtPatchSaveCheck.cpp )
    $( [ -f XtFwPatchInit.cpp ] && echo XtFwPatchInit.cpp XtPatchInitCheck.cpp XtPatchShortCheck.cpp )
    $( [ -f XtKitInitCheck.cpp ] && echo XtKitInitCheck.cpp )   # the RHYTHM Init's check (v735)
    $( [ -f XtFwPatchCopy.cpp ] && echo XtFwPatchCopy.cpp XtPatchCopyCheck.cpp )   # PATCH Copy (v736)
    $( [ -f XtPatchCategory.cpp ] && echo XtPatchCategory.cpp XtPatchCategoryCheck.cpp )   # (v738)
    $( [ -f XtPatchBlend.cpp ] && echo XtPatchBlend.cpp XtPatchBlendCheck.cpp XtFxValueText.cpp )   # (v740)
    $( [ -f XtFwWaveFile.cpp ] && echo XtFwFileOut.cpp XtFwWaveFile.cpp XtWaveSaveCheck.cpp )
    $( [ -f XtFwWaveLoad.cpp ] && echo XtFwWaveLoad.cpp ) $( [ -f XtFilesCheck.cpp ] && echo XtFilesCheck.cpp )
    $( [ -f XtWaveImportCheck.cpp ] && echo XtWaveImportCheck.cpp )
    $( [ -f XtProject.cpp ] && echo XtProject.cpp XtProjectCheck.cpp )   # the librarian's project and its check (v604)
    $( [ -f XtProjectNames.cpp ] && echo XtProjectNames.cpp )   # its file names, out of XtProject.cpp (v607)
    $( [ -f XtProjectImport.cpp ] && echo XtFwImport.cpp XtProjectImport.cpp XtProjectImportCheck.cpp )   # (v605)
    $( [ -f XtProjectClean.cpp ] && echo XtFwClean.cpp XtProjectClean.cpp XtProjectCleanCheck.cpp )   # (v606)
    $( [ -f XtFwSave.cpp ] && echo XtFwSave.cpp XtProjectCleanFilesCheck.cpp )   # the clean's files (v607)
    $( [ -f XtFwTemplates.cpp ] && echo XtFwTemplates.cpp XtFwTemplatesCheck.cpp )   # the sampling templates (v725)
    $( [ -f XtFwLoad.cpp ] && echo XtFwLoad.cpp XtProjectLoadCheck.cpp XtProjectRenamed.cpp Vc2WaveBootKernel.cpp )
    $( [ -f XtProjectLoadCompare.cpp ] && echo XtProjectLoadCompare.cpp )
    $( [ -f XtProjectEdit.cpp ] && echo XtProjectEdit.cpp XtProjectEditPut.cpp XtProjectSave.cpp XtEditOracle.cpp \
        XtEditOracleCompare.cpp XtProjectEditCheck.cpp XtProjectEditSaved.cpp )
    $( [ -f XtProjectEditMany.cpp ] && echo XtProjectEditMany.cpp XtEditOracleMany.cpp XtProjectEditManyCheck.cpp )
    $( [ -f XtProjectEditClean.cpp ] && echo XtProjectEditClean.cpp XtProjectEditCleanCheck.cpp \
        XtProjectEditIdsCheck.cpp )
    $( [ -f XtProjectEditImport.cpp ] && echo XtProjectEditImport.cpp XtProjectImportWaveCheck.cpp \
        XtImportTestWaves.cpp )
    $( [ -f XtMadeWaves.cpp ] && echo XtMadeWaves.cpp ))
# (v608: rom.2's project load, its check, the renamed projects it loads, and the kernel's answers it shares with rom.4;
# v609: the load's comparison out of its check, and the librarian's edits, its save, their oracle and their check;
# v610: Import Wave and its check; v612: the edits of several files at once, the oracle's and their check; v613:
# Clean Project as an edit and its check)
# The arpeggiator in XtSynth (v189): the router and what it sends, the engine (v188), the tempo ticks and a patch's reads
SARP=($( [ -f XtSynthArp.cpp ] && echo XtSynthArp.cpp XtArpeggio.cpp XtArpeggioStep.cpp XtArpeggioMotifs.cpp \
      XtTempoTicks.cpp ))
# XtSynth's parts split out by job and the Multi Step Modulator in it (v193)
SARP+=($( [ -f XtSynthMsm.cpp ] && echo XtSynthZones.cpp XtSynthNotes.cpp XtSynthUpdate.cpp XtSynthKnobs.cpp \
       XtSynthEnvKnobs.cpp XtSynthMsm.cpp XtMsm.cpp XtMsmTrack.cpp ))
# and more of its parts by job (v203): a voice's start, an OSC's, the pad's, a block, the TVA's, the clock's
SARP+=($( [ -f XtSynthBlock.cpp ] && echo XtSynthStart.cpp XtSynthOscStart.cpp XtSynthTrip.cpp XtSynthBlock.cpp \
       XtSynthTva.cpp XtSynthClock.cpp ))
SARP+=($( [ -f XtExtIn.cpp ] && echo XtExtIn.cpp ))   # the EXT IN OSC's player and input (v203)
SARP+=($( [ -f XtSynthOut.cpp ] && echo XtSynthOut.cpp ))   # its output, busOut and render (v204)
SARP+=($( [ -f XtSynthPreview.cpp ] && echo XtSynthPreview.cpp XtPreview.cpp ))   # the WAVE page's PREVIEW (v696)
SARP+=($( [ -f XtSampling.cpp ] && echo XtSampling.cpp XtSampler.cpp ))   # the sampler at its output (v721)
SARP+=($( [ -f XtMetronome.cpp ] && echo XtMetronome.cpp ))   # and its metronome (v723)
# the arpeggio's recorders (v741)
SARP+=($( [ -f XtArpRecording.cpp ] && echo XtArpRecorder.cpp XtArpRecorderKeys.cpp XtArpRecording.cpp ))
SARP+=($( [ -f XtSynthEncode.cpp ] && echo XtSynthEncode.cpp ))   # xtSynthEncode, out of XtSynth.cpp (v696)
SARP+=($( [ -f XtSynthImport.cpp ] && echo XtSynthImport.cpp ))   # a wave's import to 44.1 kHz (v480)
SARP+=($( [ -f XtSinc.cpp ] && echo XtSinc.cpp ))   # render's windowed sinc, its own file (v207)
SARP+=($( [ -f XtRateOut.cpp ] && echo XtRateOut.cpp ))   # render's read at the host's rate, its own file (v455)
# rom.4's tables, which XtSynthRom.cpp loads (v199 on), and what they read with: vc2_tables.sh's list (v231); the
# descriptors' form, XtPatchStore.cpp, is with each program's own
source "$REPO/research/tools/vc2_tables.sh"
V4=($(vc2Tables . .cpp))
# V4 for a program that links VF as well, without the files VF has too (the values' text, v740)
V4BESIDEVF=()
for f in "${V4[@]}"; do
    [[ " ${VF[*]} " == *" $f "* ]] || V4BESIDEVF+=("$f")
done
