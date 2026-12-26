"""Provision a sparse, marked Kite test volume once. Never resize an existing disk."""
import shutil
import sys
from pathlib import Path

MIB = 1 << 20
MARKER = b"Kite-Personal-03"

def size_for(free_bytes):
    # Reserve under 0.1% of available host space when possible. Actual use
    # grows only as the guest commits data to one of its two snapshot banks.
    if free_bytes < 16*MIB:
        raise ValueError("Too little free space for a new Kite session.")
    return min(128, max(8, free_bytes // (1024*MIB))) * MIB

def prepare(disk):
    if disk.is_symlink() or (disk.exists() and not disk.is_file()):
        raise ValueError(disk)
    if not disk.exists():
        size = size_for(shutil.disk_usage(disk.parent).free)
        with disk.open("xb") as f:
            f.write(MARKER)
            f.truncate(size)
        return
    size = disk.stat().st_size
    with disk.open("rb") as f:
        if f.read(16)!=MARKER or size % 512 or not 8*MIB <= size <= 0x0fffffff * 512:
            raise ValueError("Personal disk header or size is incorrect. Kept it unchanged.")

if __name__=="__main__":
    try:
        prepare(Path(sys.argv[1]))
    except ValueError as exc:
        raise SystemExit(str(exc))
