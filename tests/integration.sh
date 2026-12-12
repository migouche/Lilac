#!/usr/bin/env bash
# End-to-end checks for the Lilac compiler. Expanded by later tasks.
set -euo pipefail

compiler=${1:?usage: integration.sh <compiler-binary>}

"$compiler" --help > /dev/null

echo "integration: ok"
