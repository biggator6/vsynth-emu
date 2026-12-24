# build_chord.sh: sourced by build.sh (v808), with its cc, S, O, VF, FW and SH4.  xt_vc2chord: the VC-2's Multi Chord
# Memory (Vc2ChordMemory on XtArpeggio, asked by Vc2ChordSettings) against rom.4's own router, object and loaders;
# and the chords in a project's system file (Vc2ChordStore, v809).
rm -f "$O/xt_vc2chord"
[ -f Vc2ChordMemory.cpp ] && cc -DXT_VC2CHORD_MAIN Vc2ChordMemoryCases.cpp Vc2ChordMemoryCheck.cpp Vc2ChordMemory.cpp \
   Vc2ChordStore.cpp Vc2ChordStoreCheck.cpp Vc2ChordSettings.cpp XtArpeggio.cpp XtArpeggioStep.cpp XtArpeggioMotifs.cpp XtArpeggioPatch.cpp Vc2SystemStore.cpp \
   Vc2PatchStore.cpp Vc2PatchFile.cpp Vc2Params.cpp XtFxValueText.cpp "${VF[@]}" "${FW[@]}" XtMultiBandPlayer.cpp \
   XtSoloVoice.cpp XtSoloEncoder.cpp "${SH4[@]}" -o "$O/xt_vc2chord" &
