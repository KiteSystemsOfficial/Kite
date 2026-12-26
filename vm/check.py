"""Check the local preview signature before allowing the VM to run."""
import hashlib,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
PIN='685bc91be19a77ba72c1f55d324fdea8f189910e9806b4df0be7eb5e85ce0bf3'
FORMAT='kite-arm64-virt-2'
# A portable kit needs only these components. Missing optional files cannot
# enable a backend. Changing an installed backend must fail verification.
RADIO='vm/KiteWiFi.app'
WIRELESS=[RADIO+'/Contents/'+f for f in ['Info.plist','MacOS/KiteWiFi','_CodeSignature/CodeResources']]
OPTIONAL=['vm/KiteGPU','Run Kite ARM64.command','Back up Kite.command']+WIRELESS
FILES=['Kite-ARM64.img','run.py','vm/newdisk.py','vm/backup.py','vm/check.py']
def digest(f):
    # Feed the same SHA-256 digest in file order. Overlap a single
    # read with hashing the previous block, with bounded scratch space.
    size=f.stat().st_size
    if size<4<<20:
        sha=hashlib.sha256()
        with f.open('rb') as src:
            for data in iter(lambda:src.read(256<<10),b''):sha.update(data)
        return sha.hexdigest()
    from concurrent.futures import ThreadPoolExecutor
    sha=hashlib.sha256()
    current,other=(memoryview(bytearray(2<<20)) for _ in range(2))
    with f.open('rb',buffering=0) as src, ThreadPoolExecutor(max_workers=1) as reader:
        n=src.readinto(current)
        while n:
            pending=reader.submit(src.readinto,other)
            sha.update(current[:n])
            n=pending.result()
            current,other=other,current
    return sha.hexdigest()
def verify(allow_gpu=False,devices=False):
    key=ROOT/'vm/development-public.pem'
    if digest(key)!=PIN:raise ValueError('Unexpected preview key')
    raw=(ROOT/'vm/release.json').read_bytes()
    if len(raw)>8192:raise ValueError('Invalid preview manifest')
    subprocess.run(['/usr/bin/openssl','dgst','-sha256','-verify',str(key),
        '-signature',str(ROOT/'vm/release.sig')],input=raw,check=True,stdout=subprocess.DEVNULL)
    manifest=json.loads(raw)
    names=set(manifest['sha256'])
    if manifest['format']!=FORMAT or not set(FILES)<=names<=set(FILES+OPTIONAL):
        raise ValueError('Unexpected preview manifest')
    gpu=False
    wifi=(ROOT/RADIO).exists()
    if (ROOT/RADIO).is_symlink() or (wifi and (not (ROOT/RADIO).is_dir() or
        any((ROOT/part).is_symlink() for part in (RADIO+'/Contents',RADIO+'/Contents/MacOS',RADIO+'/Contents/_CodeSignature')))):
        raise ValueError('Expected a local Wi-Fi bundle')
    for name in FILES+OPTIONAL:
        f=ROOT/name
        if name in OPTIONAL and not (name in WIRELESS and wifi) and not f.exists() and not f.is_symlink():continue
        if name not in names or f.is_symlink() or not f.is_file() or digest(f)!=manifest['sha256'][name]:
            raise ValueError('Integrity check failed for '+name)
        if name=='vm/KiteGPU':gpu=True
    if devices:return manifest['boot_bytes'],gpu,wifi
    if allow_gpu:return manifest['boot_bytes'],gpu
    return manifest['boot_bytes']
