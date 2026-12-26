"""Sign the tested archive using the separate developer preview key."""
import sys,json,subprocess,os
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'vm'))
from check import ROOT,FILES,OPTIONAL,FORMAT,digest,PIN
key=Path(sys.argv[1]).resolve(strict=True)
public=ROOT/'vm/development-public.pem'
if ROOT in key.parents or digest(public)!=PIN or subprocess.check_output(
        ['/usr/bin/openssl','pkey','-in',key,'-pubout'])!=public.read_bytes():
    raise SystemExit('Unexpected signing key')
hashes={name:digest(ROOT/name) for name in FILES+OPTIONAL if name in FILES or (ROOT/name).exists()}
firmware=(ROOT/'Kite-ARM64.bin').read_bytes()
with (ROOT/'Kite-ARM64.img').open('rb') as f:
    if f.read(len(firmware))!=firmware:raise ValueError('Repackage the firmware first')
raw=json.dumps(dict(format=FORMAT,boot_bytes=len(firmware),sha256=hashes),sort_keys=True,indent=2).encode()+b'\n'
sig=subprocess.check_output(['/usr/bin/openssl','dgst','-sha256','-sign',str(key)],input=raw)
(ROOT/'vm/release.json').write_bytes(raw)
(ROOT/'vm/release.sig').write_bytes(sig)
(ROOT/'SHA256SUMS').write_text(hashes['Kite-ARM64.img']+'  Kite-ARM64.img\n')
print('Signed ARM64 development image and launcher')
