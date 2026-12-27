# build_waveaids.sh: sourced by build.sh (v729), with its cc, S, O and SH4.  xt_waveaids: the SAMPLE screens' aids
# (XtFwWaveAids), rom.2's own buttons on seeded points and waves, against their law in our own words, and Length Lock.
rm -f "$O/xt_waveaids"
[ -f XtFwWaveAids.cpp ] && cc -DXT_WAVEAIDS_MAIN XtWaveAidsCheck.cpp XtWaveAidsLaw.cpp XtFwWaveAids.cpp \
   "${FW[@]}" XtMultiBandPlayer.cpp XtSoloVoice.cpp XtSoloEncoder.cpp "${SH4[@]}" -o "$O/xt_waveaids" &
