"""Create a CPU-only QEMU kit in a new folder. Never copy personal sessions."""
import os,shutil,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'vm'))
from check import FILES,verify

NOTICES=('Debian-copyright.txt','GPL-2.txt','Gemma-NOTICE.txt','Gemma.txt','Inter.txt')

def export(target):
    verify()
    for directory in ('vm','notices'):
        if (ROOT/directory).is_symlink():raise ValueError('Expected a local '+directory+' directory')
    # Include only the reviewed documents. A private file beside a licence
    # or a link into the personal profile must never travel with a preview.
    names=[*FILES,'vm/development-public.pem','vm/release.sig','vm/release.json',
           'SHA256SUMS','LICENSE','Portable.md',*('notices/'+name for name in NOTICES)]
    for name in names:
        src=ROOT/name
        if src.is_symlink() or not src.is_file():raise ValueError('Invalid source '+name)
    target.mkdir(mode=0o700,exist_ok=False)
    (target/'vm').mkdir(mode=0o700)
    (target/'notices').mkdir(mode=0o700)
    for name in names:
        src=ROOT/name
        dest=target/('README.md' if name=='Portable.md' else name)
        if name.endswith('.img') and sys.platform=='darwin':
            if not subprocess.run(['/bin/cp','-c',src,dest]).returncode:continue
        shutil.copy2(src,dest)
    subprocess.run([sys.executable,'-IB','run.py','--verify-only'],cwd=target,check=True)
    print('Verified portable ARM64 kit at',target,flush=True)

if __name__=='__main__':
    os.umask(0o077)
    if len(sys.argv)!=2:raise SystemExit('Specify a new folder for the portable QEMU kit.')
    export(Path(sys.argv[1]).expanduser().absolute())
