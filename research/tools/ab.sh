#!/bin/bash
# ab.sh [git rev]: XtSynth CLI renders of a revision (default HEAD) against the
# working tree: four inputs, two overlapping notes; XT_* settings pass through
# the environment.  One line: "n/4 identical", or each difference in dB.  The TVA
# Switch is on unless XT_TVA_ON=0, so that the renders go through the TVA.
source "$(dirname "$0")/env.sh"
source "$(dirname "$0")/vc2_tables.sh"   # vc2Tables: rom.4's tables, which XtSynthRom.cpp loads (v231)
export XT_TVA_ON="${XT_TVA_ON:-1}"
REV=${1:-HEAD}; A="$WORK/ab"; mkdir -p "$A"
[ -f "$WORK/inputs/vocal.bin" ] || "$PY" "$REPO/research/tools/make_inputs.py" "$WORK/inputs" > /dev/null
rm -rf "${A:?}/src" && mkdir -p "$A/src" && (cd "$REPO" && git archive "$REV" plugin/Source | tar -x -C "$A/src") || exit 1
cc() { "$TC/clang++" -isysroot "$SDK" -std=c++20 -O2 -DXT_SYNTH_MAIN "${HARNESS_SWITCHES[@]}" "$@" 2>&1 \
         | grep -E " error"; return 0; }
# Those of these files the tree has (an old one lacks some)
have() {
    for f in "$@"; do
        [ -f "$f" ] && echo "$f"
    done
    return 0
}
# synth <source dir> <binary> [more clang++ flags]
synth() { (cd "$1" && cc "${@:3}" XtSynth.cpp $(have XtSynthRom.cpp) \
           $(have XtSynthCli.cpp XtSynthCliKnobs.cpp XtSynthCliCosm.cpp) \
           XtSoloEncoder.cpp XtSoloVoice.cpp XtMultiBandPlayer.cpp XtEnvelope.cpp XtLfo.cpp XtOsc.cpp \
           $(have XtLinearPlayer.cpp XtLitePlayer.cpp XtCosm.cpp XtAnalog.cpp) XtFirmware.cpp $(have XtFwMachine.cpp) \
           $(have XtSynthArp.cpp XtArpeggio.cpp XtArpeggioStep.cpp XtArpeggioMotifs.cpp XtTempoTicks.cpp) \
           $(have XtSynthZones.cpp XtSynthNotes.cpp XtSynthUpdate.cpp XtSynthKnobs.cpp XtSynthEnvKnobs.cpp) \
           $(have XtSynthMsm.cpp XtMsm.cpp XtMsmTrack.cpp) \
           $(have XtSynthStart.cpp XtSynthOscStart.cpp XtSynthTrip.cpp XtSynthBlock.cpp) \
           $(have XtSynthTva.cpp XtSynthClock.cpp XtExtIn.cpp) $(have XtSynthOut.cpp) $(have XtSinc.cpp XtRateOut.cpp) \
           $(have XtSynthPreview.cpp XtPreview.cpp XtSynthEncode.cpp) \
           $(have XtSampling.cpp XtSampler.cpp) $(have XtMetronome.cpp) \
           $(have XtArpRecorder.cpp XtArpRecorderKeys.cpp XtArpRecording.cpp) \
           $(have XtSynthImport.cpp XtFwEncode.cpp XtFwEvents.cpp) \
           $(vc2Tables . .cpp) $( [ -f Vc2Params.cpp ] && echo XtPatchStore.cpp ) \
           Sh4Interp.cpp $(have Sh4Setup.cpp) -o "$2"); }
# AB_FLAGS (v651): clang++ flags for the working tree's build alone, as "-arch x86_64" for an Intel Mac's, which this
# Mac runs under Rosetta, against the revision's built for this one
read -r -a treeFlags <<< "${AB_FLAGS:-}"
rm -f "$A/old" "$A/new"
synth "$A/src/plugin/Source" "$A/old"
synth "$REPO/plugin/Source" "$A/new" "${treeFlags[@]}"
[ -x "$A/old" ] && [ -x "$A/new" ] || { echo "ab: build failed"; exit 1; }
ok=0; msg=""
for spec in "vocal 1 44100 1 48000" "drum 2 48000 3 48000" "w358 2 44100 1 44100" "vocal 1 44100 5 48000"; do
  set -- $spec
  for b in old new; do "$A/$b" "$ROM" "$WORK/inputs/$1.bin" $2 $3 $4 $5 60000 "$A/$1_$4_$b.f32" 60@100:30000 64@5000:45000 > /dev/null 2>&1; done
  r=$("$PY" -c "
import numpy as np
a=np.fromfile('$A/$1_$4_old.f32','<f4').astype(float); b=np.fromfile('$A/$1_$4_new.f32','<f4').astype(float)
d=a-b; e=np.sqrt(np.mean(a*a)); nz=np.nonzero(d)[0]
print('identical' if len(a) and len(nz)==0 else 'diff %.1f dB, first at frame %d' % (20*np.log10(np.sqrt(np.mean(d*d))/e), nz[0]//2) if len(nz) else 'no output')")
  [ "$r" = identical ] && ok=$((ok+1)) || msg="$msg\n  $1 type $4: $r"
done
echo -e "ab vs $REV${AB_FLAGS:+, the tree built with $AB_FLAGS}: $ok/4 identical$msg"; [ $ok = 4 ]
