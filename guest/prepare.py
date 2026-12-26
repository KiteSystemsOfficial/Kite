"""Build the ARM64 Firefox bridge from its native source."""
from pathlib import Path
import shutil,subprocess,sys
root=Path(__file__).resolve().parent.parent
guest=root/'guest'
build=root/'build'
copy=build/'browser'
copy.mkdir(parents=True,exist_ok=True)
for source in (root/'browser').iterdir():
    if source.is_file() and not source.name.startswith('.'):
        shutil.copyfile(source,copy/source.name)
for name in ('packages.json','mapping.h'):
    shutil.copyfile(guest/name,copy/name)
def run(*args):subprocess.run(list(map(str,args)),check=True)
if '--unpack' in sys.argv:
    run(sys.executable,copy/'unpack.py',build)
run(sys.executable,copy/'script.py')
run(sys.argv[1],'cc','-target','aarch64-linux-gnu','-Os','-mstrict-align','-s',copy/'bridge.c','-ldl','-o',build/'bridge')
run(sys.executable,copy/'make.py',build,*sys.argv[2:])
