"""Exercise the portable kit with no launcher scripts, Metal binary or source tree."""
import os, subprocess, sys, tempfile, importlib.util, time
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from session import qmp, typekeys, wait_for
from export_portable import export, NOTICES

ROOT=Path(__file__).resolve().parents[1]
def check(target,mode):
    export(target)
    assert not list(target.glob('*.command'))
    assert not any((target/'vm'/name).exists() for name in ('Session','KiteGPU','KiteWiFi.app'))
    assert (target/'LICENSE').read_bytes()==(ROOT/'LICENSE').read_bytes()
    assert 'AGPL-3.0-only' in (target/'README.md').read_text()
    assert {p.name for p in (target/'notices').iterdir()}==set(NOTICES)
    # Import the detached copy. Nothing from the build tree may resolve its imports.
    for name in ('check','newdisk'):
        sys.modules.pop(name,None)
    spec=importlib.util.spec_from_file_location('detached',target/'run.py')
    isolated=importlib.util.module_from_spec(spec)
    spec.loader.exec_module(isolated)
    import newdisk
    assert Path(newdisk.__file__).parent==target/'vm'
    n,gpu=isolated.verify(allow_gpu=True)
    assert not gpu and isolated.ROOT==target
    firmware=target/'firmware'
    with isolated.IMAGE.open('rb') as f:firmware.write_bytes(f.read(n))
    disk=target/'empty.img'
    newdisk.prepare(disk)
    log=target/'console'
    cmd=isolated.main_args(target,disk,mode,False,firmware=firmware,cores=min(6,os.cpu_count() or 1))
    assert all('KiteGPU' not in s for s in cmd)
    cmd+=['-display','none','-qmp','stdio','-serial','file:'+str(log)]
    proc=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=subprocess.PIPE,cwd=target,bufsize=0)
    try:
        wait_for(log,b'Terminal ready',proc,165)
        assert b'Gemma 4 E4B ready on CPU' in log.read_bytes()
        proc.stdout.readline()
        qmp(proc,'qmp_capabilities')
        print('Portable release booted via',mode,flush=True)
        typekeys(proc,'name the capital of france in one word\n')
        wait_for(log,b'generation started',proc,10)
        wait_for(log,b'reply complete',proc,450 if mode=='tcg' else 120)
        assert b'Firefox session requested' not in log.read_bytes()
        time.sleep(.5)
        qmp(proc,'screendump',filename=str(ROOT/'build'/('detached-'+mode+'.ppm')))
        qmp(proc,'quit')
        proc.wait(timeout=5)
        print('Local Gemma reply completed offline without host-specific components in the kit.')
    finally:
        isolated.stop(proc)
        print(log.read_text(errors='replace')[-700:])
if __name__=='__main__':
    os.umask(0o077)
    with tempfile.TemporaryDirectory(dir=ROOT/'build') as tmp:
        check(Path(tmp)/'kit',sys.argv[1] if len(sys.argv)>1 else 'tcg')
