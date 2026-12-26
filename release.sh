#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
: "${KITE_KEY:?Set KITE_KEY to the external preview signing key path}"
# A release must reflect the current bridge, policy and package lock. Verified
# packages are reused locally, but the runtime is rebuilt before signing.
./guest/build.sh --refresh
# Optional VM peripherals are built separately. Neither the kernel nor
# the firmware links to host libraries.
if [[ "${KITE_MAC_GPU:-auto}" != off && "$(uname -s)" == Darwin && "$(uname -m)" == arm64 && -x host/macos/device.sh ]]; then
    ./host/macos/device.sh
elif [[ -e vm/KiteGPU ]]; then
    echo 'A previous Mac device binary is present. Use a clean build folder for a CPU-only release.' >&2
    exit 1
fi
if [[ "${KITE_MAC_WIFI:-auto}" != off && "$(uname -s)" == Darwin && "$(uname -m)" == arm64 && -x host/macos/wifi.sh ]]; then
    ./host/macos/wifi.sh
elif [[ -e vm/KiteWiFi.app ]]; then
    echo 'An earlier Wi-Fi adapter is present. Use a clean folder to omit it.' >&2
    exit 1
fi
./build.sh
python3 -IB src/pack.py
python3 -IB src/sign.py "$KITE_KEY"
python3 -IB run.py --check --cpu-only
