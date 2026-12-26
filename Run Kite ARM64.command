#!/bin/bash
set -euo pipefail
umask 077
cd "$(dirname "$0")"
export PATH=/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin
exec /usr/bin/python3 -IB run.py "$@"
