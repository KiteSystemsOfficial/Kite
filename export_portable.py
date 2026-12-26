"""Create a CPU-only QEMU kit in a new folder. Never copy personal sessions."""
import os,shutil,subprocess,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT/'vm'))
from check import FILES,verify

def export(target):
    verify()
    target.mkdir(mode=0o700,exist_ok=False)
    (target/'vm').mkdir(mode=0o700)
    for name in [*FILES,'vm/development-public.pem','vm/release.sig','vm/release.json','SHA256SUMS']:
        src=ROOT/name
        dest=target/name
        if src.is_symlink() or not src.is_file():raise ValueError('Invalid source '+name)
        if name.endswith('.img') and sys.platform=='darwin':
            if not subprocess.run(['/bin/cp','-c',src,dest]).returncode:continue
        shutil.copy2(src,dest)
    shutil.copytree(ROOT/'notices',target/'notices')
    shutil.copy2(ROOT/'Portable.md',target/'README.md')
    subprocess.run([sys.executable,'-IB','run.py','--verify-only'],cwd=target,check=True)
    print('Verified portable ARM64 kit at',target,flush=True)

if __name__=='__main__':
    os.umask(0o077)
    if len(sys.argv)!=2:raise SystemExit('Specify a new folder for the portable QEMU kit.')
    export(Path(sys.argv[1]).expanduser().absolute())
