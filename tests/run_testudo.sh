#!/usr/bin/env bash
set -euo pipefail

if [ "$#" -lt 2 ]; then
  echo "usage: $0 <testudo-bin> <shared-lib> <test.ttb>..." >&2
  exit 2
fi

testudo_bin="$1"
shared_lib="$2"
shift 2

if [ ! -x "$testudo_bin" ]; then
  # fall back to PATH
  if command -v "$(basename "$testudo_bin")" >/dev/null 2>&1; then
    testudo_bin="$(command -v "$(basename "$testudo_bin")")"
  else
    echo "testudo not found: $testudo_bin" >&2
    exit 127
  fi
fi

home_local_lib="${HOME}/local/lib"
shared_lib_dir="$(cd "$(dirname "$shared_lib")" && pwd)"
export LD_LIBRARY_PATH="${home_local_lib}:${shared_lib_dir}${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"

tmp="$(mktemp -d "${TMPDIR:-/tmp}/lilac-testudo.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT

xml="$tmp/report.xml"
# Run via XML for machine-readable pass/fail; also print a color summary.
"$testudo_bin" run -f xml "$shared_lib" "$@" >"$xml"
"$testudo_bin" xml_to_color <"$xml" || true

# Fail if any stats node reports failures or errors.
if grep -Eq 'n_failed="[1-9][0-9]*"|n_errors="[1-9][0-9]*"' "$xml"; then
  echo "testudo: FAIL" >&2
  cat "$xml" >&2
  exit 1
fi

echo "testudo: ok"
