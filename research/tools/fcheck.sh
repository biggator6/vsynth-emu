#!/bin/bash
# fcheck.sh [--update] [--full] [src dir]: every firmware check — the ported code
# against rom.2's own routines run in the SH-4 interpreter — on fixed cases, the
# sections side by side.  Prints one line: "as baseline"
# (research/tools/fcheck_baseline.txt), or the lines that differ.  Full output:
# $WORK/fcheck/results.txt.  A section is not run again when its binary, command, ROM,
# disk image, inputs and the files it reads besides (FILES: a script it runs, a project's
# waves) are those of a run that matched the baseline: the builds are repeatable
# byte for byte, so the output would be the same.  --full runs them all (before a
# push).  --update rewrites the baseline from a full run: only when a change in the
# results is intended (new checks, new cases).
source "$(dirname "$0")/env.sh"
UPDATE=0; FULL=0
while :; do case "$1" in --update) UPDATE=1; FULL=1; shift ;; --full) FULL=1; shift ;; *) break ;; esac; done
S="${1:-$REPO/plugin/Source}"; O="$WORK/fcheck"; B="$REPO/research/tools/fcheck_baseline.txt"
mkdir -p "$O"; bash "$REPO/research/tools/build.sh" "$S" "$O/bin" || exit 1
[ -f "$WORK/inputs/enc2_zeros.bin" ] || "$PY" "$REPO/research/tools/make_inputs.py" "$WORK/inputs" > /dev/null
X="$O/bin"; P="$O/parts"; rm -rf "${P:?}"; mkdir -p "$P"
K="$O/kept"                                                 # the kept sections, one store for all the worktrees
G=$(cd "$REPO" && git rev-parse --git-common-dir 2>/dev/null) && K="$(cd "$REPO" && cd "$G/.." && pwd)/build/tools/fcheck/kept"
mkdir -p "$K"
DISK="$(dirname "$ROM")/V-SynthXTDiskImage.bin.0.bin"   # beside the ROM: xt_files and xt_tone read it
[ -f "$DISK" ] || DISK=/dev/null
DATA=$(cat "$ROM" "$DISK" "$WORK/inputs"/*.bin | shasum)
FILES=()   # what the next section reads besides those, its binary and its command, set before its part line
trap 'pkill -f "$X/" 2>/dev/null; kill $(jobs -p) 2>/dev/null; exit 130' INT TERM
n=0; ran=0
# A section's key: its binary, the ROM, the disk image and the inputs, its command, and the FILES it reads besides (v171),
# their names as well as their bytes (v609: nine empty files deleted had left the key as it was)
sectionKey() {
  shasum < "$X/$1"
  echo "$DATA"
  echo "$2"
  for f in "${FILES[@]}"; do [ -e "$f" ] && echo "$f"; done   # a glob that matched nothing names nothing
  cat "${FILES[@]}" < /dev/null 2> /dev/null | shasum   # one that isn't there (no waves in a worktree) counts as empty
}
part() {   # part <binary> <command>: the next section, from the store or run in the background
  local f k
  [ -f "$X/$1" ] || { echo "fcheck: no binary $1, so its key would not move with it"; exit 2; }   # v810
  f="$P/$(printf %03d $n)"
  n=$((n+1))
  k=$(sectionKey "$1" "$2" | shasum | cut -c1-24)
  FILES=()
  echo "$k" > "$f.key"
  if [ $FULL = 0 ] && [ -f "$K/$k" ]; then
    cp "$K/$k" "$f"
    return
  fi
  ran=$((ran+1))
  eval "$2" > "$f" 2>&1 &
}
keep() { local f k; for f in "$P"/[0-9][0-9][0-9]; do k=$(cat "$f.key"); cp "$f" "$K/$k.$$" && mv "$K/$k.$$" "$K/$k"; done; }
cd "$WORK/inputs"
part xt_osc 'echo "== xt_osc"; "$X/xt_osc" "$ROM" | grep -v "^  "'
[ -x "$X/xt_cosm" ] && part xt_cosm 'echo "== xt_cosm"; "$X/xt_cosm" "$ROM" 3000 | grep -v "^  "'
[ -x "$X/xt_analog" ] && part xt_analog 'echo "== xt_analog"; "$X/xt_analog" "$ROM" 3000 | grep -v "^  "'
part xt_lfo 'echo "== xt_lfo"; "$X/xt_lfo" "$ROM" | tail -25'
part xt_env 'echo "== xt_env"; "$X/xt_env" "$ROM" conv | tail -3'
for c in "0 127 0 100 40 300 2" "10 60 64 30 50 400 2" "50 90 20 80 120 600 0" "127 127 127 127 200 900 2" "0 0 127 0 5 60 0" "30 70 90 50 80 500 2"; do
  part xt_env "echo \"env $c: \$(\"\$X/xt_env\" \"\$ROM\" $c | tail -1)\""; done
[ -x "$X/xt_tone" ] && part xt_tone 'echo "== xt_tone"; "$X/xt_tone" "$ROM" 2000 2024 "$WORK/inputs" | grep -v "^  "'
# The same with EXT IN drawn on OSCs that play no wave (v203): a mode of its own, so the plain run's cases stay as they were
[ -x "$X/xt_tone" ] && part xt_tone 'echo "== xt_tone extin"
  "$X/xt_tone" "$ROM" extin 400 2024 "$WORK/inputs" | grep -v "^  "'
# The SOLO encode's two paths and a SOLO wave's own events, on every wave there is: the disk image's preset waves, the project's, the inputs (about a minute, 8 threads)
FILES=("$REPO"/analysis/projects/*/Wave/*.wav)
[ -x "$X/xt_tone" ] && part xt_tone 'echo "== xt_tone paths"; "$X/xt_tone" "$ROM" paths "$REPO"/analysis/projects/*/Wave/*.wav vocal.bin chord.bin sine.bin gated.bin drum.bin:2 w358.bin:2 enc_*.bin $(ls enc2_*.bin | sed "s/\$/:2/") 2>/dev/null | grep -v "^  "'
# solocmp <file> <channels> <R pitch ratio> <F formant ratio, 0 = none> <walk> <energy gain 0..1> <frames> [frame:walk ...] [frame:gGAIN ...] [robot] [loop:on,fwdMode,bwdMode,fs,fe,bs,be]
h='echo "== solocmp"; '
for spec in "vocal.bin 1 1.0 0 1.0 0 30000" "vocal.bin 1 1.5 1.25 1.0 0.25 30000" "vocal.bin 1 0.7 0.8 2.0 0.6 30000" "vocal.bin 1 1.0 0 -1.0 0 30000" \
            "vocal.bin 1 1.2 1.1 0.5 0.05 30000 4000:-1.0 9000:2.0" "w358.bin 2 1.0 0 1.0 0 20000" "w358.bin 2 0.8 1.5 1.5 0.4 20000" "drum.bin 2 1.0 0 1.0 0 40000" "drum.bin 2 0.8 1.5 1.5 0.4 40000" \
            "gated.bin 1 8 0 -0.5 0 60000" "gated.bin 1 32 0 -1.0 0 31500 16000:1.0" "gated.bin 1 32 0 -1.0 0 4300000 10464:-0.001" \
            "gated.bin 1 32 0 -1.0 0 31500 robot" "gated.bin 1 32 0 0.5 0 40000 10464:-0.25 robot" \
            "vocal.bin 1 1.0 1.0 0.5 0 40000 loop:1,1,0,3000,9000,0,0" "vocal.bin 1 1.3 0.9 1.0 0.1 60000 loop:1,2,0,3000,9000,0,0" "w358.bin 2 1.0 1.0 -1.0 0.3 40000 loop:1,0,2,0,0,2000,8000" \
            "vocal.bin 1 0.6 1.7 1.0 0 40000 loop:1,3,0,3000,9000,0,0 500:g0.5 8000:g0.1" "w358.bin 2 1.0 1.0 1.0 0 24000" "vocal.bin 1 4.0 1.0 1.0 1.0 30000" "vocal.bin 1 0.03 1.0 0.2 0 30000" "w358.bin 2 0.5 1.2 1.0 0.7 30000 robot" "gated.bin 1 1.5 1.3 1.0 0.4 40000" \
            "w358.bin 2 1.0 1.0 -1.0 0 40000 12000:1.0 loop:1,0,2,0,0,2000,8000" "vocal.bin 1 0.6 1.7 1.0 0 40000 20000:-1.0 loop:1,3,0,3000,9000,0,0" "w358.bin 2 1.0 1.0 -1.0 0 40000 20000:1.0 loop:1,0,3,0,0,2000,8000" \
            "w358.bin 2 1.0 1.0 -1.0 0 30000 loop:1,0,1,0,0,2000,13298" "w358.bin 2 1.0 1.0 1.0 0 30000 loop:1,1,0,9800,12000,0,0" "w358.bin 2 1.0 1.0 1.0 0 40000 14000:-1.0 loop:1,0,1,0,0,2000,8000" \
            "vocal.bin 1 1.0 1.0 0.1 0 60000 1000:-0.001 40000:1.0" "gated.bin 1 1.5 1.0 1.0 0 15800 14300:0.0625" "vocal.bin 1 0.002 1.0 0.2 0 150000"; do
  part xt_fw "${h}echo \"solo $spec: \$(\"\$X/xt_fw\" \"\$ROM\" solocmp $spec 2>/dev/null | tail -1)\""; h=""; done
# The SOLO encoder against the firmware's, whole records: the inputs above, stereo in its own mode (:2), and make_inputs.py's enc_* and enc2_*
h='echo "== xt_enc"; '
for f in vocal.bin chord.bin sine.bin gated.bin drum.bin:2 w358.bin:2 enc_*.bin; do
  part xt_enc "${h}\"\$X/xt_enc\" \"\$ROM\" cmp $f 2>/dev/null"; h=""; done
part xt_enc 'ls enc2_*.bin | sed "s/\$/:2/" | xargs -n 1 -P 8 "$X/xt_enc" "$ROM" cmp 2>/dev/null | LC_ALL=C sort'
# ... and against the records stored in the project's own waves
FILES=("$REPO/research/tools/xtrecs.py" "$REPO"/analysis/projects/Emu_test.prj/Wave/*.wav)
part xt_enc 'echo "== xtrecs"; "$PY" "$REPO/research/tools/xtrecs.py" "$X/xt_enc" "$ROM"'
# bandcmp <3 BACKING|5 ENSEMBLE> <file> <channels> <pitch> <walk> <frames> [frame:walk ...]
h='echo "== bandcmp"; '
for spec in "3 drum.bin 2 1.0 1.0 30000" "3 drum.bin 2 1.3 -1.0 30000" "5 chord.bin 1 0.8 1.5 30000" "5 chord.bin 1 1.0 0.0 20000 3000:1.0 8000:-0.5" \
            "5 vocal.bin 1 0.03 -0.2 3000 0:0.015" "3 drum.bin 2 0.5 -0.5 8000 0:0.3"; do
  part xt_fw "${h}echo \"band $spec: \$(\"\$X/xt_fw\" \"\$ROM\" bandcmp $spec 2>&1 | tail -1)\""; h=""; done
# V-Synth's files: the disk image's preset waves and patches against the firmware's own routines, and the projects'
# waves written again by its writer (v482: they are read, from the ROM's place), and (v604) the .prj projects read
# whole by the librarian's model: their patches, every wave file and their system files; (v610) every file at a
# project's top (the raw files v488 imports, which the key missed) and the Roland software's V-Synth projects' waves
# (Import Wave's .vpw files)
FILES=("$REPO"/analysis/projects/*/Wave/*.wav "$REPO"/analysis/projects/*.prj/Patch/*
       "$REPO"/analysis/projects/*.prj/Wave/* "$REPO"/analysis/projects/*.prj/*.*
       "$REPO"/Vsynth_Software/*/Wave/*)
[ -x "$X/xt_files" ] && part xt_files 'echo "== xt_files"; "$X/xt_files" "$ROM"'
# The arpeggiator against the firmware's own object: the disk image's patches with it on, and random cases (v188)
[ -x "$X/xt_arp" ] && part xt_arp 'echo "== xt_arp"; "$X/xt_arp" "$ROM" 1000 2024'
# The Multi Step Modulator against the firmware's own object: the disk image's patches that use it, and random cases
[ -x "$X/xt_msm" ] && part xt_msm 'echo "== xt_msm"; "$X/xt_msm" "$ROM" 300 2024'
# Sound Shaper's lists, setups and Virtual Pad against rom.2's own, on the update's 84 templates and random setups (v743)
FILES=("$REPO"/firmware/extracted/VSYNTHXTv202/Update*/V-SynthXT.rom)
[ -x "$X/xt_shaper" ] && part xt_shaper 'echo "== xt_shaper"; "$X/xt_shaper" "$ROM" 60 2024'
# rom.2's edits of the patch from MIDI against the firmware's own port handler and OS part object (v462)
[ -x "$X/xt_midi" ] && part xt_midi 'echo "== xt_midi"; "$X/xt_midi" "$ROM" 200 2024'
# The WAVE page's PREVIEW against rom.2's own sample preview: its start, render and the block's mix (v696)
[ -x "$X/xt_preview" ] && part xt_preview 'echo "== xt_preview"; "$X/xt_preview" "$ROM" 400 2024'
# and against rom.4's, the same player at its own addresses (v810)
if [ -x "$X/xt_preview" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_preview 'echo "== xt_preview, rom.4"; XT_PREVIEW_VC2=1 "$X/xt_preview" "$ROM4" 400 2024'
fi
# The sampler's recorder against rom.2's own (v721)
[ -x "$X/xt_sampler" ] && part xt_sampler 'echo "== xt_sampler"; "$X/xt_sampler" "$ROM" 400 2024'
# The sample edits, rom.2's own EXECUTE, against their law in our own words (v726)
[ -x "$X/xt_waveedit" ] && part xt_waveedit 'echo "== xt_waveedit"; "$X/xt_waveedit" "$ROM" 600 2024'
# The SAMPLE screens' aids, rom.2's own buttons, and Length Lock against the screens' setters (v729)
[ -x "$X/xt_waveaids" ] && part xt_waveaids 'echo "== xt_waveaids"; "$X/xt_waveaids" "$ROM" 600 2024'
# And its metronome with it (v723)
[ -x "$X/xt_metronome" ] && part xt_metronome 'echo "== xt_metronome"; "$X/xt_metronome" "$ROM" 1000 2024'
# rom.4's parameter tables against rom.4's own routines (v199): on rom.4, whose bytes the section's key reads
if [ -x "$X/xt_vc2params" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2params 'echo "== xt_vc2params"; "$X/xt_vc2params" "$ROM4" 2 2024 | grep -v "^  "'
fi
# rom.4's unvoiced detector, the VC-2's vocoders' input stage, against its own (v208): on rom.4
if [ -x "$X/xt_vc2in" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2in 'echo "== xt_vc2in"; "$X/xt_vc2in" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's LEGACY analysis against its own (v210): on rom.4
if [ -x "$X/xt_vc2legacy" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2legacy 'echo "== xt_vc2legacy"; "$X/xt_vc2legacy" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's HIRESO formant warp against its own (v213): on rom.4
if [ -x "$X/xt_vc2hireso" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2hireso 'echo "== xt_vc2hireso"; "$X/xt_vc2hireso" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's vocoder object against its own (v220): on rom.4
if [ -x "$X/xt_vc2vocoder" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2vocoder 'echo "== xt_vc2vocoder"; "$X/xt_vc2vocoder" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's VOCODER OSC carrier against its own (v221): on rom.4
if [ -x "$X/xt_vc2carrier" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2carrier 'echo "== xt_vc2carrier"; "$X/xt_vc2carrier" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's pitch tracker against its own (v223): on rom.4
if [ -x "$X/xt_vc2tracker" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2tracker 'echo "== xt_vc2tracker"; "$X/xt_vc2tracker" "$ROM4" 100 2024 | grep -v "^  "'
fi
# rom.4's voice kind 6 and the mic ring against its own (v225): on rom.4
if [ -x "$X/xt_vc2kind6" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2kind6 'echo "== xt_vc2kind6"; "$X/xt_vc2kind6" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's Auto Note and pitch source against its own (v226): on rom.4
if [ -x "$X/xt_vc2autonote" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2autonote 'echo "== xt_vc2autonote"; "$X/xt_vc2autonote" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's part mixer against its own (v227): on rom.4
if [ -x "$X/xt_vc2mixer" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2mixer 'echo "== xt_vc2mixer"; "$X/xt_vc2mixer" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's tone object's frame against its own (v228): on rom.4
if [ -x "$X/xt_vc2tone" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2tone 'echo "== xt_vc2tone"; "$X/xt_vc2tone" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's OSC voice's frame against its own (v230): on rom.4
if [ -x "$X/xt_vc2osc" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2osc 'echo "== xt_vc2osc"; "$X/xt_vc2osc" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's TVA against its own (v233): on rom.4
if [ -x "$X/xt_vc2tva" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2tva 'echo "== xt_vc2tva"; "$X/xt_vc2tva" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's COSM against its own (v234: the Growl): on rom.4
if [ -x "$X/xt_vc2cosm" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2cosm 'echo "== xt_vc2cosm"; "$X/xt_vc2cosm" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's logf and powf against its own: on rom.4
if [ -x "$X/xt_vc2libm" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2libm 'echo "== xt_vc2libm"; "$X/xt_vc2libm" "$ROM4" 20000 2024 | grep -v "^  "'
fi
# rom.4's part's voices and their lists against its own (v272): on rom.4
if [ -x "$X/xt_vc2voices" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2voices 'echo "== xt_vc2voices"; "$X/xt_vc2voices" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's part's notes W against its own (v275): on rom.4
if [ -x "$X/xt_vc2notes" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2notes 'echo "== xt_vc2notes"; "$X/xt_vc2notes" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's part's keys against its own (v276): on rom.4
if [ -x "$X/xt_vc2keys" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2keys 'echo "== xt_vc2keys"; "$X/xt_vc2keys" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's part's conversion sets and notes' Matrix objects against its own (v280): on rom.4
if [ -x "$X/xt_vc2sets" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2sets 'echo "== xt_vc2sets"; "$X/xt_vc2sets" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's part's settings by ID against its own readers (v286): on rom.4
if [ -x "$X/xt_vc2settings" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2settings 'echo "== xt_vc2settings"; "$X/xt_vc2settings" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.4's OS MIDI task's handler and channel states against its own (v313): on rom.4
if [ -x "$X/xt_vc2midi" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2midi 'echo "== xt_vc2midi"; "$X/xt_vc2midi" "$ROM4" 40 2024 | grep -v "^  "'
fi
# rom.1's kernel's event services against its own (v353): on rom.1, beside rom.4
if [ -x "$X/xt_vc2kernel" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4" "$(dirname "$ROM4")/V-SynthXT.rom.1.bin")
  part xt_vc2kernel 'echo "== xt_vc2kernel"; "$X/xt_vc2kernel" "$ROM4" 40 2024 | grep -v "^  "'
fi
# Vc2Synth's start against rom.4's own static initializers (v314): on rom.4
if [ -x "$X/xt_vc2synth" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4")
  part xt_vc2synth 'echo "== xt_vc2synth"; "$X/xt_vc2synth" "$ROM4" 1 2024 | grep -v "^  "'
  # v810: and with imported waves at every number, which rom.4's players must play as the port's do
  part xt_vc2synth 'echo "== xt_vc2synth, own waves"
    XT_VC2SYNTH_OWN=1 "$X/xt_vc2synth" "$ROM4" 1 2024 | grep -v "^  "'
fi
# rom.4's patch store and its .p02 reader against rom.4's own routines (v450): on rom.4 and the disk image's patches
if [ -x "$X/xt_vc2patch" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4" "$DISK")
  part xt_vc2patch 'echo "== xt_vc2patch"; "$X/xt_vc2patch" "$ROM4" 40 2024 | grep -v "^  "'
fi
# The Multi Chord Memory against rom.4's own (v808): on rom.4 and the disk image's patches
if [ -x "$X/xt_vc2chord" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4" "$DISK")
  part xt_vc2chord 'echo "== xt_vc2chord"; "$X/xt_vc2chord" "$ROM4" 200 2024 | grep -v "^  "'
fi
# rom.4's wave loaders against its own routines (v500): on rom.4 and the disk image's VC-2 index
if [ -x "$X/xt_vc2waves" ] && [ -f "$ROM4" ]; then
  FILES=("$ROM4" "$DISK")
  part xt_vc2waves 'echo "== xt_vc2waves"; "$X/xt_vc2waves" "$ROM4" 40 2024 | grep -v "^  "'
fi
# The same in XtSynth, against the firmware's own beside the firmware's tone: xt_tone's MSM mode (v193)
[ -x "$X/xt_tone" ] && part xt_tone 'echo "== xt_tone msm"; "$X/xt_tone" "$ROM" msm 200 2024'
# A Rhythm Kit in XtSynth beside the firmware's own five parts (v731)
[ -x "$X/xt_kit" ] && part xt_kit 'echo "== xt_kit"; "$X/xt_kit" "$ROM" 300 2024'
# The effect chip against JE-8086's interpreter, on the XT's own programs, and the firmware's own numbers on it
[ -x "$X/xt_fx" ] && part xt_fx 'echo "== xt_fx"; "$X/xt_fx" "$ROM" 8192'
[ -x "$X/xt_fx" ] && part xt_fx '"$X/xt_fx" "$ROM" numbers'
# The effects' control side: the firmware's driver through the queue, against the same driver on the reference
[ -x "$X/xt_fx" ] && part xt_fx '"$X/xt_fx" "$ROM" control'
# rom.4's effect driver the same way, on the programs it loads
[ -x "$X/xt_fx" ] && [ -f "$ROM4" ] && FILES=("$ROM4") && part xt_fx '"$X/xt_fx" "$ROM4" vc2 200 2024'
wait
cat "$P"/[0-9][0-9][0-9] > "$O/results.txt"
if [ $UPDATE = 1 ]; then cp "$O/results.txt" "$B"; keep; echo "fcheck: baseline updated ($(wc -l < "$B") lines)"; exit 0; fi
if diff -q "$B" "$O/results.txt" > /dev/null; then
  keep; echo "fcheck: as baseline ($(grep -c "different\|identical\|differ" "$O/results.txt") checks; $ran of $n sections run)"
else
  echo "fcheck: DIFFERS from baseline:"; diff "$B" "$O/results.txt" | grep "^[<>]" | head -20; exit 1
fi
