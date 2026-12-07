#!/usr/bin/env bash
# mayhem/test.sh — run DB4S's own QtTest unit tests (built by build.sh with normal flags) and report
# their pass/fail counts. QtTest asserts parsed values (SQL object model, CSV fields, regexes, row cache).
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

export QT_QPA_PLATFORM=offscreen
export HOME="${TMPDIR:-/tmp}/db4s-test-home"
mkdir -p "$HOME"
passed=0; failed=0; skipped=0
for t in test-sqlobjects test-import test-regex test-cache test-global-filter; do
  bin="build-tests/src/tests/$t"
  if [ ! -x "$bin" ]; then echo "missing $bin (build.sh did not build it)"; failed=$((failed+1)); continue; fi
  log=$("$bin" 2>&1); rc=$?
  echo "$log" | tail -n 3
  # QtTest summary: "Totals: P passed, F failed, S skipped, B blacklisted, ..."
  tot=$(echo "$log" | grep -E '^Totals: ' | tail -n 1)
  if [ -z "$tot" ]; then echo "$t: no QtTest totals (rc=$rc)"; failed=$((failed+1)); continue; fi
  p=$(echo "$tot" | sed -E 's/.* ([0-9]+) passed.*/\1/')
  f=$(echo "$tot" | sed -E 's/.* ([0-9]+) failed.*/\1/')
  s=$(echo "$tot" | sed -E 's/.* ([0-9]+) skipped.*/\1/')
  [ "$rc" -ne 0 ] && [ "$f" -eq 0 ] && f=1
  passed=$((passed+p)); failed=$((failed+f)); skipped=$((skipped+s))
done
emit_ctrf qtest "$passed" "$failed" "$skipped"
