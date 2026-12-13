#!/usr/bin/env bash
#
# mayhem/build.sh — build Dopamine's fuzz harnesses and the known-answer tool test.sh runs.
#
# Dopamine is an iOS jailbreak built with Xcode/Theos; none of its Makefiles run on Linux. The
# portable, attacker-facing code is compiled directly here against the Darwin-header shims in
# mayhem/shim/:
#   - ChOma (BaseBin/ChOma): Mach-O / FAT / code-signature parsing   -> fuzz_choma_macho
#   - libjailbreak signatures.c, file-parsing half (launchd trust path) -> fuzz_signatures
#   - libjailbreak jbserver.c + launchdhook jbserver tables/jbsettings -> fuzz_jbserver
#
# ChOma is a git submodule. A recursive checkout has it in-tree and it is built from there;
# otherwise (a plain clone, the offline rebuild) it comes from the copy the Dockerfile caches at the
# gitlink commit under /opt/toolchains/deps/choma-<commit>/src.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
: "${CHOMA_COMMIT:=7dccded6bc17081c08f5f5cdbd7a4b051543a825}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
if [ -f BaseBin/ChOma/src/Fat.c ]; then
  CHOMA_SRC="$SRC/BaseBin/ChOma/src"
else
  CHOMA_SRC="${CHOMA_SRC:-/opt/toolchains/deps/choma-${CHOMA_COMMIT:0:7}/src/src}"
fi
[ -f "$CHOMA_SRC/Fat.c" ] || { echo "ChOma sources not found at $CHOMA_SRC" >&2; exit 1; }

