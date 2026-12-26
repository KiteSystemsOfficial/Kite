"""Build the Firefox guest root and append its small launch archive."""
from pathlib import Path
import struct, sys, hashlib, json, subprocess, shutil
base=Path(__file__).resolve().parent
root=Path(sys.argv[1]).resolve()
files=root/'files'
buf=bytearray()
def add(path,mode,data=b'',dev=(0,0)):
    name=path.encode()+b'\0'
    fields=[len(buf)+1,mode,0,0,1,0,len(data),0,0,*dev,len(name),0]
    buf.extend(b'070701'+(''.join('%08x'%v for v in fields)).encode()+name)
    buf.extend(bytes((-len(buf))%4))
    buf.extend(data)
    buf.extend(bytes((-len(buf))%4))
def finish():
    add('TRAILER!!!',0)
    buf.extend(bytes((-len(buf))%512))
# A distinct cache prevents earlier system font sets from leaking into
# the Inter image. Keep Firefox's private emoji resources intact.
stock=root/'base-inter.zst'
if not stock.exists() or '--refresh' in sys.argv:
    spec=json.loads((root/'files.json').read_text())
    spec={p:m for p,m in spec.items() if not p.startswith('usr/share/fonts/') and
          not p.startswith('usr/share/doc/fonts-dejavu') and
          not (p.startswith(('etc/fonts/','usr/share/fontconfig/')) and 'dejavu' in p.lower())}
    dirs=set('dev proc sys tmp run var var/cache home home/kite home/kite/profile etc/ssl/certs etc/ssl'.split())
    for f in spec:
        dirs.update(str(p) for p in Path(f).parents if p!=Path('.'))
    for d in sorted(dirs):add(d,0o40755)
    add('dev/console',0o20600,dev=(5,1))
    for a,b in [('bin','usr/bin'),('sbin','usr/bin'),('usr/sbin','bin'),('lib','usr/lib'),('lib64','usr/lib64'),('etc/mtab','/proc/mounts')]:
        add(a,0o120777,b.encode())
    for f,m in sorted(spec.items()):
        if f in dirs:raise ValueError('path overlap '+f)
        add(f,m,(files/f).read_bytes())
    # Only package certificates present in this build's verified package list.
    # A reused extraction directory can contain files from older versions.
    certs=sorted(files/p for p in spec if p.startswith('usr/share/ca-certificates/') and p.endswith('.crt'))
    if not certs:raise ValueError('Missing guest CA certificates')
    add('etc/ssl/certs/ca-certificates.crt',0o100644,b'\n'.join(p.read_bytes() for p in certs))
    finish()
    subprocess.run(['zstd','-4','-T3','-f','-o',str(stock)],input=buf,check=True)
    buf.clear()
fonts=base.parents[1]/'assets/inter'
add('usr/share/fonts',0o40755)
add('usr/share/fonts/inter',0o40755)
add('usr/share/doc/inter',0o40755)
add('usr/share/doc/inter/copyright',0o100644,(fonts/'LICENSE.txt').read_bytes())
for variant in ('Regular','SemiBold'):
    filename=f'Inter-{variant}.woff2'
    add('usr/share/fonts/inter/'+filename,0o100644,(fonts/filename).read_bytes())
add('etc/fonts/conf.d/99-kite-inter.conf',0o100644,(base/'inter.conf').read_bytes())
add('usr/share/firefox-esr',0o40755)
add('usr/share/firefox-esr/distribution',0o40755)
add('usr/share/firefox-esr/distribution/policies.json',0o100644,(base/'policies.json').read_bytes())
add('usr/bin/sh',0o120777,b'busybox')
for path,data in {
    'passwd':'root:x:0:0:root:/root:/bin/sh\nkite:x:1000:1000:Kite:/home/kite:/bin/sh\n',
    'group':'root:x:0:\nkite:x:1000:\n',
    'nsswitch.conf':'passwd: files\ngroup: files\nhosts: files dns\n',
    'hosts':'127.0.0.1 localhost kite\n::1 localhost\n',
    'resolv.conf':'nameserver 10.0.2.3\n'}.items():
    add('etc/'+path,0o100644,data.encode())
for path,src in [('init',base/'init'),('bridge',root/'bridge'),('welcome.html',base/'welcome.html'),('home/kite/profile/user.js',base/'user.js')]:
    add(path,0o100755 if path in ('init','bridge') else 0o100644,src.read_bytes())
finish()
dest=root/'fire.cpio.zst'
with dest.open('wb') as out,stock.open('rb') as inp:
    shutil.copyfileobj(inp,out)
    out.write(bytes((-out.tell())%4))
    out.write(buf)
data=dest.read_bytes()
assert len(data)<192<<20
sha=hashlib.sha256(data).hexdigest()
print(len(data),sha)
(base/'manifest.h').write_text('#pragma once\n#define FOX_SIZE '+str(len(data))+'u\n#define FOX_DIGEST "'+sha+'"\n')
