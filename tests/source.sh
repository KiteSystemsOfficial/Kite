#!/bin/bash
# Offline ARM64 checks without a VM, model or personal profile.
set -euo pipefail
umask 077
cd "$(dirname "$0")/.."
python3 -IB tests/profile.py
if [[ -e .git ]]; then
    python3 -IB tests/preflight.py
fi
scratch="$(mktemp -d "${TMPDIR:-/tmp}/kite-arm64.XXXXXXXX")"
trap 'rm -f -- "$scratch/memory" "$scratch/policy"; rmdir "$scratch"' EXIT
for unit in memory policy; do
    "${CC:-clang}" -O2 -fno-builtin "tests/$unit.c" -o "$scratch/$unit"
    "$scratch/$unit"
done
if [[ "$(uname -s)" == Darwin && "$(uname -m)" == arm64 ]]; then
    bash tests/radio_reply.sh
fi
