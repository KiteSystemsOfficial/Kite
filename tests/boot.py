import sys,time,tempfile,subprocess,json,select
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from run import *
import newdisk
def wait_for(path,key,proc,timeout=20):
    deadline=time.monotonic()+timeout
    while time.monotonic()<deadline and proc.poll() is None:
        if path.exists() and key in path.read_bytes():return
        if path.exists() and (b"fault" in path.read_bytes() or b"isolation check failed" in path.read_bytes() or b"guest stopped" in path.read_bytes()):break
        time.sleep(.1)
    raise RuntimeError(key)
def qmp(s,cmd,**kwargs):
    s.stdin.write((json.dumps(dict(execute=cmd,arguments=kwargs))+'\n').encode())
    while True:
        if not select.select([s.stdout],[],[],15)[0]:raise TimeoutError(cmd)
        resp=json.loads(s.stdout.readline())
        if 'return' in resp:return resp['return']
        if 'error' in resp:raise RuntimeError(resp)
def check(folder,accel):
    disk=folder/'personal.img';newdisk.prepare(disk)
    log=folder/'console'
    cmd=main_args(folder,disk,accel,network=False)+['-display','none','-qmp','stdio','-serial','file:'+str(log)]
    p=subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=subprocess.PIPE,bufsize=0)
    try:
        wait_for(log,b'Terminal ready',p)
        p.stdout.readline();qmp(p,'qmp_capabilities')
        qmp(p,'screendump',filename=str(ROOT/'build/terminal.ppm'))
        qmp(p,'quit')
    finally:
        stop(p)
        if log.exists(): print(log.read_text(errors='replace')[-1450:])
if __name__=='__main__':
    os.umask(0o077)
    with tempfile.TemporaryDirectory(dir='/private/tmp') as f:check(Path(f),sys.argv[1] if len(sys.argv)>1 else 'hvf')
