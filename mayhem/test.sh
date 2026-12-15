#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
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

# Runs the known-answer oracle built by build.sh (mayhem/out/mapnik_oracle) and svg2png on a
# fixed SVG, and checks the PNG it writes has the SVG's declared size.
ORACLE="$SRC/mayhem/out/mapnik_oracle"
SVG2PNG="$SRC/mayhem/out/svg2png"
for b in "$ORACLE" "$SVG2PNG"; do
  [ -x "$b" ] || { echo "missing $b — run mayhem/build.sh" >&2; emit_ctrf "mapnik-oracle" 0 1; exit 1; }
done
EXPECTED=10   # 9 oracle checks + svg2png
passed=0; failed=0
out=$("$ORACLE" 2>&1); echo "$out"
p=$(printf '%s\n' "$out" | grep -c '^PASS ' || true)
f=$(printf '%s\n' "$out" | grep -c '^FAIL ' || true)
passed=$((passed + p)); failed=$((failed + f))

tmp=$(mktemp -d)
printf '<svg xmlns="http://www.w3.org/2000/svg" width="40" height="30"><rect x="0" y="0" width="40" height="30" fill="#00ff00"/></svg>\n' > "$tmp/t.svg"
"$SVG2PNG" "$tmp/t.svg" >/dev/null 2>&1 || true
dims=$(od -An -tu1 -j16 -N8 "$tmp/t.png" 2>/dev/null | tr -s ' ' | sed 's/^ //')
if [ "$dims" = "0 0 0 40 0 0 0 30" ]; then echo "PASS svg2png_size"; passed=$((passed+1)); else echo "FAIL svg2png_size: '$dims'"; failed=$((failed+1)); fi
rm -rf "$tmp"

# Any check that did not report counts as failed (a neutered oracle prints nothing).
missing=$(( EXPECTED - passed - failed )); [ "$missing" -gt 0 ] && failed=$((failed + missing))
emit_ctrf "mapnik-oracle" "$passed" "$failed"
