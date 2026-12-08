#!/bin/bash
# checktest_test.sh: verify.sh's checkTest (checktest.sh) on a stand-in test of two sections whose last line reads
# clean either way (v687; workflow-bugs.md): when its first section fails, as VSynthEmuArpPluginTest's msmplugin and
# zone switch did behind "zone project: 9/9 checks hold", the run must set rc, say FAILED with the test's name, and
# keep its whole output, the first section's failure in it; when it passes, its last line alone and rc as it was.
# A second or so; in verify.sh.
set -euo pipefail
D="$(dirname "$0")"
source "$D/env.sh"
source "$D/checktest.sh"
T=$(mktemp -d)
trap 'rm -rf "${T:?}"' EXIT
WORK="$T"
STANDIN="$T/StandinTest"
printf '%s\n' '#!/bin/bash' 'echo "first: 1 of 2 checks failed"' 'echo "last: 9/9 checks hold"' \
    '[ "${PASS:-0}" = 1 ]' > "$STANDIN"
chmod +x "$STANDIN"
wrong=0
say() {
    echo "checktest_test: $1"
    wrong=$((wrong + 1))
}

rc=0
failed=$(checkTest PASS=0 "$STANDIN"; echo "rc=$rc")
grep -q '^last: 9/9 checks hold$' <<< "$failed" || say "a failed run should still say its last line: $failed"
grep -q '^FAILED: StandinTest' <<< "$failed" || say "a failed run should say FAILED with its name: $failed"
grep -q '^rc=1$' <<< "$failed" || say "a failed run should fail verify.sh: $failed"
kept=("$T"/verify_failed_*StandinTest.log)
[ -f "${kept[0]}" ] && grep -q '^first: 1 of 2 checks failed$' "${kept[0]}" ||
    say "a failed run's whole output should be kept, its first section's failure in it"

rc=0
passed=$(checkTest PASS=1 "$STANDIN"; echo "rc=$rc")
[ "$passed" = $'last: 9/9 checks hold\nrc=0' ] || say "a passing run should say its last line alone: $passed"

[ "$wrong" = 0 ] || exit 1
echo "checktest: 2 cases as they should be"