OUT="$SRC/mayhem/build"
SHIM="$SRC/mayhem/shim"
mkdir -p "$OUT/include"
# Dopamine includes ChOma as <choma/X.h> (ChOma's Makefile copies src/*.h to include/choma/).
rm -rf "$OUT/include/choma"
mkdir -p "$OUT/include/choma"
cp "$CHOMA_SRC"/*.h "$OUT/include/choma/"

# signatures.c up to (not including) siginfo_resolve_superblob(): the file-parsing half. Its five
# kernel-facing includes are replaced by blank lines (keeping line numbers) and the shim header is
# included instead; #line keeps diagnostics/backtraces pointing at the real source file.
SIG_SRC="$SRC/BaseBin/libjailbreak/src/signatures.c"
SIG_GEN="$OUT/signatures_parse.c"
cut_line=$(grep -n '^CS_SuperBlob \*siginfo_resolve_superblob' "$SIG_SRC" | cut -d: -f1)
[ -n "$cut_line" ] || { echo "signatures.c layout changed: siginfo_resolve_superblob not found" >&2; exit 1; }
{
  echo '#include "libjailbreak_signatures_shim.h"'
  echo "#line 1 \"$SIG_SRC\""
  head -n $((cut_line - 1)) "$SIG_SRC" | sed -E 's@^#include "(trustcache|util|kernel|primitives|codesign)\.h"@@'
} > "$SIG_GEN.tmp"
mv "$SIG_GEN.tmp" "$SIG_GEN"

# jbserver (launchd's XPC server): jbserver.c with its kernel-facing "util.h" include blanked, the
# real jbserver_global.c / jbsettings.c, and each launchdhook/src/jbserver/jbdomain_*.c reduced to its
# `struct jbserver_domain g*Domain = { ... };` table, verbatim (#line keeps the source location).
# Handlers in those tables other than jbsettings_get/set become stubs returning -1; permission
# handlers become "allow" stubs. Headers resolve as <libjailbreak/X.h> via a symlink, like the
# upstream build's include dir.
ln -sfn "$SRC/BaseBin/libjailbreak/src" "$OUT/include/libjailbreak"
JBS_DIR="$SRC/BaseBin/launchdhook/src/jbserver"
JB_SRC="$SRC/BaseBin/libjailbreak/src/jbserver.c"
{
  echo "#line 1 \"$JB_SRC\""
  sed -E 's@^#include "util\.h"@@' "$JB_SRC"
} > "$OUT/jbserver_dispatch.c.tmp"
mv "$OUT/jbserver_dispatch.c.tmp" "$OUT/jbserver_dispatch.c"
JB_GEN_UNITS=""
for dom in systemwide platform watchdog root dopamine; do
  f="$JBS_DIR/jbdomain_$dom.c"
  start=$(grep -nE '^struct jbserver_domain g[A-Za-z]+Domain = \{' "$f" | head -1 | cut -d: -f1)
  [ -n "$start" ] || { echo "no domain table in $f" >&2; exit 1; }
  end=$(awk -v s="$start" 'NR > s && /^};/ { print NR; exit }' "$f")
  [ -n "$end" ] || { echo "unterminated domain table in $f" >&2; exit 1; }
  table=$(sed -n "${start},${end}p" "$f")
  g="$OUT/jbdomain_${dom}_table.c"
  {
    echo '#include <libjailbreak/jbserver.h>'
    echo '#include "jbsettings.h"'
    printf '%s\n' "$table" | grep -oE '\.permissionHandler = [A-Za-z_][A-Za-z0-9_]*' | awk '{print $3}' | sort -u |
      while read -r h; do echo "static bool $h(audit_token_t t) { (void)t; return true; }"; done
    printf '%s\n' "$table" | grep -oE '\.handler = [A-Za-z_][A-Za-z0-9_]*' | awk '{print $3}' | sort -u |
      grep -vxE 'jbsettings_get|jbsettings_set' |
      while read -r h; do echo "static int $h() { return -1; }"; done
    echo "#line $start \"$f\""
    printf '%s\n' "$table"
  } > "$g.tmp"
  mv "$g.tmp" "$g"
  JB_GEN_UNITS="$JB_GEN_UNITS $g"
done
JB_UNITS="$OUT/jbserver_dispatch.c $JBS_DIR/jbserver_global.c $JBS_DIR/jbsettings.c $JB_GEN_UNITS"

# ChOma units the parsers need (Entitlements.c/DER.c need CoreFoundation, Host.c needs sysctl;
# none of the code below calls them — host_get_cpu_information is supplied by each harness).
CHOMA_UNITS="Fat MachO MachOLoadCommand CSBlob CodeDirectory MemoryStream BufferedStream FileStream Util Base64 arm64 DyldSharedCache PatchFinder PatchFinder_arm64"
COMMON_CFLAGS="-D_GNU_SOURCE -fblocks -DDISABLE_SIGNING=1 -include $SHIM/darwin_compat.h -I$SHIM -I$OUT/include -I$SRC/BaseBin/libjailbreak/src -w"
LIBS="-lBlocksRuntime -lcrypto -lm"

# build_set <dir> <flags...>: compile ChOma + signatures_parse.c into <dir>/libdopamine_parse.a
build_set() {
  local dir="$1"; shift
  local flags="$*"
  mkdir -p "$dir"
  local objs=()
  local pids=()
  for u in $CHOMA_UNITS; do
    $CC $flags $COMMON_CFLAGS -c "$CHOMA_SRC/$u.c" -o "$dir/$u.o" &
    pids+=($!)
    objs+=("$dir/$u.o")
    if [ "${#pids[@]}" -ge "$MAYHEM_JOBS" ]; then wait "${pids[0]}"; pids=("${pids[@]:1}"); fi
  done
  $CC $flags $COMMON_CFLAGS -c "$SIG_GEN" -o "$dir/signatures_parse.o"
  objs+=("$dir/signatures_parse.o")
  for p in "${pids[@]}"; do wait "$p"; done
  rm -f "$dir/libdopamine_parse.a"
  ar rcs "$dir/libdopamine_parse.a" "${objs[@]}"
  local jobjs=()
  for u in $JB_UNITS; do
    local o="$dir/jb_$(basename "${u%.c}").o"
    local extra=""
    # jbserver.c calls every action handler through one 8-argument `int (*)(void *, ...)` pointer
    # by design (jbserver.c:85), so UBSan's `function` check fires on every dispatched message.
    # Relaxed on that one file only; the rest of UBSan and ASan stay on and halting.
    case "$u:$flags" in *jbserver_dispatch.c:*undefined*) extra="-fno-sanitize=function" ;; esac
    $CC $flags $extra $COMMON_CFLAGS -I"$JBS_DIR" -c "$u" -o "$o"
    jobjs+=("$o")
  done
  $CC $flags $COMMON_CFLAGS -c "$SRC/mayhem/harnesses/xpc_shim.c" -o "$dir/xpc_shim.o"
  jobjs+=("$dir/xpc_shim.o")
  rm -f "$dir/libjbserver.a"
  ar rcs "$dir/libjbserver.a" "${jobjs[@]}"
}

# 1) Fuzz build: project sources instrumented with the sanitizers + DWARF 3.
#    UBSan's `alignment` check is relaxed (only when sanitizers are on): ChOma reads CS blobs in place
#    at whatever offset the superblob index names, and Apple's own signed binaries put them at
#    unaligned offsets, so it fires on every real seed (CSBlob.c csd_superblob_decode). Unaligned
#    loads are well-defined on the arm64 targets this code runs on. ASan and the rest of UBSan halt.
#    -fsanitize=fuzzer-no-link (unconditional) puts SanCov on the library and harness objects; the
#    engine flag at link time alone would only cover nothing we compile here.
FUZZ_FLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -O1 -fsanitize=fuzzer-no-link"
case "$SANITIZER_FLAGS" in *undefined*) FUZZ_FLAGS="$FUZZ_FLAGS -fno-sanitize=alignment" ;; esac
build_set "$OUT/fuzz" $FUZZ_FLAGS
$CC $FUZZ_FLAGS -c "$SRC/mayhem/lsan_off.c" -o "$OUT/fuzz/lsan_off.o"
$CC $FUZZ_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OUT/fuzz/standalone_main.o"

# 2) Harnesses: libFuzzer binary + run-once standalone reproducer each.
for h in fuzz_choma_macho fuzz_signatures fuzz_jbserver; do
  $CC $FUZZ_FLAGS $COMMON_CFLAGS -c "$SRC/mayhem/harnesses/$h.c" -o "$OUT/fuzz/$h.o"
  $CC $FUZZ_FLAGS $LIB_FUZZING_ENGINE "$OUT/fuzz/$h.o" "$OUT/fuzz/lsan_off.o" \
      "$OUT/fuzz/libjbserver.a" "$OUT/fuzz/libdopamine_parse.a" $LIBS -o "$SRC/$h"
  $CC $FUZZ_FLAGS "$OUT/fuzz/standalone_main.o" "$OUT/fuzz/$h.o" "$OUT/fuzz/lsan_off.o" \
      "$OUT/fuzz/libjbserver.a" "$OUT/fuzz/libdopamine_parse.a" $LIBS -o "$SRC/$h-standalone"
done

# 3) Known-answer tool for test.sh, with normal (unsanitized) flags.
TEST_FLAGS="-O2 $COVERAGE_FLAGS"
build_set "$OUT/test" $TEST_FLAGS
$CC $TEST_FLAGS $COMMON_CFLAGS "$SRC/mayhem/tests/macho_inspect.c" \
    "$OUT/test/libdopamine_parse.a" $LIBS -o "$OUT/macho_inspect"
$CC $TEST_FLAGS $COMMON_CFLAGS "$SRC/mayhem/tests/jbserver_check.c" \
    "$OUT/test/libjbserver.a" "$OUT/test/libdopamine_parse.a" $LIBS -o "$OUT/jbserver_check"

echo "built: $SRC/fuzz_choma_macho $SRC/fuzz_signatures $SRC/fuzz_jbserver (+ -standalone), $OUT/macho_inspect $OUT/jbserver_check"
