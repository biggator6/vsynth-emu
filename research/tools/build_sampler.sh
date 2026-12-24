# build_sampler.sh: sourced by build.sh (v721), with its cc, S, O, FW and SH4.  xt_sampler: the sampler's recorder
# (XtSampler) against rom.2's own, its set-up, START, STOP and the audio task's block, in the interpreter.
rm -f "$O/xt_sampler"
[ -f XtSampler.cpp ] && cc -DXT_SAMPLER_MAIN XtSamplerCheck.cpp XtSampler.cpp XtSamplerLevels.cpp XtFwMachine.cpp "${SH4[@]}" \
   -o "$O/xt_sampler" &
# xt_metronome (v723): its metronome (XtMetronome) and the count-in, with the recorder, against rom.2's own
rm -f "$O/xt_metronome"
[ -f XtMetronome.cpp ] && cc -DXT_METRONOME_MAIN XtMetronomeCheck.cpp XtMetronome.cpp XtMetronomeSound.cpp \
   XtSampler.cpp XtSamplerLevels.cpp XtFwMachine.cpp "${SH4[@]}" -o "$O/xt_metronome" &
