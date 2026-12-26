#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export ZIG_GLOBAL_CACHE_DIR="$PWD/build/global" ZIG_LOCAL_CACHE_DIR="$PWD/build/cache"
ZIG="${ZIG:-zig}"
if [[ ! -f build/base-inter.zst || ! -f build/Image || "${1:-}" == --refresh ]]; then
    python3 -IB guest/packages.py build --fetch
    python3 -IB guest/prepare.py "$ZIG" --unpack --refresh
else
    python3 -IB guest/prepare.py "$ZIG"
fi
python3 -IB guest/pack.py
