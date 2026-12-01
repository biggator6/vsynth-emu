#!/bin/bash
# pt.sh [note]: PluginTest (the processor end to end against XtSynth at 48 kHz)
# on the four inputs; TEST_* settings pass through the environment.  Needs
# build/plugin/VSynthEmuTest (cmake --build build/plugin --target VSynthEmuTest).
# One line: "n/4 bit-identical", or each failing run.
source "$(dirname "$0")/env.sh"
# PT_BIN: another build's VSynthEmuTest; PT_ARCH: the architecture to run it as (v651: x86_64, a release build's
# Intel half, under Rosetta)
BIN=${PT_BIN:-build/plugin/VSynthEmuTest}
N=${1:-60}; ok=0; fail=""
for spec in "analysis/test_files/raw/chord_Cmaj_original.wav|ensemble" "analysis/test_files/raw/drum_hit_original.wav|backing" \
            "analysis/test_files/raw/solo_male_aah_raw.wav|solo" "analysis/projects/Emu_test.prj/Wave/358 Synth002.wav|solo"; do
  IFS='|' read f m <<< "$spec"
  out=$(cd "$REPO" && ${PT_ARCH:+arch -"$PT_ARCH"} "$BIN" "$ROM" "$f" $N $m 2>&1); rc=$?
  if [ $rc = 0 ] && echo "$out" | grep -q "plugin - XtSynth| = 0 (first at frame -1)" && echo "$out" | grep -q "repeatable: yes"; then ok=$((ok+1))
  else fail="$fail\n  $(basename "$f") [$m] exit $rc: $(echo "$out" | grep -E "^rendered|repeatable|rejected|failed" | tr '\n' ' ')"; fi
done
echo -e "plugintest${PT_ARCH:+ ($PT_ARCH)}: $ok/4 bit-identical$fail"; [ $ok = 4 ]
