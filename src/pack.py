"""Package the ARM64 firmware, a verified Gemma GGUF and the ARM64 guest."""
import hashlib
import os
from pathlib import Path
import shutil
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
M = 1 << 20
MODEL_SIZE = 5154941280
MODEL_SHA256 = "676c35070db6dbe52f93e9c864ee0fba4eddea94b9c875d9cb10daff453fbaee"


def verify_model(path):
    if not path.is_file() or path.stat().st_size != MODEL_SIZE:
        raise ValueError("Set KITE_MODEL to the Gemma 4 E4B QAT Q4_0 GGUF listed in notices/Gemma-NOTICE.txt")
    digest = hashlib.sha256()
    with path.open("rb") as f:
        for part in iter(lambda: f.read(8 * M), b""):
            digest.update(part)
    if digest.hexdigest() != MODEL_SHA256:
        raise ValueError("The Gemma 4 E4B model failed SHA-256 verification")


def pack():
    image = root / "Kite-ARM64.img"
    model = Path(os.environ.get("KITE_MODEL", root / "model" / "gemma.gguf")).expanduser().resolve()
    verify_model(model)
    firmware = (root / "Kite-ARM64.bin").read_bytes()
    linux = (root / "runtime/Image").read_bytes()
    ramdisk = root / "runtime/fire.cpio.zst"
    if not (4096 < len(firmware) < 4*M and 64 < len(linux) < 64*M and linux[56:60] == b"ARM\x64"
            and 0 < ramdisk.stat().st_size <= 192*M):
        raise ValueError("Invalid ARM64 firmware or guest")
    sys.path.insert(0, str(root / "src"))
    from fixed import make_fixed
    block = make_fixed(model)
    with tempfile.TemporaryDirectory(dir=root / "build") as tmp:
        dest = Path(tmp) / image.name
        with dest.open("xb") as f:
            f.write(firmware)
            f.seek(4*M)
            with block.open("rb") as source:
                shutil.copyfileobj(source, f, M)
            f.seek(68*M)
            digest = hashlib.sha256()
            with model.open("rb") as source:
                for part in iter(lambda: source.read(8*M), b""):
                    digest.update(part)
                    f.write(part)
            if f.tell() != 68*M + MODEL_SIZE or digest.hexdigest() != MODEL_SHA256:
                raise ValueError("Model changed during packaging")
            f.seek(4996*M)
            f.write(linux)
            f.seek(5060*M)
            with ramdisk.open("rb") as source:
                shutil.copyfileobj(source, f, M)
            f.truncate(5252*M)
            f.flush()
            os.fsync(f.fileno())
        dest.chmod(0o444)
        dest.replace(image)
    print(image.name, image.stat().st_size, "bytes")


if __name__ == "__main__":
    pack()
