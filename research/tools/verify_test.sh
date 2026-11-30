#!/bin/bash
# verify_test.sh: verify.sh fails the run when a line it prints fails (R4 of .claude/claude-packs-review.md).  A stub
# auval first on PATH fails; the run must end non-zero, the auval line of each AU (the instrument's aumu and, v461, the
# effect build's aumf) saying so.  v499: a second stub validates each AU but publishes 5 parameters, not its mode's; the
# run must end non-zero too, each AU's line saying its count isn't its mode's.  It runs the whole of verify.sh (a few
# minutes) once a stub, so run it after a verify.sh that passed: then the stub is the one thing that fails.  Not in
# verify.sh.
set -euo pipefail
source "$(dirname "$0")/env.sh"
T=$(mktemp -d)
trap 'rm -rf "${T:?}"' EXIT
mkdir -p "$T/bin"

# verify.sh with `body` as auval's script: the run's status in `st`, and whether each AU's line holds `says` in `ok`
stubRun() {
    local body="$1" says="$2" kind line
    printf '#!/bin/sh\n%s\n' "$body" > "$T/bin/auval"
    chmod +x "$T/bin/auval"
    set +e
    out=$(PATH="$T/bin:$PATH" bash "$(dirname "$0")/verify.sh" 2>&1)
    st=$?
    set -e
    ok=1
    for kind in aumu aumf; do
        line=$(echo "$out" | grep "^auval $kind:" || true)
        [[ "$line" == *"$says"* ]] || { ok=0; echo "verify test: auval $kind's line \"$line\""; }
    done
}

rc=0
stubRun 'echo "FAIL: a stub auval, for verify_test.sh"; exit 1' "FAIL: a stub auval"
if [ "$st" -ne 0 ] && [ "$ok" = 1 ]; then
    echo "verify test: a failed auval fails the run, for both AUs"
else
    echo "verify test: with a failed auval verify.sh exited $st"
    rc=1
fi
stubRun 'echo "# # # 5 Global Scope Parameters:"; echo "AU VALIDATION SUCCEEDED"' "not its mode's"
if [ "$st" -ne 0 ] && [ "$ok" = 1 ]; then
    echo "verify test: an AU publishing other than its mode's parameters fails the run, for both AUs"
else
    echo "verify test: with the wrong count verify.sh exited $st"
    rc=1
fi
exit "$rc"
