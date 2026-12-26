"""Exercise disk and backup handling on invented data in an empty directory."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'vm'))
import backup
import newdisk


class Profile(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.disk = Path(tmp.name) / 'personal.img'
        self.saved = self.disk.with_suffix('.ksb')
        self.restored = self.disk.with_name('copy.img')

    def test_sizing_and_refusal(self):
        unit = newdisk.MIB
        with self.assertRaises(ValueError):
            newdisk.size_for(15 * unit)
        for gib, mib in [(1, 8), (32, 32), (256, 128)]:
            self.assertEqual(newdisk.size_for(gib * 1024 * unit), mib * unit)
        self.disk.write_bytes(b'unrelated file')
        with self.assertRaises(ValueError):
            newdisk.prepare(self.disk)
        self.assertEqual(self.disk.read_bytes(), b'unrelated file')
        self.restored.symlink_to(self.disk)
        with self.assertRaises(ValueError):
            newdisk.prepare(self.restored)

    def test_empty_disk_is_not_a_sealed_backup(self):
        newdisk.prepare(self.disk)
        with self.assertRaises(ValueError):
            backup.transfer('save', self.disk, self.saved)
        self.assertFalse(self.saved.exists())

    def test_round_trip_and_no_overwrite(self):
        # Synthetic bank layout exercises the second extent. Actual encryption
        # and unlock are tested separately by tests/security.py inside Kite.
        with self.disk.open('xb') as f:
            f.write(newdisk.MARKER)
            f.truncate(8 * newdisk.MIB)
            for side, length in enumerate((512, 4096 * 512)):
                f.seek((1 + side * 4096) * 512)
                f.write(struct.pack('<6I', 0x3453464b, 7, length, 0, 0xfffffff8, side))
                f.seek((2 + side * 4096) * 512)
                f.write(b'bank' + bytes([side]))
            f.seek((8193 + 4095) * 512)
            f.write(b'overflow')
        backup.transfer('save', self.disk, self.saved)
        backup.transfer('restore', self.saved, self.restored)
        with self.disk.open('rb') as src, self.restored.open('rb') as dst:
            self.assertEqual(backup.snapshot(src), backup.snapshot(dst))
        with self.assertRaises(FileExistsError):
            backup.transfer('restore', self.saved, self.disk)
        wrong = self.saved.with_name('damaged.ksb')
        wrong.write_bytes(self.saved.read_bytes()[:-1])
        out = self.disk.with_name('damaged.img')
        with self.assertRaises(ValueError):
            backup.transfer('restore', wrong, out)
        self.assertFalse(out.exists())


if __name__ == '__main__':
    unittest.main()
