# build_waveedit.sh: sourced by build.sh (v726), with its cc, S, O, FW and SH4.  xt_waveedit: the sample edits
# (XtFwWaveEdit), rom.2's own EXECUTE on seeded waves, against their law in our own words.
rm -f "$O/xt_waveedit"
[ -f XtFwWaveEdit.cpp ] && cc -DXT_WAVEEDIT_MAIN XtWaveEditCheck.cpp XtWaveEditLaw.cpp XtFwWaveEdit.cpp \
   XtFwWaveFile.cpp XtFwWaveLoad.cpp XtFwFileOut.cpp XtFiles.cpp XtWaveFile.cpp XtDiskImage.cpp XtPatchStore.cpp \
   "${FW[@]}" XtMultiBandPlayer.cpp XtSoloVoice.cpp XtSoloEncoder.cpp "${SH4[@]}" -o "$O/xt_waveedit" &
