#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
clang -std=c11 -fobjc-arc -fblocks -Wall -Wextra -Werror -Wno-deprecated-declarations -Isrc tests/radio_reply.m -framework AppKit -framework CoreLocation -framework CoreWLAN -framework Network -o build/radio_reply
build/radio_reply
