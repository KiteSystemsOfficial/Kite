#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
mkdir -p build vm
scratch="$(mktemp -d build/wifi.XXXXXXXX)"
app="$scratch/KiteWiFi.app"
mkdir -p "$app/Contents/MacOS"
cp host/macos/WiFi.plist "$app/Contents/Info.plist"
clang -std=c11 -fobjc-arc -fblocks -O2 -arch arm64 -mmacosx-version-min=13.3 -Wall -Wextra -Werror -Wno-deprecated-declarations -Isrc host/macos/wifi.m -framework AppKit -framework CoreLocation -framework CoreWLAN -framework Network -o "$app/Contents/MacOS/KiteWiFi"
codesign --force --sign - --options runtime --timestamp=none "$app"
codesign --verify --strict "$app"
# Swap whole bundles without overwriting binaries that may be in use.
python3 -IB - "$app" <<'PY'
from pathlib import Path
import sys
app=Path(sys.argv[1])
live=Path('vm/KiteWiFi.app')
old=app.parent/'previous.app'
if live.is_symlink():raise ValueError("A local bundle is required")
if live.exists():live.rename(old)
try:app.rename(live)
except Exception:
    if old.exists():old.rename(live)
    raise
PY
