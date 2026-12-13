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

# EDIT: RUN the test runner that mayhem/build.sh produced, then map its output to counts.
#   ctest:        (cd build-tests && ctest) ; parse "<P> tests passed, <F> failed out of <T>"
#   gtest binary: ./build-tests/<prog> ; parse "[==========] N ... ran." / "[  PASSED  ] P" / "[ SKIPPED ] S"
#   make/minunit: ./out/<runner> ; parse its pass/fail/total
# Do NOT compile here — if the runner is absent, fail (build.sh should have produced it).

# Known-answer tests: mayhem/build/macho_inspect (built by build.sh with normal flags) parses
# real signed Mach-O/FAT binaries tracked in the upstream tree with ChOma + Dopamine's
# signatures.c, and its summary (slice headers, load commands, segments, symbol counts,
# dependencies, cdhashes, the untrusted-cdhash list file_collect_untrusted_cdhashes returns)
# must match the golden output byte for byte. The cdhashes were cross-checked independently
# (SHA-256 over the CodeDirectory blob).
TOOL="$SRC/mayhem/build/macho_inspect"
[ -x "$TOOL" ] || { echo "missing $TOOL — run mayhem/build.sh first" >&2; emit_ctrf "dopamine-golden" 0 1; exit 1; }

passed=0; failed=0
check() {
  local input="$1" golden="$2"
  if diff -u "$SRC/mayhem/tests/golden/$golden.txt" <("$TOOL" "$SRC/$input" 2>&1); then
    echo "PASS $golden"; passed=$((passed + 1))
  else
    echo "FAIL $golden"; failed=$((failed + 1))
  fi
}
check BaseBin/libintl.8.dylib libintl
check BaseBin/tar tar
check BaseBin/_external/basebin/fallback/CydiaSubstrate.framework/CydiaSubstrate CydiaSubstrate

# jbserver dispatch known-answer test: jbsettings_set through the real XPC dispatch and domain
# tables must update the settings and reply with the expected results (mayhem/build/jbserver_check).
JB="$SRC/mayhem/build/jbserver_check"
if [ -x "$JB" ] && diff -u "$SRC/mayhem/tests/golden/jbserver.txt" <("$JB" 2>&1); then
  echo "PASS jbserver"; passed=$((passed + 1))
else
  echo "FAIL jbserver"; failed=$((failed + 1))
fi

emit_ctrf "dopamine-golden" "$passed" "$failed"
