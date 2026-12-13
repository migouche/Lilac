#!/usr/bin/env bash
# End-to-end checks for the Lilac compiler.
set -euo pipefail

compiler=${1:?usage: integration.sh <compiler-binary>}
root=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

fail() {
    echo "integration FAILED: $*" >&2
    exit 1
}

"$compiler" --help > /dev/null || fail "--help exited nonzero"

# Program contract: compile and run each fixture, checking the exit code.
check_program() {
    local source=$1
    local expected=$2
    local level=$3
    local exe="$tmp/$(basename "${source%.llc}")-O$level"

    "$compiler" "$root/$source" "-O$level" -o "$exe" \
        || fail "could not compile $source at -O$level"
    [ -x "$exe" ] || fail "$source did not produce an executable"
    set +e
    "$exe"
    local status=$?
    set -e
    [ "$status" -eq "$expected" ] \
        || fail "$source at -O$level exited $status, expected $expected"
}

for level in 0 2; do
    check_program data/compiles.llc 0 "$level"
    check_program data/function.llc 3 "$level"
    check_program data/enum.llc 0 "$level"
done

# Textual IR must be accepted by LLVM's parser and verifier.
"$compiler" "$root/data/compiles.llc" --emit-llvm -o "$tmp/compiles.ll" \
    || fail "--emit-llvm exited nonzero"
[ -s "$tmp/compiles.ll" ] || fail "--emit-llvm produced no IR"
llvm-as "$tmp/compiles.ll" -o /dev/null \
    || fail "llvm-as rejected the emitted IR"
opt -passes=verify "$tmp/compiles.ll" -S -o /dev/null \
    || fail "opt rejected the emitted IR"

# Object and assembly emission.
"$compiler" "$root/data/function.llc" -c -o "$tmp/function.o" \
    || fail "-c exited nonzero"
[ -s "$tmp/function.o" ] || fail "-c produced no object file"
llvm-objdump -d "$tmp/function.o" > /dev/null \
    || fail "the emitted object is not a valid object file"

"$compiler" "$root/data/function.llc" -S -o "$tmp/function.s" \
    || fail "-S exited nonzero"
[ -s "$tmp/function.s" ] || fail "-S produced no assembly"

# Parse-only mode.
"$compiler" "$root/data/function.llc" -p > /dev/null \
    || fail "-p exited nonzero"

# A program without an entry point must fail at link time, not silently.
printf 'func f void -> int {\n    f() = 1;\n}\n' > "$tmp/nomain.llc"
set +e
"$compiler" "$tmp/nomain.llc" -o "$tmp/nomain" > "$tmp/nomain.out" 2> "$tmp/nomain.err"
status=$?
set -e
[ "$status" -ne 0 ] || fail "program without main linked successfully"
grep -q 'error:' "$tmp/nomain.err" \
    || fail "link failure produced no error diagnostic: $(cat "$tmp/nomain.err")"

# Invalid input must fail with a located diagnostic on stderr.
printf 'func main void -> int {\n    main( = 1;\n}\n' > "$tmp/bad.llc"
set +e
"$compiler" "$tmp/bad.llc" -o "$tmp/bad" > "$tmp/bad.out" 2> "$tmp/bad.err"
status=$?
set -e
[ "$status" -ne 0 ] || fail "invalid source compiled successfully"
grep -q 'error:' "$tmp/bad.err" || fail "invalid source produced no error diagnostic"
grep -Eq 'bad\.llc:[0-9]+:[0-9]+: error:' "$tmp/bad.err" \
    || fail "diagnostic is missing file:line:column: $(cat "$tmp/bad.err")"

echo "integration: ok"
