# mutate_filesrun.sh, sourced by mutate.sh: a files port's planted xt_files run against fcheck's baseline (moved out of
# mutate.sh as it stood, v701), and its stop at the first line that differs.  Needs mutate.sh's M, N, ROM, REPO and P.

# The planted run into $M/$N.all, read through a FIFO (bash 3.2 has no coproc) and stopped at its first line not in
# baseline $1: then FILES_STOPPED is 1 and the run is killed.  Its exit status otherwise.  xt_files writes each line as
# its check ends (v701), so a plant's first line that differs comes out when that check does, not at the run's end.
FILES_PID=
FILES_FIFO=
filesFirst() {
    local st
    FILES_STOPPED=0
    FILES_FIFO="$M/$N.fifo"
    rm -f "$FILES_FIFO"
    mkfifo "$FILES_FIFO"
    trap 'kill "$FILES_PID" 2>/dev/null; rm -f "$FILES_FIFO"' EXIT INT TERM
    "$M/$N" "$ROM" 2>/dev/null > "$FILES_FIFO" &
    FILES_PID=$!
    awk -v base="$1" 'BEGIN { while ((getline l < base) > 0) b[l] = 1 } { print } !($0 in b) { exit 3 }' \
        < "$FILES_FIFO" > "$M/$N.all"
    if [ $? = 3 ]; then
        FILES_STOPPED=1
        kill "$FILES_PID" 2>/dev/null
    fi
    wait "$FILES_PID"
    st=$?
    FILES_PID=
    rm -f "$FILES_FIFO"
    return "$st"
}

# The baseline's whole xt_files section, as xt_files gains lines (v148, v155): a line the run prints that isn't in it
# differs, and one of it the run doesn't print.  With XT_FILES_STOP set (mutate_files.py sets it, v701) the run stops
# at its first line not in it, and that line is the one said: a plant needs one, and xt_files whole is 90 s.  A run
# with nothing planted prints none, so it runs whole and is compared whole.  The last line: "files: N different".
filesRun() {
    local B="$REPO/research/tools/fcheck_baseline.txt" T="$M/$N.base" st
    awk '/^== /{s = ($0 == "== xt_files"); next} s' "$B" > "$T"
    FILES_STOPPED=0
    if [ -n "${XT_FILES_STOP:-}" ]; then
        filesFirst "$T"
        st=$?
    else
        "$M/$N" "$ROM" 2>/dev/null > "$M/$N.all"
        st=$?
    fi
    if [ "$FILES_STOPPED" = 1 ]; then
        tail -1 "$M/$N.all" > "$M/$N.out"
        grep -E "$P" "$M/$N.out"
        echo "files: 1 different, the first line not in the baseline (XT_FILES_STOP)"
        return
    fi
    grep -vxF -f "$T" "$M/$N.all" > "$M/$N.out"
    grep -vxF -f "$M/$N.all" "$T" | sed 's/^/missing: /' >> "$M/$N.out"
    [ "$st" -ge 128 ] && echo "x: the run died, signal $((st - 128))" >> "$M/$N.out"
    grep -E "$P" "$M/$N.out"
    echo "files: $(grep -c . "$M/$N.out") different lines from the baseline"
}
