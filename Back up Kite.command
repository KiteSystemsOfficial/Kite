#!/bin/bash
# Only opens files selected by the owner. Never replaces any destination.
set -euo pipefail
umask 077
cd "$(dirname "$0")"
choice=$(/usr/bin/osascript -e 'button returned of (display dialog "Quit Kite first. Save an encrypted profile or restore a backup into a separate new file. Keep the original until you have tested the copy." buttons {"Cancel", "Restore a copy", "Save backup"} default button 3 cancel button 1 with title "Kite recovery")')
if [[ "$choice" == "Save backup" ]]; then
    mode=save
    source="$PWD/vm/Session/Personal.img"
    destination=$(/usr/bin/osascript -e 'POSIX path of (choose file name with prompt "Choose a new backup file on separate storage" default name "Kite profile.ksb")')
elif [[ "$choice" == "Restore a copy" ]]; then
    mode=restore
    source=$(/usr/bin/osascript -e 'POSIX path of (choose file with prompt "Choose a Kite encrypted backup")')
    destination=$(/usr/bin/osascript -e 'POSIX path of (choose file name with prompt "Choose a new file for the restored profile" default name "Restored Kite.img")')
else
    exit 1
fi
/usr/bin/python3 -EBs vm/backup.py "$mode" "$source" "$destination"
