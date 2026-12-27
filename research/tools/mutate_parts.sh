# mutate_parts.sh: a harness's kept objects for mutate.sh, which sources it (moved out of it as they stood, v208).
# Each sets D, OBJ, EXTRA and L for mutate.sh's link, from its S, M, F, TC and SDK, and env.sh's HARNESS_SWITCHES.

# A port whose check is a harness of its own with the patches' reads (xt_arp, xt_msm): its files and those reads, all but
# the planted one built once into $M/<objdir> with the research switches, a changed header building them again
# The harnesses of one planted file and their check, a row each: the port, its define, its objects' folder, the planted
# file and the check's, without .cpp (v696: xt_midi's branch of mutate.sh, made one table with xt_preview's)
SEEDED_PORTS=(
    "midi XT_MIDI_MAIN midi_obj XtMidiEdits XtMidiEditsCheck"           # rom.2's edits of the patch from MIDI (v462)
    "preview XT_PREVIEW_MAIN preview_obj XtPreview XtPreviewCheck"     # the WAVE page's PREVIEW (v696)
    "sampler XT_SAMPLER_MAIN sampler_obj XtSampler XtSamplerCheck XtSamplerLevels"     # the sampler's recorder (v721)
    # the sample edits (v726), and the store they are made in: its size, the edit screen's opening, a second wave
    "waveedit XT_WAVEEDIT_MAIN waveedit_obj XtFwWaveEdit XtWaveEditCheck XtWaveEditLaw XtFwWaveFile XtFwWaveLoad XtFwFileOut"
    "waveeditload XT_WAVEEDIT_MAIN waveedit_obj XtFwWaveLoad XtWaveEditCheck XtWaveEditLaw XtFwWaveFile XtFwWaveEdit XtFwFileOut"
    # and the SAMPLE screens' aids (v729)
    "waveaids XT_WAVEAIDS_MAIN waveaids_obj XtFwWaveAids XtWaveAidsCheck XtWaveAidsLaw"
    # Sound Shaper's lists and setups, its Virtual Pad, and the update they are read from (v743)
    "shaper XT_SHAPER_MAIN shaper_obj XtShaper XtShaperCheck XtShaperPad XtUpdateFile"
    "shaperpad XT_SHAPER_MAIN shaper_obj XtShaperPad XtShaperCheck XtShaper XtUpdateFile"
    "shaperupdate XT_SHAPER_MAIN shaper_obj XtUpdateFile XtShaperCheck XtShaper XtShaperPad"
    # and its metronome (v723)
    "metronome XT_METRONOME_MAIN metronome_obj XtMetronome XtMetronomeCheck XtMetronomeSound XtSampler XtSamplerLevels"
)
seededRow() {   # seededRow <port>: its row, said; false for a port with none
    local row
    for row in "${SEEDED_PORTS[@]}"; do
        [ "${row%% *}" = "$1" ] && { echo "$row"; return 0; }
    done
    return 1
}
seededParts() {   # seededParts <a row's words>: the first file planted, the rest built once; the run given SEED (2024)
    F="$4.cpp"
    ARGS=("${SEED:-2024}")
    harnessParts "$2" "$3" "${@:4}"
}

harnessParts() {   # harnessParts <define> <objdir> <the port's own files, without .cpp ...>
    D=$1
    OBJ="$M/$2"
    shift 2
    EXTRA=("${HARNESS_SWITCHES[@]}")
    mkdir -p "$OBJ"
    L=()
    local f H
    H=$(ls -t "$S"/*.h | head -1)
    for f in "$@" XtFiles XtWaveFile XtDiskImage XtPatchStore XtFirmware XtFwMachine XtMultiBandPlayer XtSoloVoice \
             XtSoloEncoder Sh4Interp Sh4Setup XtFwEncode XtFwEvents; do
        [ "$f.cpp" = "$F" ] && continue
        L+=("$OBJ/$f.o")
        [ "$OBJ/$f.o" -nt "$S/$f.cpp" ] && [ "$OBJ/$f.o" -nt "$H" ] && continue
        "$TC/clang++" -isysroot "$SDK" -std=c++20 -O2 -D"$D" -DXT_HARNESS_SWITCHES -c "$S/$f.cpp" -o "$OBJ/$f.$$.o" \
            && mv "$OBJ/$f.$$.o" "$OBJ/$f.o"
    done
}
# xt_fx's parts but the planted one: the ports named and the interpreter, each a kept object in $M/fx_obj; then its check,
# its own files from v204 (XtFxCheck*.cpp, moved out of XtFxChip.cpp), with the research switches.  The fx ports' plants
# are in the ports, never in the check.
fxParts() {   # fxParts <the ports kept, without .cpp ...>
    D=XT_FX_MAIN
    EXTRA=(-I"$REPO/research/third_party/gearmulator_esp" "${HARNESS_SWITCHES[@]}")
    OBJ="$M/fx_obj"
    mkdir -p "$OBJ"
    L=("$S/Sh4Setup.cpp")
    local f src o
    for f in Sh4Interp "$@"; do
        keptObject "$OBJ/$f.o" "$S/$f.cpp"
        L+=("$OBJ/$f.o")
    done
    for src in "$S"/XtFxCheck*.cpp; do
        o="$OBJ/$(basename "$src" .cpp).o"
        keptObject "$o" "$src" -DXT_FX_MAIN -DXT_HARNESS_SWITCHES -I"$REPO/research/third_party/gearmulator_esp" -I"$S"
        L+=("$o")
    done
}
