#!/bin/sh
set -eu

BIN="${1:-./build/dfa-trace-debug}"
TMP_OUT=$(mktemp)
TMP_ERR=$(mktemp)
trap 'rm -f "$TMP_OUT" "$TMP_ERR"' EXIT

expect_cmd() {
    expected_rc="$1"
    shift
    set +e
    "$BIN" "$@" >"$TMP_OUT" 2>"$TMP_ERR"
    rc=$?
    set -e
    if [ "$rc" -ne "$expected_rc" ]; then
        echo "FAIL: expected exit code $expected_rc, got $rc for: $BIN $*" >&2
        echo "--- stdout ---" >&2
        cat "$TMP_OUT" >&2
        echo "--- stderr ---" >&2
        cat "$TMP_ERR" >&2
        exit 1
    fi
}

# 1. Accepted with --trace
expect_cmd 0 --trace examples/bin_mod3.afd 110
grep -q "Initial state: q0" "$TMP_OUT"
grep -q "q0 --(1)--> q1" "$TMP_OUT"
grep -q "q1 --(1)--> q0" "$TMP_OUT"
grep -q "q0 --(0)--> q0" "$TMP_OUT"
grep -q "^ACCEPTED$" "$TMP_OUT"

# 2. Empty input accepted with --trace
expect_cmd 0 --trace examples/bin_mod3.afd ""
grep -q "Initial state: q0" "$TMP_OUT"
grep -q "(empty input)" "$TMP_OUT"
grep -q "^ACCEPTED$" "$TMP_OUT"

# 3. Rejected string (exit code 1)
expect_cmd 1 examples/bin_mod3.afd 101
grep -q "^REJECTED$" "$TMP_OUT"

# 4. Invalid symbol in input (exit code 1 + diagnostic on stderr)
expect_cmd 1 --trace examples/bin_even.afd 102
grep -q "^REJECTED$" "$TMP_OUT"
grep -q "invalid symbol '2' at index 2" "$TMP_ERR"

# 5. Partial DFA missing transition (exit code 1)
expect_cmd 1 --trace examples/identifier.afd 0abc
grep -q "start --(0)--> <undefined>" "$TMP_OUT"
grep -q "^REJECTED$" "$TMP_OUT"
grep -q "no transition from state 'start' on symbol '0' at index 0" "$TMP_ERR"

# 6. --check and --strict on total DFA (exit code 0)
expect_cmd 0 --check --strict examples/bin_mod3.afd
grep -q "OK: valid DFA" "$TMP_OUT"

# 7. --check and --strict on partial DFA (exit code 2)
expect_cmd 2 --check --strict examples/identifier.afd
grep -q "missing transition" "$TMP_ERR"

# 8. Invalid .afd file (exit code 2)
expect_cmd 2 tests/fixtures/duplicate_transition.afd 0
grep -q "non-deterministic duplicate transition" "$TMP_ERR"

# 9. --help and --version (exit code 0)
expect_cmd 0 --help
expect_cmd 0 --version

# 10. Merged stdout/stderr ordering on invalid symbol
TMP_MERGED=$(mktemp)
set +e
"$BIN" --trace examples/bin_even.afd 102 >"$TMP_MERGED" 2>&1
rc=$?
set -e
if [ "$rc" -ne 1 ]; then
    rm -f "$TMP_MERGED"
    echo "FAIL: expected exit code 1 for merged ordering check, got $rc" >&2
    exit 1
fi
awk '
    /Initial state: q_start/ { seen_init = NR }
    /Error: invalid symbol/ { seen_err = NR }
    /^REJECTED$/ { seen_rej = NR }
    END {
        if (!(seen_init > 0 && seen_err > seen_init && seen_rej > seen_err)) {
            exit 1
        }
    }
' "$TMP_MERGED"
rm -f "$TMP_MERGED"

echo "CLI test suite: all checks passed"
