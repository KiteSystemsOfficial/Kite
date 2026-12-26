#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
mkdir -p build
python3 -IB -c 'import json,pathlib; print(json.dumps("\n".join((pathlib.Path("host/macos")/f).read_text() for f in ("gpu.metal","layers.metal","decode.metal"))))' > build/shaders.h
clang++ -std=c++17 -fobjc-arc -O2 -arch arm64 -mmacosx-version-min=13.3 -Wno-deprecated-declarations -Ibuild -Isrc -I. host/macos/device.mm -framework Foundation -framework CoreFoundation -framework Metal -o build/KiteGPU
codesign --force --sign - build/KiteGPU
cp build/KiteGPU vm/.KiteGPU-new
mv -f vm/.KiteGPU-new vm/KiteGPU
