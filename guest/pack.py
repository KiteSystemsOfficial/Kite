"""Pack a standalone ARM Firefox appliance with its launch metadata."""
from pathlib import Path
import shutil,hashlib,json
root=Path(__file__).resolve().parent.parent
out=root/'runtime'
out.mkdir(exist_ok=True)
for name in ('Image','fire.cpio.zst'):
    shutil.copyfile(root/'build'/name,out/name)
