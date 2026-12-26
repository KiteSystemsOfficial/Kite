"""Read pinned Debian data archives into a cache. No maintainer scripts or host symlinks."""
import hashlib,json,sys,subprocess,tarfile,io,lzma
from pathlib import Path
root=Path(sys.argv[1])
out=root/'files'
out.mkdir(exist_ok=True)
entries={}
def add(name,mode,data):
    target=out/name
    target.parent.mkdir(parents=True,exist_ok=True)
    if target.is_symlink():raise ValueError(target)
    target.write_bytes(data)
    entries[name]=mode
def wanted(name):
    if name.startswith(('usr/lib/aarch64-linux-gnu/','usr/lib/firefox-esr/','usr/lib64/','usr/lib/ld-linux-aarch64.so.1','lib/ld-linux-aarch64.so.1','etc/fonts/','etc/firefox-esr/','usr/share/ca-certificates/','usr/share/X11/','usr/share/fonts/','usr/share/glib-2.0/schemas/','usr/share/fontconfig/','usr/share/icons/hicolor/','usr/share/mime/')):return True
    if name.startswith('usr/share/doc/') and name.endswith('/copyright'):return True
    return name in ('usr/bin/curl','usr/bin/firefox','usr/bin/firefox-esr','usr/bin/busybox','bin/busybox','usr/bin/xkbcomp','usr/bin/Xvfb','usr/bin/glib-compile-schemas','usr/bin/fc-cache','usr/bin/gdk-pixbuf-query-loaders')
for pkg,spec in json.loads(Path(__file__).with_name("packages.json").read_text()).items():
    deb=root/'debs'/(pkg+'.deb')
    if hashlib.sha256(deb.read_bytes()).hexdigest()!=spec['sha256']:raise ValueError(pkg)
    fmt=next(k for k in subprocess.check_output(['ar','-t',deb],text=True).split() if k.startswith("data.tar"))
    proc=subprocess.Popen(['ar','-p',deb,fmt],stdout=subprocess.PIPE)
    with tarfile.open(fileobj=proc.stdout,mode='r|*') as tar:
        for item in tar:
            n=item.name.removeprefix('./')
            if not n or n.startswith('/') or '..' in Path(n).parts:continue
            if n.startswith('boot/vmlinuz-') and item.isreg():
                kernel=tar.extractfile(item).read()
                if kernel.startswith(b'\x1f\x8b'):
                    import gzip
                    kernel=gzip.decompress(kernel)
                if kernel[56:60]!=b'ARM\x64':raise ValueError('Not an ARM64 Linux Image')
                (root/'Image').write_bytes(kernel)
            if n.startswith('boot/config-'):(root/'linux.config').write_bytes(tar.extractfile(item).read())
            if n.endswith(('/virtio.ko.xz','/virtio_ring.ko.xz','/virtio_mmio.ko.xz','/virtio_net.ko.xz','/net_failover.ko.xz','/failover.ko.xz')):
                add('mods/'+Path(n).stem,0o100644,lzma.decompress(tar.extractfile(item).read()))
            if not wanted(n):continue
            if n=='bin/busybox':n='usr/bin/busybox'
            if item.issym():add(n,0o120777,item.linkname.encode())
            elif item.isreg():add(n,0o100000|(item.mode&0o777),tar.extractfile(item).read())
    proc.stdout.read()
    if proc.wait():raise ValueError(pkg)
(root/'files.json').write_text(json.dumps(entries,sort_keys=True))
print(len(entries),'files')
