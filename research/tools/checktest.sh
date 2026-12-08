# checktest.sh, sourced by verify.sh (v687, moved out of it): checkTest, a test of this build run in the checkout.
# It needs the caller's REPO and WORK (env.sh) and sets its rc.  checktest_test.sh holds it to what follows.
# A test of this build, run in the checkout: its last line, and the run fails as it does.  VAR=value first goes to its
# environment.  A run that fails also says FAILED with its test's name and keeps its whole output in WORK: a test of
# several sections can fail in an earlier one behind a last line that reads clean (v687: VSynthEmuArpPluginTest's
# msmplugin and zone switch behind "zone project: 9/9 checks hold").
checkTest() {
    local o code=0 name="" arg log
    o=$(cd "$REPO" && env "$@" 2>&1) || code=$?
    echo "$o" | tail -1
    [ "$code" = 0 ] && return 0
    rc=1
    for arg in "$@"; do
        [[ "$arg" == *=* ]] && continue
        name=$(basename "$arg")
        break
    done
    checkFailed=$((${checkFailed:-0} + 1))
    log="$WORK/verify_failed_${checkFailed}_$name.log"
    echo "$o" > "$log"
    echo "FAILED: $name exit $code; its whole output in $log"
}
