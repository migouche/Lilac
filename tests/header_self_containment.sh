#!/usr/bin/env bash
# Every public header must compile on its own.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
cxx=${CXX:-clang++}
jobs=${JOBS:-$(nproc)}

llvm_cppflags=$(llvm-config --cppflags)

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

mapfile -t headers < <(cd "$root" && find include -name '*.h' | sed 's#^include/##' | sort)

if [ ${#headers[@]} -eq 0 ]; then
    echo "header check: no headers found" >&2
    exit 1
fi

export root cxx llvm_cppflags tmp

check_one() {
    local header=$1
    local src="$tmp/${header//\//_}.cpp"
    local log="$tmp/${header//\//_}.log"
    printf '#include "%s"\n' "$header" > "$src"
    if ! $cxx -std=c++23 -fsyntax-only -I"$root/include" -I"$root/libs" \
            $llvm_cppflags "$src" > "$log" 2>&1; then
        echo "header check FAILED: $header"
        cat "$log"
        return 1
    fi
}

export -f check_one

printf '%s\n' "${headers[@]}" | xargs -P "$jobs" -n 1 bash -c 'check_one "$1"' _

echo "header check: ${#headers[@]} headers OK"
